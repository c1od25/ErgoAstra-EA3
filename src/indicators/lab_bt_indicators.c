/* SPDX-License-Identifier: Apache-2.0 */

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>
#include <zmk/activity.h>
#include <zmk/ble.h>
#include <zmk_feature_split_aux/aux_control.h>
#include <zmk_feature_trimode/mode.h>

#include "../lab_bt_controls.h"

#include "../controls/lab_bt_internal.h"
#include "lab_mode_rgb.h"
LOG_MODULE_REGISTER(lab_bt_indicators, CONFIG_LOG_DEFAULT_LEVEL);
#define CONTROL_NODE DT_NODELABEL(lab_bt_controls)

static const struct gpio_dt_spec profile_led = GPIO_DT_SPEC_GET(CONTROL_NODE, profile_led_gpios);
static const struct gpio_dt_spec clear_led = GPIO_DT_SPEC_GET(CONTROL_NODE, clear_led_gpios);
static const struct gpio_dt_spec blue_led = GPIO_DT_SPEC_GET(DT_NODELABEL(lab_blue), gpios);
/* A failed configure must not be mistaken for a successful output write. */
static int profile_output = -1;
static int clear_output = -1;
static int blue_output = -1;
static int64_t retry_at;

static int configure_led(const struct gpio_dt_spec *led, int *output, int active) {
    if (*output >= 0) {
        return 0;
    }
    int err = gpio_is_ready_dt(led)
                  ? gpio_pin_configure_dt(led, active ? GPIO_OUTPUT_ACTIVE : GPIO_OUTPUT_INACTIVE)
                  : -ENODEV;
    if (err) {
        LOG_WRN("TCA LED pin %u configure failed: %d", led->pin, err);
    } else {
        *output = active;
    }
    return err;
}

#if IS_ENABLED(CONFIG_LAB_TCA_LEDS_ACTIVITY)
static uint8_t profile_phases_left;
static int64_t next_profile_phase_at;

static bool set_activity_led(const struct gpio_dt_spec *led, int *output, int active) {
    if (*output < 0) {
        return false;
    }
    if (*output != active) {
        if (gpio_pin_set_dt(led, active) != 0) {
            return false;
        }
        *output = active;
    }
    return true;
}

static bool update_profile_feedback(int64_t now) {
    if (lab_mode_current() != LAB_MODE_BLE) {
        profile_phases_left = 0;
    }
    if (!profile_phases_left) {
        return false;
    }

    /* Start with a dark interval so the first flash is visible. */
    if (now >= next_profile_phase_at &&
        set_activity_led(&clear_led, &clear_output, profile_phases_left % 2 == 0)) {
        profile_phases_left--;
        next_profile_phase_at = now + LAB_BT_FEEDBACK_PHASE_MS;
    }
    return true;
}

static void update_activity_leds(int64_t now) {
    enum zmk_activity_state state = zmk_activity_get_state();
    bool active = state == ZMK_ACTIVITY_ACTIVE;
    const struct gpio_dt_spec *off_led = active ? &blue_led : &profile_led;
    int *off_output = active ? &blue_output : &profile_output;
    const struct gpio_dt_spec *on_led = active ? &profile_led : &blue_led;
    int *on_output = active ? &profile_output : &blue_output;

    /* Extinguish the previous color before lighting the next one. */
    if (set_activity_led(off_led, off_output, 0)) {
        set_activity_led(on_led, on_output, state != ZMK_ACTIVITY_SLEEP);
    }

    if (update_profile_feedback(now)) {
        return;
    }

    set_activity_led(&clear_led, &clear_output, 0);
}
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
static struct k_spinlock status_lock;
static struct zmk_split_bt_aux_status cached_status;
static int64_t status_at;
static bool status_valid;

static int64_t profile_since;
static int64_t clear_since = -1000;
static int last_profile = -1;
static bool was_clearing;
static uint8_t clear_sequence;

