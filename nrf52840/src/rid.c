// SPDX-License-Identifier: Apache-2.0
#include "rid.h"

#include <math.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "config.h"
#include "gps.h"
#include "opendroneid.h"
#include "sim.h"

LOG_MODULE_REGISTER(rid, LOG_LEVEL_INF);

// ASTM F3411 BLE framing: AD type 0x16 (Service Data, 16-bit UUID),
// UUID 0xFFFA (ASTM), app code 0x0D, message counter, then the payload.
#define ODID_APP_CODE 0x0D
#define SVC_HDR 4  // UUID (2) + app code + counter

// ~0.625 ms units
#define LEGACY_INTERVAL 160  // 100 ms
#define CODED_INTERVAL 480   // 300 ms

#define TICK_MS 200          // legacy data rotates every tick
#define PACK_EVERY_TICKS 5   // Long Range message pack refreshed once a second

// Takeoff (= operator position, see docs) is captured from a clearly good fix only.
#define TAKEOFF_MAX_HDOP 2.0f
#define TAKEOFF_MIN_SATS 6

static struct bt_le_ext_adv *adv_legacy, *adv_coded;

K_MUTEX_DEFINE(st_lock);
static struct rid_status st = {.fix = FIX_NONE, .tx_on = true};
static bool takeoff_valid;
static double takeoff_lat, takeoff_lon;
static float takeoff_alt;
static atomic_t reset_takeoff;

static const struct fix_gate gate __maybe_unused = {
    .max_hdop = CONFIG_RID_GPS_MAX_HDOP_X10 / 10.0f,
    .min_sats = CONFIG_RID_GPS_MIN_SATS,
    .max_age_ms = 2500,
    .require_3d = true,
    .require_pps = IS_ENABLED(CONFIG_RID_GPS_REQUIRE_PPS),
};

static void fill_static(ODID_UAS_Data *u, const struct rid_config *c)
{
    u->BasicID[0].UAType = (ODID_uatype_t)c->ua_type;
    u->BasicID[0].IDType = (ODID_idtype_t)c->id_type;
    strncpy(u->BasicID[0].UASID, c->uas_id, sizeof(u->BasicID[0].UASID) - 1);
    u->BasicIDValid[0] = c->uas_id[0] != '\0';

    if (c->self_id[0]) {
        u->SelfID.DescType = ODID_DESC_TYPE_TEXT;
        strncpy(u->SelfID.Desc, c->self_id, sizeof(u->SelfID.Desc) - 1);
        u->SelfIDValid = 1;
    }
    if (c->operator_id[0]) {
        u->OperatorID.OperatorIdType = ODID_OPERATOR_ID;
        strncpy(u->OperatorID.OperatorId, c->operator_id, sizeof(u->OperatorID.OperatorId) - 1);
        u->OperatorIDValid = 1;
    }
}

// Location: real values with a usable fix; otherwise every field "unknown"
// (latitude/longitude 0 is the standard's "no value"). Never a guess.
static void fill_location(ODID_UAS_Data *u, const struct gps_snapshot *g, bool ok, bool pps)
{
    ODID_Location_data *l = &u->Location;
    odid_initLocationData(l);
    if (!ok) {
        l->Status = ODID_STATUS_UNDECLARED;
        u->LocationValid = IS_ENABLED(CONFIG_RID_NOFIX_SEND_UNKNOWN_LOCATION);
        return;
    }
    const struct nmea_state *n = &g->nmea;
    float alt_geo = n->alt_msl + n->geoid_sep;  // WGS84 ellipsoid height

    l->Latitude = n->lat;
    l->Longitude = n->lon;
    l->AltitudeGeo = alt_geo;
    l->HorizAccuracy = createEnumHorizontalAccuracy(n->hdop * CONFIG_RID_GPS_UERE_M);
    if (n->vdop > 0) l->VertAccuracy = createEnumVerticalAccuracy(n->vdop * CONFIG_RID_GPS_UERE_M);
    l->TimeStamp = (float)(n->gga_tod_cs % 360000) / 100.0f;  // seconds after the full hour
    l->TSAccuracy = createEnumTimestampAccuracy(pps ? 0.1f : 1.0f);

    if (n->speed_mps >= 0) {
        l->SpeedHorizontal = n->speed_mps;
        l->SpeedAccuracy = createEnumSpeedAccuracy(1.0f);
        if (n->course_deg >= 0 && n->speed_mps > 0.5f) l->Direction = n->course_deg;
    }
    if (!isnan(g->vspeed_mps)) l->SpeedVertical = g->vspeed_mps;

    if (takeoff_valid) {
        l->HeightType = ODID_HEIGHT_REF_OVER_TAKEOFF;
        l->Height = alt_geo - takeoff_alt;
    }
    // Ground/airborne is a heuristic: there is no flight controller to ask.
    bool moving = n->speed_mps > 2.0f;
    bool high = takeoff_valid && fabsf(alt_geo - takeoff_alt) > 5.0f;
    l->Status = (moving || high) ? ODID_STATUS_AIRBORNE : ODID_STATUS_GROUND;
    u->LocationValid = 1;
}

