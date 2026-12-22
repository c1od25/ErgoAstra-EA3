/* SPDX-License-Identifier: MIT */
#include <zephyr/device.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zmk_feature_trimode/mode.h>

#include "../controls/lab_bt_internal.h"
#include "lab_mode_rgb.h"

LOG_MODULE_REGISTER(lab_mode_rgb, CONFIG_LOG_DEFAULT_LEVEL);
static const struct device *const rgb = DEVICE_DT_GET(DT_NODELABEL(lab_rgb));

/* WS2812 can wait ten seconds for a TX slab. Never occupy the system
 * workqueue (matrix, mode selector, transport changes) while waiting. */
static struct k_work_q rgb_queue;
K_THREAD_STACK_DEFINE(rgb_stack, 1536);

static int rgb_init(void) {
    k_work_queue_start(&rgb_queue, rgb_stack, K_THREAD_STACK_SIZEOF(rgb_stack),
                       K_PRIO_PREEMPT(5), NULL);
    return 0;
}
SYS_INIT(rgb_init, APPLICATION, 80);

static void drop_tx(void) {
    const struct device *bus = DEVICE_DT_GET(DT_BUS(DT_NODELABEL(lab_rgb)));
    (void)i2s_trigger(bus, I2S_DIR_TX, I2S_TRIGGER_DROP);
}

static int detent = -1;
static atomic_t requested = ATOMIC_INIT(-1);
static atomic_t clear_requested;
static int rendered = -2;
static uint8_t clear_phases_left;
static int64_t clear_next_at;

static void render(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(rgb_work, render);

static void render(struct k_work *work) {
    ARG_UNUSED(work);
    bool clear = atomic_set(&clear_requested, 0);
    int next = atomic_get(&requested);
    if (next != detent) {
        detent = next;
        clear_phases_left = 0;
    }
    if (detent < 0 || !device_is_ready(rgb)) {
        return;
    }

    int64_t now = k_uptime_get();
    if (clear && detent == LAB_MODE_BLE) {
        clear_phases_left = 6;
        clear_next_at = now;
    }
    if (clear_phases_left && now < clear_next_at) {
        k_work_schedule_for_queue(&rgb_queue, &rgb_work, K_MSEC(clear_next_at - now));
        return;
    }

    int color = clear_phases_left && clear_phases_left % 2 == 0 ? -1 : detent;
    if (color != rendered) {
        struct led_rgb pixel = {
            .r = color == LAB_MODE_WIRED ? 16 : 0,
            .g = color == LAB_MODE_DONGLE ? 16 : 0,
            .b = color == LAB_MODE_BLE ? 16 : 0,
        };
        int err = led_strip_update_rgb(rgb, &pixel, 1);
        if (err) {
            LOG_WRN("Mode RGB write failed: %d", err);
            drop_tx();
            rendered = -2;
            k_work_schedule_for_queue(&rgb_queue, &rgb_work, K_MSEC(100));
            return;
        }
        rendered = color;
    }

    if (clear_phases_left && --clear_phases_left) {
        clear_next_at = k_uptime_get() + LAB_BT_FEEDBACK_PHASE_MS;
        k_work_schedule_for_queue(&rgb_queue, &rgb_work, K_MSEC(LAB_BT_FEEDBACK_PHASE_MS));
    }
}

void lab_mode_rgb_set_detent(uint8_t mode) {
    if (atomic_set(&requested, mode) == mode) {
        return;
    }
    k_work_reschedule_for_queue(&rgb_queue, &rgb_work, K_NO_WAIT);
}

void lab_mode_rgb_confirm_clear(void) {
    atomic_set(&clear_requested, 1);
    k_work_reschedule_for_queue(&rgb_queue, &rgb_work, K_NO_WAIT);
}
