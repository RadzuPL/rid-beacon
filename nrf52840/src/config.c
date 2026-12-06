// SPDX-License-Identifier: Apache-2.0
#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include "opendroneid.h"

LOG_MODULE_REGISTER(config, LOG_LEVEL_INF);

K_MUTEX_DEFINE(cfg_lock);
static struct rid_config cfg;

static void defaults(struct rid_config *c)
{
    memset(c, 0, sizeof(*c));
    // A unique, obviously non-official ID: "RIDB-" + 15 hex digits of the chip ID.
    uint8_t dev[8] = {0};
    ssize_t n = hwinfo_get_device_id(dev, sizeof(dev));
    if (n < 0) n = 0;
    char hex[17] = {0};
    for (int i = 0; i < 8; i++) snprintf(hex + 2 * i, 3, "%02X", dev[i]);
    snprintf(c->uas_id, sizeof(c->uas_id), "RIDB-%.15s", hex);
    c->id_type = ODID_IDTYPE_SERIAL_NUMBER;
    c->ua_type = ODID_UATYPE_HELICOPTER_OR_MULTIROTOR;
    strcpy(c->self_id, "rid-beacon test");
    c->eu_category = ODID_CATEGORY_EU_UNDECLARED;
    c->eu_class = ODID_CLASS_EU_UNDECLARED;
}

struct field {
    const char *key;
    bool is_str;
    size_t off, size;  // strings: buffer; numbers: uint8_t
    int max;           // numbers: highest allowed value
};

static const struct field fields[] = {
    {"uas_id", true, offsetof(struct rid_config, uas_id), sizeof(cfg.uas_id), 0},
    {"id_type", false, offsetof(struct rid_config, id_type), 1, 4},
    {"ua_type", false, offsetof(struct rid_config, ua_type), 1, 15},
    {"operator", true, offsetof(struct rid_config, operator_id), sizeof(cfg.operator_id), 0},
    {"self_id", true, offsetof(struct rid_config, self_id), sizeof(cfg.self_id), 0},
    {"category", false, offsetof(struct rid_config, eu_category), 1, 3},
    {"class", false, offsetof(struct rid_config, eu_class), 1, 7},
};

static const struct field *find(const char *key)
{
    for (size_t i = 0; i < ARRAY_SIZE(fields); i++)
        if (!strcmp(fields[i].key, key)) return &fields[i];
    return NULL;
}

// Remote ID strings are printable ASCII only.
static bool printable(const char *s)
{
    for (; *s; s++)
        if (*s < 0x20 || *s > 0x7e) return false;
    return true;
}

static int apply(struct rid_config *c, const struct field *f, const char *value)
{
    uint8_t *p = (uint8_t *)c + f->off;
    if (f->is_str) {
        if (strlen(value) >= f->size || !printable(value)) return -EINVAL;
        memset(p, 0, f->size);
        memcpy(p, value, strlen(value));
        return 0;
    }
    char *end;
    long v = strtol(value, &end, 10);
    if (*value == '\0' || *end != '\0' || v < 0 || v > f->max) return -EINVAL;
    *p = (uint8_t)v;
    return 0;
}

static int h_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg)
{
    const struct field *f = find(name);
    if (!f) return -ENOENT;
    char buf[32] = {0};
    if (len >= sizeof(buf)) return -EINVAL;
    ssize_t n = read_cb(cb_arg, buf, len);
    if (n < 0) return (int)n;
    buf[n] = '\0';  // records carry their NUL already; this covers short reads
    if (apply(&cfg, f, buf) != 0) LOG_WRN("ignoring bad stored value for %s", name);
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(rid, "rid", NULL, h_set, NULL, NULL);

int config_init(void)
{
    defaults(&cfg);
    int err = settings_subsys_init();
    if (err) {
        LOG_ERR("settings init failed (%d), using defaults", err);
        return err;
    }
    return settings_load_subtree("rid");
}

void config_get(struct rid_config *out)
{
    k_mutex_lock(&cfg_lock, K_FOREVER);
    *out = cfg;
    k_mutex_unlock(&cfg_lock);
}

int config_set(const char *key, const char *value)
{
    const struct field *f = find(key);
    if (!f) return -ENOENT;
    k_mutex_lock(&cfg_lock, K_FOREVER);
    struct rid_config tmp = cfg;
    int err = apply(&tmp, f, value);
    if (!err) {
        char path[24];
        snprintf(path, sizeof(path), "rid/%s", key);
        // Stored as text with its NUL, so an empty value (= "do not send")
        // is a 1-byte record and not a deletion that would restore the default.
        err = settings_save_one(path, value, strlen(value) + 1);
        if (!err) cfg = tmp;
    }
    k_mutex_unlock(&cfg_lock);
    return err;
}

int config_reset(void)
{
    k_mutex_lock(&cfg_lock, K_FOREVER);
    int err = 0;
    for (size_t i = 0; i < ARRAY_SIZE(fields); i++) {
        char path[24];
        snprintf(path, sizeof(path), "rid/%s", fields[i].key);
        int e = settings_delete(path);
        if (e && e != -ENOENT) err = e;
    }
    defaults(&cfg);
    k_mutex_unlock(&cfg_lock);
    return err;
}
