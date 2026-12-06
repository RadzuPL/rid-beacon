// SPDX-License-Identifier: Apache-2.0
// Host tests for the NMEA parser and the fix gate. CI builds and runs them
// (see .github/workflows/build.yml, job host-tests).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fix.h"
#include "nmea.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define NEAR(a, b, eps) CHECK(fabs((double)(a) - (double)(b)) < (eps))

// Adds "*XX" to a sentence body that starts with '$'.
static const char *ck(const char *body)
{
    static char out[128];
    unsigned sum = 0;
    for (const char *p = body + 1; *p; p++) sum ^= (unsigned char)*p;
    snprintf(out, sizeof(out), "%s*%02X", body, sum);
    return out;
}

int main(void)
{
    struct nmea_state s;
    nmea_init(&s);

    // Checksum is checked
    CHECK(nmea_parse(&s, "$GNGGA,120000.000,5000.0000,N,01900.0000,E,1,08,0.9,250.0,M,40.0,M,,*00") == NMEA_BAD);
    CHECK(!s.gga_seen);

    // Cold start: ATGM336H talks, but has no fix yet
    CHECK(nmea_parse(&s, ck("$GNGGA,,,,,,0,00,25.5,,,,,,")) == NMEA_BAD);  // no time yet
    CHECK(nmea_parse(&s, ck("$GNRMC,115959.000,V,,,,,,,061226,,,N,V")) == NMEA_RMC);
    CHECK(!s.rmc_active);
    CHECK(nmea_parse(&s, ck("$GNGGA,115959.000,,,,,0,00,25.5,,,,,,")) == NMEA_GGA);
    CHECK(s.quality == 0);
    CHECK(!nmea_epoch_complete(&s));
    CHECK(nmea_parse(&s, ck("$GPTXT,01,01,01,ANTENNA OPEN")) == NMEA_NONE);

    // Fix (synthetic point, not a real place of interest)
    CHECK(nmea_parse(&s, ck("$GNGGA,120000.000,5000.0000,N,01930.0000,E,1,09,0.8,250.0,M,40.0,M,,")) == NMEA_GGA);
    CHECK(nmea_parse(&s, ck("$GNGSA,A,3,01,02,03,04,05,06,07,08,09,,,,1.4,0.8,1.1,1")) == NMEA_GSA);
    CHECK(!nmea_epoch_complete(&s));  // RMC of this epoch not seen yet
    CHECK(nmea_parse(&s, ck("$GNRMC,120000.000,A,5000.0000,N,01930.0000,E,10.0,90.0,061226,,,A,V")) == NMEA_RMC);
    CHECK(nmea_epoch_complete(&s));
    NEAR(s.lat, 50.0, 1e-9);
    NEAR(s.lon, 19.5, 1e-9);
    CHECK(s.sats == 9);
    NEAR(s.hdop, 0.8, 1e-6);
    NEAR(s.vdop, 1.1, 1e-6);
    CHECK(s.fix_type == 3);
    NEAR(s.alt_msl, 250.0, 1e-6);
    NEAR(s.geoid_sep, 40.0, 1e-6);
    NEAR(s.speed_mps, 5.14444, 1e-4);
    NEAR(s.course_deg, 90.0, 1e-6);
    CHECK(nmea_unix_time(&s) == 1796558400LL);  // 2026-12-06 12:00:00 UTC

    // Southern / western hemispheres
    CHECK(nmea_parse(&s, ck("$GPGGA,120001.000,3330.0000,S,07030.0000,W,1,05,1.5,10.0,M,0.0,M,,")) == NMEA_GGA);
    NEAR(s.lat, -33.5, 1e-9);
    NEAR(s.lon, -70.5, 1e-9);

    // Fix gate
    struct nmea_state g;
    nmea_init(&g);
    nmea_parse(&g, ck("$GNGGA,120000.000,5000.0000,N,01930.0000,E,1,09,0.8,250.0,M,40.0,M,,"));
    nmea_parse(&g, ck("$GNGSA,A,3,01,02,03,04,05,06,07,08,09,,,,1.4,0.8,1.1,1"));
    nmea_parse(&g, ck("$GNRMC,120000.000,A,5000.0000,N,01930.0000,E,10.0,90.0,061226,,,A,V"));
    struct fix_gate cfg = {.max_hdop = 5.0f, .min_sats = 4, .max_age_ms = 2500, .require_3d = true,
                           .require_pps = false};
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_OK);
    CHECK(fix_usable(&g, &cfg, 4000, 0, false) == FIX_STALE);
    cfg.require_pps = true;
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_NO_PPS);
    CHECK(fix_usable(&g, &cfg, 1000, 0, true) == FIX_OK);
    cfg.require_pps = false;
    g.fix_type = 2;
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_NOT_3D);
    g.fix_type = 3;
    g.hdop = 9.0f;
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_POOR_DOP);
    g.hdop = 0.8f;
    g.sats = 3;
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_FEW_SATS);
    g.sats = 9;
    g.rmc_active = false;
    CHECK(fix_usable(&g, &cfg, 1000, 0, false) == FIX_NONE);

    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("nmea: all tests passed\n");
    return 0;
}
