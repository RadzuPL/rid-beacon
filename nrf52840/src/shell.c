// SPDX-License-Identifier: Apache-2.0
// USB console commands: `rid show`, `rid set <key> <value>`, `rid gps`, ...
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include "config.h"
#include "gps.h"
#include "rid.h"

static int cmd_show(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(argc);
    ARG_UNUSED(argv);
    struct rid_config c;
    config_get(&c);
    shell_print(sh, "uas_id   %s", c.uas_id);
    shell_print(sh, "id_type  %u (1 serial, 2 CAA registration, 3 UTM, 4 session)", c.id_type);
    shell_print(sh, "ua_type  %u (2 multirotor)", c.ua_type);
    shell_print(sh, "operator %s", c.operator_id[0] ? c.operator_id : "(not sent)");
    shell_print(sh, "self_id  %s", c.self_id[0] ? c.self_id : "(not sent)");
    shell_print(sh, "category %u (0 undeclared, 1 open, 2 specific, 3 certified)", c.eu_category);
    shell_print(sh, "class    %u (0 undeclared, 1..7 = C0..C6)", c.eu_class);
    return 0;
}

static int cmd_set(const struct shell *sh, size_t argc, char **argv)
{
    // Join the remaining words so `rid set self_id my test flight` works.
    char value[32] = "";
    for (size_t i = 2; i < argc; i++) {
        if (i > 2) strncat(value, " ", sizeof(value) - strlen(value) - 1);
        strncat(value, argv[i], sizeof(value) - strlen(value) - 1);
    }
    if (argc < 3 && strcmp(argv[1], "operator") && strcmp(argv[1], "self_id")) {
        shell_error(sh, "usage: rid set <key> <value>");
        return -EINVAL;
    }
    int err = config_set(argv[1], value);
    if (err == -ENOENT) {
        shell_error(sh, "unknown key; keys: uas_id id_type ua_type operator self_id category class");
    } else if (err == -EINVAL) {
        shell_error(sh, "bad value (strings: printable ASCII, uas_id/operator max 20, self_id max 23)");
    } else if (err) {
        shell_error(sh, "saving failed: %d", err);
    } else {
        shell_print(sh, "saved");
    }
    return err;
}

static int cmd_reset(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(argc);
    ARG_UNUSED(argv);
    int err = config_reset();
    shell_print(sh, err ? "reset done with errors (%d)" : "back to defaults", err);
    return err;
}

static int cmd_gps(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(argc);
    ARG_UNUSED(argv);
    struct gps_snapshot g;
    struct rid_status r;
    gps_get(&g);
    rid_get_status(&r);
    int64_t now = k_uptime_get();
    const struct nmea_state *n = &g.nmea;
    shell_print(sh, "status     %s", fix_status_str(r.fix));
    shell_print(sh, "nmea       %u ok, %u bad, last %lld ms ago", g.lines, g.bad_lines,
                g.lines ? (long long)(now - g.last_line_ms) : -1LL);
    shell_print(sh, "fix        quality %d, type %dD, sats %d, HDOP %.1f, VDOP %.1f", n->quality,
                n->fix_type, n->sats, (double)n->hdop, (double)n->vdop);
    shell_print(sh, "pps        %u pulses, %s", g.pps_count,
                gps_pps_recent(&g, now) ? "locked" : "none in the last 1.5 s");
    shell_print(sh, "takeoff    %s", r.takeoff_known ? "captured" : "not yet");
    shell_print(sh, "tx         %s, legacy %u, long range %u, errors %u", r.tx_on ? "on" : "OFF",
                r.legacy_updates, r.coded_updates, r.tx_errors);
    // Position deliberately not printed: the console log may end up in a bug report.
    return 0;
}

static int cmd_nmea(const struct shell *sh, size_t argc, char **argv)
{
    bool on = argc > 1 && !strcmp(argv[1], "on");
    gps_set_echo(on);
    shell_print(sh, "raw NMEA echo %s", on ? "on (contains your position!)" : "off");
    return 0;
}

static int cmd_tx(const struct shell *sh, size_t argc, char **argv)
{
    bool on = argc > 1 && !strcmp(argv[1], "on");
    rid_set_tx(on);
    shell_print(sh, "broadcast %s (until reboot)", on ? "on" : "off");
    return 0;
}

static int cmd_takeoff(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(argc);
    ARG_UNUSED(argv);
    rid_reset_takeoff();
    shell_print(sh, "takeoff point cleared, the next good fix sets it again");
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(rid_cmds,
    SHELL_CMD_ARG(show, NULL, "Show the broadcast identity", cmd_show, 1, 0),
    SHELL_CMD_ARG(set, NULL, "rid set <key> <value>: uas_id id_type ua_type operator self_id category class",
                  cmd_set, 2, 8),
    SHELL_CMD_ARG(reset, NULL, "Back to defaults", cmd_reset, 1, 0),
    SHELL_CMD_ARG(gps, NULL, "GPS and broadcast status", cmd_gps, 1, 0),
    SHELL_CMD_ARG(nmea, NULL, "rid nmea on|off: echo raw NMEA", cmd_nmea, 2, 0),
    SHELL_CMD_ARG(tx, NULL, "rid tx on|off: stop/start broadcasting", cmd_tx, 2, 0),
    SHELL_CMD_ARG(takeoff, NULL, "Forget the takeoff point", cmd_takeoff, 1, 0),
    SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(rid, &rid_cmds, "rid-beacon commands", NULL);
