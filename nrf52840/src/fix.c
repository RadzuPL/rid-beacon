// SPDX-License-Identifier: Apache-2.0
#include "fix.h"

enum fix_status fix_usable(const struct nmea_state *s, const struct fix_gate *g, int64_t now_ms,
                           int64_t epoch_ms, bool pps_recent)
{
    if (!nmea_epoch_complete(s) || !s->alt_valid) return FIX_NONE;
    if (now_ms - epoch_ms > (int64_t)g->max_age_ms) return FIX_STALE;
    if (g->require_3d && s->fix_type != 3) return FIX_NOT_3D;
    if (s->sats < g->min_sats) return FIX_FEW_SATS;
    if (s->hdop < 0 || s->hdop > g->max_hdop) return FIX_POOR_DOP;
    if (g->require_pps && !pps_recent) return FIX_NO_PPS;
    return FIX_OK;
}

const char *fix_status_str(enum fix_status st)
{
    switch (st) {
    case FIX_OK: return "fix";
    case FIX_NONE: return "no fix";
    case FIX_STALE: return "stale (no NMEA)";
    case FIX_NOT_3D: return "2D only";
    case FIX_POOR_DOP: return "HDOP too high";
    case FIX_FEW_SATS: return "too few satellites";
    case FIX_NO_PPS: return "no PPS";
    }
    return "?";
}
