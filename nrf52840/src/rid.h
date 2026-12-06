// SPDX-License-Identifier: Apache-2.0
// Builds the Remote ID messages from the config and the GPS, and broadcasts
// them over BLE 4 legacy advertising and BLE 5 Long Range (Coded PHY).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fix.h"

struct rid_status {
    enum fix_status fix;
    bool takeoff_known;
    bool tx_on;
    uint32_t legacy_updates, coded_updates;
    uint32_t tx_errors;
};

int rid_start(void);
void rid_get_status(struct rid_status *out);
void rid_set_tx(bool on);
// Forget the takeoff point; the next good fix becomes the new one.
void rid_reset_takeoff(void);
