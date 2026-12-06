// SPDX-License-Identifier: Apache-2.0
// Identity of the beacon, kept in flash (Zephyr settings) and changed over
// the USB console. Nothing personal is compiled into the firmware.
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct rid_config {
    char uas_id[21];       // Basic ID, up to 20 characters
    uint8_t id_type;       // ODID_idtype_t: 1 serial, 2 CAA registration, 3 UTM, 4 session
    uint8_t ua_type;       // ODID_uatype_t: 2 = helicopter or multirotor
    char operator_id[21];  // EU: public part of the operator registration number; empty = not sent
    char self_id[24];      // free text, up to 23 characters; empty = not sent
    uint8_t eu_category;   // ODID_category_EU_t: 0 undeclared, 1 open, 2 specific, 3 certified
    uint8_t eu_class;      // ODID_class_EU_t: 0 undeclared, 1..7 = C0..C6
};

int config_init(void);
void config_get(struct rid_config *out);
// Returns 0 or a negative errno. key: uas_id, id_type, ua_type, operator, self_id, category, class
int config_set(const char *key, const char *value);
int config_reset(void);
