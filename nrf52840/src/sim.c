// SPDX-License-Identifier: Apache-2.0
#include "sim.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/random/random.h>
#include <zephyr/settings/settings.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PERIOD_S 60.0
#define M_PER_DEG_LAT 111320.0

K_MUTEX_DEFINE(sim_lock);
static bool center_set;
static double c_lat, c_lon;
static int radius_m = CONFIG_RID_SIM_RADIUS_M;
static int height_m = CONFIG_RID_SIM_HEIGHT_M;
static int offset_m = CONFIG_RID_SIM_OFFSET_M;

static int h_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg)
{
    if (!strcmp(name, "center")) {
        double v[2];
        if (len != sizeof(v) || read_cb(cb_arg, v, sizeof(v)) != sizeof(v)) return -EINVAL;
        c_lat = v[0];
        c_lon = v[1];
        center_set = true;
        return 0;
    }
    int32_t i;
    if (len != sizeof(i) || read_cb(cb_arg, &i, sizeof(i)) != sizeof(i)) return -EINVAL;
    if (!strcmp(name, "radius")) radius_m = i;
    else if (!strcmp(name, "height")) height_m = i;
    else if (!strcmp(name, "offset")) offset_m = i;
    else return -ENOENT;
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(sim, "sim", NULL, h_set, NULL, NULL);

int sim_init(void)
{
    // settings_subsys_init() is done by config_init()
    return settings_load_subtree("sim");
}

bool sim_get(int64_t now_ms, struct sim_pos *out)
{
    k_mutex_lock(&sim_lock, K_FOREVER);
    bool ok = center_set;
    double lat0 = c_lat, lon0 = c_lon;
    double r = radius_m;
    float h = (float)height_m;
    k_mutex_unlock(&sim_lock);
    if (!ok) return false;

    double t = (double)now_ms / 1000.0;
    double a = 2 * M_PI * fmod(t, PERIOD_S) / PERIOD_S;  // clockwise seen from above
    out->lat0 = lat0;
    out->lon0 = lon0;
    out->lat = lat0 + r * cos(a) / M_PER_DEG_LAT;
    out->lon = lon0 + r * sin(a) / (M_PER_DEG_LAT * cos(lat0 * M_PI / 180.0));
    out->height_m = h;
    out->speed_mps = (float)(2 * M_PI * r / PERIOD_S);
    out->direction_deg = (float)fmod(a * 180.0 / M_PI + 90.0, 360.0);
    return true;
}

int sim_set_center(double lat, double lon, double dist_m)
{
    // Uniform random bearing from the hardware RNG.
    double b = 2 * M_PI * (sys_rand32_get() / 4294967296.0);
    double v[2] = {
        lat + dist_m * cos(b) / M_PER_DEG_LAT,
        lon + dist_m * sin(b) / (M_PER_DEG_LAT * cos(lat * M_PI / 180.0)),
    };
    int err = settings_save_one("sim/center", v, sizeof(v));
    if (err) return err;
    k_mutex_lock(&sim_lock, K_FOREVER);
    c_lat = v[0];
    c_lon = v[1];
    center_set = true;
    k_mutex_unlock(&sim_lock);
    return 0;
}

int sim_clear(void)
{
    int err = settings_delete("sim/center");
    k_mutex_lock(&sim_lock, K_FOREVER);
    center_set = false;
    k_mutex_unlock(&sim_lock);
    return err;
}

static int save_int(const char *key, int *var, int v)
{
    int32_t i = v;
    int err = settings_save_one(key, &i, sizeof(i));
    if (err) return err;
    k_mutex_lock(&sim_lock, K_FOREVER);
    *var = v;
    k_mutex_unlock(&sim_lock);
    return 0;
}

int sim_set_radius(int r)
{
    if (r < 0 || r > 5000) return -EINVAL;
    return save_int("sim/radius", &radius_m, r);
}

int sim_set_height(int h)
{
    if (h < -100 || h > 1000) return -EINVAL;
    return save_int("sim/height", &height_m, h);
}

int sim_set_offset(int o)
{
    if (o < 0 || o > 5000) return -EINVAL;
    return save_int("sim/offset", &offset_m, o);
}

int sim_get_offset(void)
{
    k_mutex_lock(&sim_lock, K_FOREVER);
    int o = offset_m;
    k_mutex_unlock(&sim_lock);
    return o;
}

void sim_describe(int *r, int *h, bool *set)
{
    k_mutex_lock(&sim_lock, K_FOREVER);
    *r = radius_m;
    *h = height_m;
    *set = center_set;
    k_mutex_unlock(&sim_lock);
}