#if CONFIG_RID_SIM
// Simulated flight: a circle around the center set with `rid pos`. The center
// is the takeoff/operator point at geodetic altitude 0 m.
static void fill_location_sim(ODID_UAS_Data *u, const struct sim_pos *p, int64_t now_ms)
{
    ODID_Location_data *l = &u->Location;
    odid_initLocationData(l);
    l->Status = ODID_STATUS_AIRBORNE;
    l->Latitude = p->lat;
    l->Longitude = p->lon;
    l->AltitudeGeo = p->height_m;
    l->HeightType = ODID_HEIGHT_REF_OVER_TAKEOFF;
    l->Height = p->height_m;
    l->SpeedHorizontal = p->speed_mps;
    l->SpeedVertical = 0;
    l->Direction = p->direction_deg;
    l->HorizAccuracy = createEnumHorizontalAccuracy(3.0f);
    l->VertAccuracy = createEnumVerticalAccuracy(3.0f);
    l->SpeedAccuracy = createEnumSpeedAccuracy(1.0f);
    // No real clock without GPS: uptime within the hour, accuracy unknown.
    l->TimeStamp = (float)((now_ms / 100) % 36000) / 10.0f;
    u->LocationValid = 1;
}
#endif

static void fill_system(ODID_UAS_Data *u, const struct rid_config *c, const struct gps_snapshot *g,
                        bool ok)
{
    ODID_System_data *s = &u->System;
    odid_initSystemData(s);
    s->OperatorLocationType = ODID_OPERATOR_LOCATION_TYPE_TAKEOFF;
    s->ClassificationType = ODID_CLASSIFICATION_TYPE_EU;
    s->CategoryEU = (ODID_category_EU_t)c->eu_category;
    s->ClassEU = (ODID_class_EU_t)c->eu_class;
    s->AreaCount = 1;
    if (takeoff_valid) {
        s->OperatorLatitude = takeoff_lat;
        s->OperatorLongitude = takeoff_lon;
        s->OperatorAltitudeGeo = takeoff_alt;
    }
    int64_t unix = ok ? nmea_unix_time(&g->nmea) : -1;
    if (unix > 1546300800LL) s->Timestamp = (uint32_t)(unix - 1546300800LL);  // since 2019-01-01
    // Without a takeoff point and without time the message says nothing useful.
    u->SystemValid = takeoff_valid || s->Timestamp != 0;
}

static int set_svc_data(struct bt_le_ext_adv *adv, uint8_t *svc, size_t len)
{
    struct bt_data ad = BT_DATA(BT_DATA_SVC_DATA16, svc, len);
    return bt_le_ext_adv_set_data(adv, &ad, 1, NULL, 0);
}

static int adv_init(void)
{
    // Both sets use the chip's static random identity address, so receivers
    // see BLE 4 and BLE 5 frames as one drone.
    struct bt_le_adv_param legacy = BT_LE_ADV_PARAM_INIT(
        BT_LE_ADV_OPT_USE_IDENTITY, LEGACY_INTERVAL, LEGACY_INTERVAL, NULL);
    struct bt_le_adv_param coded = BT_LE_ADV_PARAM_INIT(
        BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_CODED | BT_LE_ADV_OPT_USE_IDENTITY, CODED_INTERVAL,
        CODED_INTERVAL, NULL);
    coded.sid = 1;

    int err = bt_le_ext_adv_create(&legacy, NULL, &adv_legacy);
    if (err) return err;
    if (IS_ENABLED(CONFIG_RID_BLE_LONG_RANGE)) {
        err = bt_le_ext_adv_create(&coded, NULL, &adv_coded);
        if (err) return err;
    }
    return 0;
}

