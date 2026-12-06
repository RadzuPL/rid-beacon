// SPDX-License-Identifier: Apache-2.0
#include "nmea.h"

#include <stdlib.h>
#include <string.h>

#define MAX_FIELDS 24

void nmea_init(struct nmea_state *s)
{
    memset(s, 0, sizeof(*s));
    s->hdop = s->pdop = s->vdop = -1;
    s->speed_mps = s->course_deg = -1;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Splits a copy of the sentence body into fields. Empty fields stay empty
// strings, which is how NMEA says "unknown".
static int split(char *body, char *f[], int max)
{
    int n = 0;
    f[n++] = body;
    for (char *p = body; *p && n < max; p++) {
        if (*p == ',') {
            *p = '\0';
            f[n++] = p + 1;
        }
    }
    return n;
}

static bool parse_time(const char *t, uint32_t *cs)
{
    if (strlen(t) < 6) return false;
    for (int i = 0; i < 6; i++)
        if (t[i] < '0' || t[i] > '9') return false;
    int hh = (t[0] - '0') * 10 + (t[1] - '0');
    int mm = (t[2] - '0') * 10 + (t[3] - '0');
    double ss = strtod(t + 4, NULL);
    if (hh > 23 || mm > 59 || ss < 0 || ss >= 61) return false;
    *cs = (uint32_t)(hh * 360000 + mm * 6000) + (uint32_t)(ss * 100.0 + 0.5);
    return true;
}

// ddmm.mmmm / dddmm.mmmm + hemisphere -> signed degrees
static bool parse_coord(const char *v, const char *hemi, int deg_digits, double *out)
{
    if (!*v || !*hemi) return false;
    const char *dot = strchr(v, '.');
    int intlen = dot ? (int)(dot - v) : (int)strlen(v);
    if (intlen != deg_digits + 2) return false;
    char deg[4] = {0};
    memcpy(deg, v, deg_digits);
    double d = atof(deg) + strtod(v + deg_digits, NULL) / 60.0;
    if (*hemi == 'S' || *hemi == 'W') d = -d;
    else if (*hemi != 'N' && *hemi != 'E') return false;
    *out = d;
    return true;
}

static float opt_float(const char *v)
{
    return *v ? (float)strtod(v, NULL) : -1.0f;
}

static enum nmea_sentence gga(struct nmea_state *s, char *f[], int n)
{
    // $xxGGA,time,lat,N,lon,E,quality,sats,hdop,alt,M,sep,M,age,station
    if (n < 12) return NMEA_BAD;
    uint32_t tod;
    if (!parse_time(f[1], &tod)) return NMEA_BAD;
    s->gga_tod_cs = tod;
    s->gga_seen = true;
    s->quality = atoi(f[6]);
    s->sats = atoi(f[7]);
    s->hdop = opt_float(f[8]);
    double lat, lon;
    if (s->quality > 0 && parse_coord(f[2], f[3], 2, &lat) && parse_coord(f[4], f[5], 3, &lon)) {
        s->lat = lat;
        s->lon = lon;
    } else {
        s->quality = 0;
    }
    s->alt_valid = *f[9] != '\0';
    s->alt_msl = s->alt_valid ? (float)strtod(f[9], NULL) : 0;
    s->geoid_sep = *f[11] ? (float)strtod(f[11], NULL) : 0;
    return NMEA_GGA;
}

static enum nmea_sentence rmc(struct nmea_state *s, char *f[], int n)
{
    // $xxRMC,time,status,lat,N,lon,E,speed_kn,course,ddmmyy,magvar,E[,mode[,navstatus]]
    if (n < 10) return NMEA_BAD;
    uint32_t tod;
    if (!parse_time(f[1], &tod)) return NMEA_BAD;
    s->rmc_tod_cs = tod;
    s->rmc_seen = true;
    s->rmc_active = f[2][0] == 'A';
    // NMEA 2.3+: mode indicator 'N' (no fix) or 'E' (dead reckoning) is not a real fix
    if (n > 12 && (f[12][0] == 'N' || f[12][0] == 'E')) s->rmc_active = false;
    s->speed_mps = *f[7] ? (float)(strtod(f[7], NULL) * 0.514444) : -1.0f;
    s->course_deg = opt_float(f[8]);
    s->date_valid = false;
    if (strlen(f[9]) == 6) {
        int d = atoi(f[9]);
        s->day = d / 10000;
        s->month = (d / 100) % 100;
        s->year = 2000 + d % 100;
        s->date_valid = s->day >= 1 && s->day <= 31 && s->month >= 1 && s->month <= 12;
    }
    return NMEA_RMC;
}

static enum nmea_sentence gsa(struct nmea_state *s, char *f[], int n)
{
    // $xxGSA,mode,fix,sv1..sv12,pdop,hdop,vdop[,system]
    if (n < 18) return NMEA_BAD;
    s->fix_type = atoi(f[2]);
    s->pdop = opt_float(f[15]);
    s->vdop = opt_float(f[17]);
    return NMEA_GSA;
}

enum nmea_sentence nmea_parse(struct nmea_state *s, const char *line)
{
    char buf[100];
    size_t len = strlen(line);
    if (len < 9 || len >= sizeof(buf) || line[0] != '$') return NMEA_BAD;
    const char *star = strrchr(line, '*');
    if (!star || star[1] == '\0' || star[2] == '\0') return NMEA_BAD;
    uint8_t sum = 0;
    for (const char *p = line + 1; p < star; p++) sum ^= (uint8_t)*p;
    int hi = hexval(star[1]), lo = hexval(star[2]);
    if (hi < 0 || lo < 0 || sum != (uint8_t)(hi << 4 | lo)) return NMEA_BAD;

    size_t body = (size_t)(star - line - 1);
    memcpy(buf, line + 1, body);
    buf[body] = '\0';
    char *f[MAX_FIELDS];
    int n = split(buf, f, MAX_FIELDS);
    if (strlen(f[0]) != 5) return NMEA_NONE;
    const char *type = f[0] + 2;  // skip the talker ID
    if (!strcmp(type, "GGA")) return gga(s, f, n);
    if (!strcmp(type, "RMC")) return rmc(s, f, n);
    if (!strcmp(type, "GSA")) return gsa(s, f, n);
    return NMEA_NONE;
}

bool nmea_epoch_complete(const struct nmea_state *s)
{
    return s->gga_seen && s->rmc_seen && s->gga_tod_cs == s->rmc_tod_cs && s->quality > 0 &&
           s->rmc_active;
}

int64_t nmea_unix_time(const struct nmea_state *s)
{
    if (!s->date_valid) return -1;
    // days from civil (Howard Hinnant), proleptic Gregorian
    int y = s->year - (s->month <= 2);
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int mp = (s->month + 9) % 12;
    int doy = (153 * mp + 2) / 5 + s->day - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + doe - 719468;
    return days * 86400 + s->rmc_tod_cs / 100;
}
