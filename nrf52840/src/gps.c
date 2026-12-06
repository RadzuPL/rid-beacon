// SPDX-License-Identifier: Apache-2.0
#include "gps.h"

#include <math.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>

LOG_MODULE_REGISTER(gps, LOG_LEVEL_INF);

#define LINE_MAX 100

static const struct device *const uart = DEVICE_DT_GET(DT_CHOSEN(rid_gps_uart));

#define USER_NODE DT_PATH(zephyr_user)
#if DT_NODE_HAS_PROP(USER_NODE, pps_gpios)
static const struct gpio_dt_spec pps = GPIO_DT_SPEC_GET(USER_NODE, pps_gpios);
static struct gpio_callback pps_cb;
#define HAVE_PPS 1
#else
#define HAVE_PPS 0
#endif

K_MSGQ_DEFINE(line_q, LINE_MAX, 8, 4);
K_MUTEX_DEFINE(lock);

static struct gps_snapshot state;
static atomic_t pps_count;
static atomic_t pps_ms;  // k_uptime_get_32() of the last pulse; compared with 32-bit wrap
static volatile bool echo;

static char isr_line[LINE_MAX];
static size_t isr_len;

static void uart_isr(const struct device *dev, void *user)
{
    ARG_UNUSED(user);
    uart_irq_update(dev);
    while (uart_irq_rx_ready(dev)) {
        uint8_t buf[32];
        int n = uart_fifo_read(dev, buf, sizeof(buf));
        if (n <= 0) break;
        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];
            if (c == '$') isr_len = 0;  // resync on every sentence start
            if (c == '\r' || c == '\n') {
                if (isr_len > 0) {
                    isr_line[isr_len] = '\0';
                    (void)k_msgq_put(&line_q, isr_line, K_NO_WAIT);  // drop if the parser lags
                }
                isr_len = 0;
            } else if (isr_len < LINE_MAX - 1) {
                isr_line[isr_len++] = c;
            } else {
                isr_len = 0;  // overlong line: garbage
            }
        }
    }
}

#if HAVE_PPS
static void pps_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    atomic_set(&pps_ms, (atomic_val_t)k_uptime_get_32());
    atomic_inc(&pps_count);
}
#endif

static void gps_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    char line[LINE_MAX];
    uint32_t prev_tod = UINT32_MAX;
    float prev_alt = 0;

    for (;;) {
        k_msgq_get(&line_q, line, K_FOREVER);
        if (echo) printk("%s\n", line);
        int64_t now = k_uptime_get();

        k_mutex_lock(&lock, K_FOREVER);
        enum nmea_sentence t = nmea_parse(&state.nmea, line);
        if (t == NMEA_BAD) {
            state.bad_lines++;
        } else {
            state.lines++;
            state.last_line_ms = now;
        }
        // A new epoch is complete when the second of its GGA/RMC pair arrives.
        if ((t == NMEA_GGA || t == NMEA_RMC) && nmea_epoch_complete(&state.nmea) &&
            state.nmea.gga_tod_cs != prev_tod) {
            const struct nmea_state *n = &state.nmea;
            float alt = n->alt_msl + n->geoid_sep;
            float dt = (float)((int32_t)n->gga_tod_cs - (int32_t)prev_tod) / 100.0f;
            if (prev_tod != UINT32_MAX && n->alt_valid && dt > 0 && dt <= 2.0f) {
                float v = (alt - prev_alt) / dt;
                // light low-pass: GPS altitude is noisy
                state.vspeed_mps = isnan(state.vspeed_mps) ? v : 0.7f * state.vspeed_mps + 0.3f * v;
            } else {
                state.vspeed_mps = NAN;
            }
            prev_tod = n->gga_tod_cs;
            prev_alt = alt;
            state.epoch_ms = now;
            state.epoch_seq++;
        }
        k_mutex_unlock(&lock);
    }
}

K_THREAD_DEFINE(gps_tid, 2048, gps_thread, NULL, NULL, NULL, 6, 0, K_TICKS_FOREVER);

int gps_start(void)
{
    nmea_init(&state.nmea);
    state.vspeed_mps = NAN;
    if (!device_is_ready(uart)) {
        LOG_ERR("GPS UART not ready");
        return -ENODEV;
    }
    uart_irq_callback_user_data_set(uart, uart_isr, NULL);
    uart_irq_rx_enable(uart);

#if HAVE_PPS
    if (gpio_is_ready_dt(&pps) && gpio_pin_configure_dt(&pps, GPIO_INPUT) == 0 &&
        gpio_pin_interrupt_configure_dt(&pps, GPIO_INT_EDGE_TO_ACTIVE) == 0) {
        gpio_init_callback(&pps_cb, pps_isr, BIT(pps.pin));
        gpio_add_callback(pps.port, &pps_cb);
    } else {
        LOG_WRN("PPS input not available");
    }
#endif
    k_thread_start(gps_tid);
    return 0;
}

void gps_get(struct gps_snapshot *out)
{
    k_mutex_lock(&lock, K_FOREVER);
    *out = state;
    k_mutex_unlock(&lock);
    out->pps_count = (uint32_t)atomic_get(&pps_count);
    out->last_pps_ms = (uint32_t)atomic_get(&pps_ms);
}

bool gps_pps_recent(const struct gps_snapshot *g, int64_t now_ms)
{
    return g->pps_count > 0 && (uint32_t)now_ms - g->last_pps_ms < 1500u;
}

void gps_set_echo(bool on)
{
    echo = on;
}
