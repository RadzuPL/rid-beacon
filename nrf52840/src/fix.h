// SPDX-License-Identifier: Apache-2.0
// The rule that decides whether a GPS solution may be broadcast. Pure C.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "nmea.h"

struct fix_gate {
    float max_hdop;      // reject worse geometry
    int min_sats;
    uint32_t max_age_ms; // a fix older than this is stale
    bool require_3d;     // GSA fix type 3 (altitude is needed for Remote ID)
    bool require_pps;    // also demand a recent PPS pulse
};

enum fix_status {
    FIX_OK = 0,
    FIX_NONE,      // receiver reports no fix
    FIX_STALE,     // no complete epoch recently (GPS silent or unplugged)
    FIX_NOT_3D,
    FIX_POOR_DOP,
    FIX_FEW_SATS,
    FIX_NO_PPS,
};

// now_ms / epoch_ms: uptime now and when the last complete epoch arrived.
enum fix_status fix_usable(const struct nmea_state *s, const struct fix_gate *g, int64_t now_ms,
                           int64_t epoch_ms, bool pps_recent);

const char *fix_status_str(enum fix_status st);