static bool adv_running;

static void adv_start_stop(bool on)
{
    if (on == adv_running) return;
    struct bt_le_ext_adv *sets[] = {adv_legacy, adv_coded};
    for (size_t i = 0; i < ARRAY_SIZE(sets); i++) {
        if (!sets[i]) continue;
        int err = on ? bt_le_ext_adv_start(sets[i], BT_LE_EXT_ADV_START_DEFAULT)
                     : bt_le_ext_adv_stop(sets[i]);
        if (err) LOG_WRN("adv %s set %u: %d", on ? "start" : "stop", (unsigned)i, err);
    }
    adv_running = on;
}

// Encodes message `type` into buf (25 bytes). Returns false if not valid.
static bool encode_one(int type, const ODID_UAS_Data *u, uint8_t *buf)
{
    switch (type) {
    case ODID_MESSAGETYPE_BASIC_ID:
        return u->BasicIDValid[0] && encodeBasicIDMessage((void *)buf, &u->BasicID[0]) == ODID_SUCCESS;
    case ODID_MESSAGETYPE_LOCATION:
        return u->LocationValid && encodeLocationMessage((void *)buf, &u->Location) == ODID_SUCCESS;
    case ODID_MESSAGETYPE_SELF_ID:
        return u->SelfIDValid && encodeSelfIDMessage((void *)buf, &u->SelfID) == ODID_SUCCESS;
    case ODID_MESSAGETYPE_SYSTEM:
        return u->SystemValid && encodeSystemMessage((void *)buf, &u->System) == ODID_SUCCESS;
    case ODID_MESSAGETYPE_OPERATOR_ID:
        return u->OperatorIDValid &&
               encodeOperatorIDMessage((void *)buf, &u->OperatorID) == ODID_SUCCESS;
    }
    return false;
}

// Legacy schedule: Location every second slot (2.5 Hz), the static messages
// in between (each about every 2 s), well within the F3411 rates.
static const int legacy_plan[] = {
    ODID_MESSAGETYPE_LOCATION, ODID_MESSAGETYPE_BASIC_ID,
    ODID_MESSAGETYPE_LOCATION, ODID_MESSAGETYPE_SYSTEM,
    ODID_MESSAGETYPE_LOCATION, ODID_MESSAGETYPE_OPERATOR_ID,
    ODID_MESSAGETYPE_LOCATION, ODID_MESSAGETYPE_SELF_ID,
};

static const int pack_plan[] = {
    ODID_MESSAGETYPE_BASIC_ID, ODID_MESSAGETYPE_LOCATION, ODID_MESSAGETYPE_SELF_ID,
    ODID_MESSAGETYPE_SYSTEM, ODID_MESSAGETYPE_OPERATOR_ID,
};