int zmk_split_bt_aux_status_get(struct zmk_split_bt_aux_status *status) {
    k_spinlock_key_t key = k_spin_lock(&status_lock);
    bool valid = status_valid;
    *status = cached_status;
    int64_t elapsed = k_uptime_get() - status_at;
    k_spin_unlock(&status_lock, key);
    if (!valid || elapsed < 0) {
        return -EAGAIN;
    }
    status->profile_phase_ms = (status->profile_phase_ms + elapsed) % 3000;
    if (status->clear_elapsed_ms != UINT16_MAX) {
        int64_t clear_age = status->clear_elapsed_ms + elapsed;
        status->clear_elapsed_ms = clear_age < 900 ? clear_age : UINT16_MAX;
    }
    return 0;
}

#endif

void lab_bt_indicators_update(int64_t now) {
    if ((profile_output < 0 || clear_output < 0 || blue_output < 0) && now >= retry_at) {
        lab_bt_indicators_init();
    }
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
    int profile = zmk_ble_active_profile_index();
    if (profile != last_profile) {
        last_profile = profile;
        profile_since = now;
    }
    bool clearing = now - clear_since < 900;
    if (was_clearing && !clearing) {
        profile_since = now;
    }
    was_clearing = clearing;
    int64_t phase = (now - profile_since) % 3000;
    int64_t clear_age = now - clear_since;
    k_spinlock_key_t key = k_spin_lock(&status_lock);
    cached_status = (struct zmk_split_bt_aux_status){
        .profile = profile,
        .profile_phase_ms = phase,
        .clear_elapsed_ms = clear_age >= 0 && clear_age < 900 ? clear_age : UINT16_MAX,
        .clear_sequence = clear_sequence,
    };
    status_at = now;
    status_valid = true;
    k_spin_unlock(&status_lock, key);
#endif

#if IS_ENABLED(CONFIG_LAB_TCA_LEDS_ACTIVITY)
    update_activity_leds(now);
#else
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
    int next_profile = !clearing && lab_bt_profile_led(profile, phase);
    int next_clear = lab_bt_clear_led(clear_age);
#else
    /* LED65 shows the usable right->left control connection in every mode.
     * Raw HCI connection success alone does not establish encryption/CCC. */
    int next_profile = zmk_split_bt_aux_is_connected();
    int next_clear = 0;
#endif
    if (profile_output >= 0 && next_profile != profile_output &&
        gpio_pin_set_dt(&profile_led, next_profile) == 0) {
        profile_output = next_profile;
    }
    if (clear_output >= 0 && next_clear != clear_output &&
        gpio_pin_set_dt(&clear_led, next_clear) == 0) {
        clear_output = next_clear;
    }
#endif
}

void lab_bt_indicators_show_feedback(enum lab_bt_feedback feedback, int64_t now) {
    bool cleared = feedback == LAB_BT_FEEDBACK_CLEAR;
#if IS_ENABLED(CONFIG_ZMK_TRIMODE_STANDALONE_HALF)
    if (cleared) {
        lab_mode_rgb_confirm_clear();
    }
#endif
#if IS_ENABLED(CONFIG_LAB_TCA_LEDS_ACTIVITY)
    profile_phases_left = cleared ? 0 : 2 * (feedback - LAB_BT_FEEDBACK_PROFILE_1 + 1) + 1;
    next_profile_phase_at = now;
#else
    ARG_UNUSED(cleared);
    ARG_UNUSED(now);
#endif
}

void lab_bt_indicators_command_completed(bool cleared, int64_t now) {
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
    if (cleared) {
        clear_since = now;
        clear_sequence++;
    }
    lab_bt_indicators_show_feedback(cleared ? LAB_BT_FEEDBACK_CLEAR
                                           : LAB_BT_FEEDBACK_PROFILE_1 + zmk_ble_active_profile_index(),
                                    now);
    profile_since = now;
#else
    ARG_UNUSED(cleared);
    ARG_UNUSED(now);
#endif
}

int lab_bt_indicators_init(void) {
    /* Try every LED even when one I2C operation fails. Retry only failed pins. */
    int blue_err = configure_led(&blue_led, &blue_output, 0);
    int profile_err = configure_led(&profile_led, &profile_output, 0);
    int clear_err = configure_led(&clear_led, &clear_output, 0);
#if IS_ENABLED(CONFIG_LAB_TCA_LEDS_ACTIVITY)
    update_activity_leds(k_uptime_get());
#endif
    retry_at = k_uptime_get() + 1000;
    return blue_err ? blue_err : profile_err ? profile_err : clear_err;
}
