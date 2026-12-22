/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <stdlib.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <screen_backlight.h>
LOG_MODULE_REGISTER(lab_backlight, LOG_LEVEL_INF);

static struct pwm_dt_spec pwm;
static bool ready, on = true, manual_off;
static uint8_t level = CONFIG_DONGLE_SCREEN_DEFAULT_BRIGHTNESS;
static uint8_t current, from, target;
static int64_t last_activity, fade_start;
static uint32_t duration;

enum request { BL_ACTIVITY, BL_UP, BL_DOWN, BL_TOGGLE, BL_RECONNECT };
K_MSGQ_DEFINE(requests, sizeof(enum request), 16, 4);

static int apply(uint8_t value) {
    int rc = pwm_set_pulse_dt(&pwm, (uint64_t)pwm.period * value / 100);
    if (rc) {
        ready = false;
        LOG_ERR("PWM rc=%d; backlight updates stopped", rc);
    } else {
        current = value;
    }
    return rc;
}

static void fade_to(uint8_t value) {
    from = current;
    target = value;
    fade_start = k_uptime_get();
    duration = CLAMP(abs((int)target - from) * 20, 500, 1000);
}

/* All mutable brightness state is owned by the display queue. No float math,
 * sleeping fade thread, or idle thread can race the next brightness request.
 */
void screen_backlight_tick(void) {
    if (!ready) {
        return;
    }
    enum request req;
    while (!k_msgq_get(&requests, &req, K_NO_WAIT)) {
        last_activity = k_uptime_get();
        switch (req) {
        case BL_UP:
            level = MIN(level + CONFIG_DONGLE_SCREEN_BRIGHTNESS_STEP,
                        CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS);
            on = true;
            manual_off = false;
            break;
        case BL_DOWN:
            if (level <= CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS) {
                on = false;
                manual_off = true;
            } else {
                level = MAX((int)level - CONFIG_DONGLE_SCREEN_BRIGHTNESS_STEP,
                            CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS);
            }
            break;
        case BL_TOGGLE:
            on = !on;
            manual_off = !on;
            break;
        case BL_ACTIVITY:
        case BL_RECONNECT:
            if (!manual_off) {
                on = true;
            }
            break;
        }
        uint8_t next = on ? level : 0;
        if (next != target) {
            fade_to(next);
        }
    }
#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
    if (on &&
        k_uptime_get() - last_activity >= (int64_t)CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S * 1000) {
        on = false;
        manual_off = false;
        fade_to(0);
    }
#endif
    if (current == target) {
        return;
    }
    uint32_t elapsed = MIN(k_uptime_get() - fade_start, duration);
    /* Smoothstep 0..1024; intermediates fit uint32_t. */
    uint32_t t = elapsed * 1024 / duration;
    uint32_t eased = (t * t * (3072 - 2 * t)) >> 20;
    int value = from + ((int)target - from) * (int)eased / 1024;
    if (value != current) {
        apply(value);
    }
}

int screen_backlight_init(const struct pwm_dt_spec *device_pwm) {
    pwm = *device_pwm;
    int rc = device_is_ready(pwm.dev) ? 0 : device_init(pwm.dev);
    if (rc) {
        return rc;
    }
    ready = true;
    return apply(0);
}

void screen_backlight_start(void) {
    level = CLAMP((int)level + CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER,
                  CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS, CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS);
    last_activity = k_uptime_get();
    fade_to(level);
}

int screen_backlight_test(void) { return ready ? apply(50) : -ENODEV; }

void brightness_wake_screen_on_reconnect(void) {
    enum request req = BL_RECONNECT;
    k_msgq_put(&requests, &req, K_NO_WAIT);
}

static int key_event(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (!ev || !ev->state || !zmk_display_is_initialized()) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    enum request req = BL_ACTIVITY;
#if CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL
    /* Only keyboard usages may control brightness (consumer usages can overlap). */
    if (ev->usage_page == 0x07) {
        if (ev->keycode == CONFIG_DONGLE_SCREEN_BRIGHTNESS_UP_KEYCODE) {
            req = BL_UP;
        } else if (ev->keycode == CONFIG_DONGLE_SCREEN_BRIGHTNESS_DOWN_KEYCODE) {
            req = BL_DOWN;
        } else if (ev->keycode == CONFIG_DONGLE_SCREEN_TOGGLE_KEYCODE) {
            req = BL_TOGGLE;
        }
    }
#endif
    if (k_msgq_put(&requests, &req, K_NO_WAIT)) {
        LOG_WRN("brightness request queue full");
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(screen_backlight, key_event);
ZMK_SUBSCRIPTION(screen_backlight, zmk_keycode_state_changed);
