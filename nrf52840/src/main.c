// SPDX-License-Identifier: Apache-2.0
// rid-beacon for nRF52840: Remote ID over BLE 4 legacy and BLE 5 Long Range,
// position from an NMEA GPS (ATGM336H). No fix means no position: the
// Location message then carries "unknown" in every field.
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "config.h"
#include "gps.h"
#include "rid.h"
#include "sim.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#if DT_NODE_EXISTS(DT_ALIAS(led0))
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
#define HAVE_LED 1
#else
#define HAVE_LED 0
#endif

int main(void)
{
    LOG_INF("rid-beacon %s", RID_VERSION);
    config_init();
#if CONFIG_RID_SIM
    sim_init();
    LOG_WRN("SIMULATED flight, no GPS: set the circle center with `rid pos <lat> <lon>`");
#else
    gps_start();
#endif
    if (rid_start() != 0) LOG_ERR("Bluetooth failed, nothing will be broadcast");

#if HAVE_LED
    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
#endif
    // LED: short blink every second = fix and broadcasting; fast blink = no
    // fix (identity only, no position); off = broadcast stopped.
    for (;;) {
        struct rid_status r;
        rid_get_status(&r);
#if HAVE_LED
        if (!r.tx_on) {
            gpio_pin_set_dt(&led, 0);
            k_msleep(1000);
        } else if (r.fix == FIX_OK) {
            gpio_pin_set_dt(&led, 1);
            k_msleep(50);
            gpio_pin_set_dt(&led, 0);
            k_msleep(950);
        } else {
            for (int i = 0; i < 4; i++) {
                gpio_pin_toggle_dt(&led);
                k_msleep(125);
            }
            gpio_pin_set_dt(&led, 0);
            k_msleep(500);
        }
#else
        k_msleep(1000);
#endif
    }
    return 0;
}