static void rid_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    static ODID_UAS_Data uas;
    static uint8_t msg_counter[16];
    uint8_t pack_counter = 0;
    unsigned slot = 0, tick = 0;
    enum fix_status last_fix = FIX_STALE;

    for (;; tick++, k_msleep(TICK_MS)) {
        struct rid_config cfg;
        struct gps_snapshot g;
        config_get(&cfg);
        int64_t now = k_uptime_get();
#if CONFIG_RID_SIM
        struct sim_pos sp;
        memset(&g, 0, sizeof(g));
        bool ok = sim_get(now, &sp);
        enum fix_status fs = ok ? FIX_OK : FIX_NONE;
        if (ok) {
            takeoff_valid = true;
            takeoff_lat = sp.lat0;
            takeoff_lon = sp.lon0;
            takeoff_alt = 0;
        } else {
            takeoff_valid = false;
        }
        if (fs != last_fix) {
            LOG_INF("simulation: %s", ok ? "circling" : "no center set (rid pos)");
            last_fix = fs;
        }
#else
        gps_get(&g);
        bool pps = gps_pps_recent(&g, now);
        enum fix_status fs = fix_usable(&g.nmea, &gate, now, g.epoch_ms, pps);
        bool ok = fs == FIX_OK;
        if (fs != last_fix) {
            LOG_INF("GPS: %s (sats %d, HDOP %.1f)", fix_status_str(fs), g.nmea.sats, (double)g.nmea.hdop);
            last_fix = fs;
        }

        if (atomic_cas(&reset_takeoff, 1, 0)) takeoff_valid = false;
        if (ok && !takeoff_valid && g.nmea.hdop <= TAKEOFF_MAX_HDOP && g.nmea.sats >= TAKEOFF_MIN_SATS) {
            takeoff_valid = true;
            takeoff_lat = g.nmea.lat;
            takeoff_lon = g.nmea.lon;
            takeoff_alt = g.nmea.alt_msl + g.nmea.geoid_sep;
            LOG_INF("takeoff point captured (kept in RAM only)");
        }
#endif

        odid_initUasData(&uas);
        fill_static(&uas, &cfg);
#if CONFIG_RID_SIM
        if (ok) fill_location_sim(&uas, &sp, now);
        else fill_location(&uas, &g, false, false);
#else
        fill_location(&uas, &g, ok, pps);
#endif
        fill_system(&uas, &cfg, &g, ok);

        k_mutex_lock(&st_lock, K_FOREVER);
        st.fix = fs;
        st.takeoff_known = takeoff_valid;
        bool tx = st.tx_on;
        k_mutex_unlock(&st_lock);
        if (!tx) {
            adv_start_stop(false);
            continue;
        }

        // BLE 4 legacy: one message per advertisement, 25 bytes.
        uint8_t svc[SVC_HDR + 3 + ODID_MESSAGE_SIZE * ODID_PACK_MAX_MESSAGES] = {0xFA, 0xFF,
                                                                                 ODID_APP_CODE};
        for (unsigned tries = 0; tries < ARRAY_SIZE(legacy_plan); tries++) {
            int type = legacy_plan[slot];
            slot = (slot + 1) % ARRAY_SIZE(legacy_plan);
            if (encode_one(type, &uas, svc + SVC_HDR)) {
                svc[3] = msg_counter[type]++;
                int err = set_svc_data(adv_legacy, svc, SVC_HDR + ODID_MESSAGE_SIZE);
                k_mutex_lock(&st_lock, K_FOREVER);
                if (err) st.tx_errors++; else st.legacy_updates++;
                k_mutex_unlock(&st_lock);
                break;
            }
        }

        // BLE 5 Long Range: the whole message pack in one extended advertisement.
        if (adv_coded && tick % PACK_EVERY_TICKS == 0) {
            ODID_MessagePack_data pack = {.SingleMessageSize = ODID_MESSAGE_SIZE};
            for (size_t i = 0; i < ARRAY_SIZE(pack_plan); i++) {
                if (encode_one(pack_plan[i], &uas, pack.Messages[pack.MsgPackSize].rawData))
                    pack.MsgPackSize++;
            }
            ODID_MessagePack_encoded enc;
            if (pack.MsgPackSize > 0 && encodeMessagePack(&enc, &pack) == ODID_SUCCESS) {
                size_t plen = 3 + (size_t)ODID_MESSAGE_SIZE * pack.MsgPackSize;
                memcpy(svc + SVC_HDR, &enc, plen);
                svc[3] = pack_counter++;
                int err = set_svc_data(adv_coded, svc, SVC_HDR + plen);
                k_mutex_lock(&st_lock, K_FOREVER);
                if (err) st.tx_errors++; else st.coded_updates++;
                k_mutex_unlock(&st_lock);
            }
        }
        adv_start_stop(true);  // after the first data is in place
    }
}

K_THREAD_DEFINE(rid_tid, 3072, rid_thread, NULL, NULL, NULL, 7, 0, K_TICKS_FOREVER);

int rid_start(void)
{
    int err = bt_enable(NULL);
    if (err) {
        LOG_ERR("bt_enable: %d", err);
        return err;
    }
    err = adv_init();
    if (err) {
        LOG_ERR("advertising sets: %d", err);
        return err;
    }
    k_thread_start(rid_tid);
    return 0;
}

void rid_get_status(struct rid_status *out)
{
    k_mutex_lock(&st_lock, K_FOREVER);
    *out = st;
    k_mutex_unlock(&st_lock);
}

void rid_set_tx(bool on)
{
    k_mutex_lock(&st_lock, K_FOREVER);
    st.tx_on = on;
    k_mutex_unlock(&st_lock);
}

void rid_reset_takeoff(void)
{
    atomic_set(&reset_takeoff, 1);
}
