/* SPDX-License-Identifier: Apache-2.0 */

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zmk/ble.h>

#include "../lab_bt_controls.h"
#include "../controls/lab_bt_internal.h"
#include "lab_shared_inputs.h"

LOG_MODULE_REGISTER(lab_bt_controls, CONFIG_LOG_DEFAULT_LEVEL);

#define CONTROL_NODE DT_NODELABEL(lab_bt_controls)

static struct k_work_delayable control_work;
static bool ready;

#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
static const struct gpio_dt_spec button_gpio = GPIO_DT_SPEC_GET(CONTROL_NODE, button_gpios);
static struct lab_bt_button button;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
static struct gpio_callback button_observer;
static atomic_t button_sampling = ATOMIC_INIT(1);
static bool button_started;

static void button_changed(const struct device *port, struct gpio_callback *callback,
                           gpio_port_pins_t pins) {
    ARG_UNUSED(port);
    ARG_UNUSED(callback);
    ARG_UNUSED(pins);
    if (!button_started) {
        return;
    }
    atomic_set(&button_sampling, 1);
    k_work_reschedule(&control_work, K_NO_WAIT);
}
#endif

#endif

static void control_tick(struct k_work *work) {
    ARG_UNUSED(work);
    int64_t now = k_uptime_get();
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    if (atomic_get(&button_sampling)) {
#endif
        int value = lab_inputs_pin_get_cached(&button_gpio);
        if (value < 0) {
            button = (struct lab_bt_button){.raw_since = now};
        } else {
            int command = lab_bt_button_update(&button, value > 0, now);
            if (command) {
                zsb_host_action(command == 2);
            }
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
            if (!value && button.armed && !button.pressed && now - button.raw_since >= 20) {
                atomic_clear(&button_sampling);
            }
#endif
        }
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    }
#endif
#endif
    lab_bt_indicators_update(now);
    k_work_reschedule(&control_work, K_MSEC(10));
}

static int controls_init(void) {
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
    if (!gpio_is_ready_dt(&button_gpio) || gpio_pin_configure_dt(&button_gpio, GPIO_INPUT) != 0) {
        return -ENODEV;
    }
#endif
    int err = lab_bt_indicators_init();
    if (err) {
        LOG_WRN("LED initialization incomplete: %d; retrying independently", err);
    }
    k_work_init_delayable(&control_work, control_tick);
#if IS_ENABLED(CONFIG_ZMK_BLE_HID) && defined(CONFIG_LAB_INPUT_INTERRUPTS)
    gpio_init_callback(&button_observer, button_changed, BIT(button_gpio.pin));
    err = lab_inputs_add_observer(button_gpio.port, &button_observer);
    if (err) {
        return err;
    }
#endif
    ready = true;
    lab_bt_controls_ready();
    return 0;
}

SYS_INIT(controls_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int controls_start(void) {
    if (!ready) {
        return -ENODEV;
    }
#if IS_ENABLED(CONFIG_ZMK_BLE_HID) && defined(CONFIG_LAB_INPUT_INTERRUPTS)
    /* Ignore boot edges until settings/profile initialization has committed. */
    button_started = true;
#endif
    return k_work_reschedule(&control_work, K_NO_WAIT) < 0 ? -EIO : 0;
}

SETTINGS_STATIC_HANDLER_DEFINE_WITH_CPRIO(lab_bt_controls, "lab_bt_controls", NULL, NULL,
                                          controls_start, NULL, 100);
