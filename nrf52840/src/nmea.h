// SPDX-License-Identifier: Apache-2.0
// Minimal NMEA 0183 parser for the GPS beacon: GGA, RMC and GSA from any
// talker (GP, GN, GL, GB, BD...). Pure C, no Zephyr dependencies, so it runs
// in the host tests as well.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum nmea_sentence {
    NMEA_NONE = 0,   // ignored sentence (GSV, VTG, TXT, ...)
    NMEA_GGA,
    NMEA_RMC,
    NMEA_GSA,
    NMEA_BAD = -1,   // bad checksum or malformed
};

struct nmea_state {
    // GGA
    uint32_t gga_tod_cs;      // time of day of the GGA fix, centiseconds
    bool gga_seen;
    int quality;              // 0 = no fix, 1 = GPS, 2 = DGPS, ...
    int sats;                 // satellites used
    float hdop;               // < 0 if unknown
    double lat, lon;          // degrees, valid only when quality > 0
    bool alt_valid;
    float alt_msl;            // metres above mean sea level
    float geoid_sep;          // metres, geoid above the WGS84 ellipsoid

    // RMC
    uint32_t rmc_tod_cs;
    bool rmc_seen;
    bool rmc_active;          // status 'A'
    bool date_valid;
    int year, month, day;     // UTC date (year with century)
    float speed_mps;          // < 0 if unknown
    float course_deg;         // < 0 if unknown

    // GSA
    int fix_type;             // 1 = none, 2 = 2D, 3 = 3D (0 if never seen)
    float pdop, vdop;         // < 0 if unknown
};

void nmea_init(struct nmea_state *s);

// Parses one sentence without the line ending, e.g. "$GNGGA,...*4F".
// Returns which sentence updated the state.
enum nmea_sentence nmea_parse(struct nmea_state *s, const char *line);

// True when GGA and RMC describe the same epoch and both report a fix.
bool nmea_epoch_complete(const struct nmea_state *s);

// Seconds since 1970-01-01 UTC for the RMC epoch, or -1 without a date.
int64_t nmea_unix_time(const struct nmea_state *s);
