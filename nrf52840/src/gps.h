// SPDX-License-Identifier: Apache-2.0
// ATGM336H (or any NMEA GPS) on a UART, plus the optional PPS input.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "nmea.h"

struct gps_snapshot {
    struct nmea_state nmea;
    int64_t epoch_ms;      // uptime when the last complete GGA+RMC epoch arrived (0 = never)
    uint32_t epoch_seq;    // increments with every complete epoch
    float vspeed_mps;      // from consecutive epochs, NAN if unknown
    int64_t last_line_ms;  // last valid NMEA sentence
    uint32_t lines, bad_lines;
    uint32_t last_pps_ms;  // 32-bit uptime of the last pulse (valid if pps_count > 0)
    uint32_t pps_count;
};

int gps_start(void);
void gps_get(struct gps_snapshot *out);
bool gps_pps_recent(const struct gps_snapshot *g, int64_t now_ms);
// Copy raw NMEA to the console (debugging)
void gps_set_echo(bool on);
