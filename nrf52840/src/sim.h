// SPDX-License-Identifier: Apache-2.0
// Simulated flight for the build without GPS (CONFIG_RID_SIM): a drone
// circling a point that is set over the USB console and kept in flash.
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct sim_pos {
    double lat, lon;      // drone
    double lat0, lon0;    // circle center (= operator / takeoff point)
    float height_m;       // above the center point
    float speed_mps;
    float direction_deg;
};

int sim_init(void);
// False until a center has been set with `rid pos`.
bool sim_get(int64_t now_ms, struct sim_pos *out);

// Moves (lat, lon) `dist_m` in a random direction and stores only the result.
int sim_set_center(double lat, double lon, double dist_m);
int sim_clear(void);
int sim_set_radius(int radius_m);
int sim_set_height(int height_m);
// Default distance for `rid pos` without an explicit distance.
int sim_set_offset(int offset_m);
int sim_get_offset(void);
void sim_describe(int *radius_m, int *height_m, bool *center_set);
