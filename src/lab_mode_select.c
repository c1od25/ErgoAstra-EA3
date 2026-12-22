/* SPDX-License-Identifier: Apache-2.0 */

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>

#include <zmk_feature_trimode/mode.h>
#include "indicators/lab_mode_rgb.h"
#include "inputs/lab_shared_inputs.h"

/* P04/P03/P02 are the physical WIRED/RF24/BLE positions. The selector is
 * sampled only after settings have committed so boot mode and BLE profiles
 * are initialized before the hardware position is applied. */
static const struct gpio_dt_spec mode_gpios[] = {
    GPIO_DT_SPEC_GET_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 0),
    GPIO_DT_SPEC_GET_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 1),
    GPIO_DT_SPEC_GET_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 2),
};

BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 0),
                          DT_GPIO_CTLR_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 1)) &&
                 DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 0),
                              DT_GPIO_CTLR_BY_IDX(DT_NODELABEL(lab_mode_select), mode_gpios, 2)),
             "The mode selector must share one input port");

static struct k_work_delayable mode_work;
static bool mode_ready;
static uint8_t stable_mode;
static uint8_t stable_count;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
static struct gpio_callback mode_observer;
static bool mode_started;

static void mode_inputs_changed(const struct device *port, struct gpio_callback *callback,
                                gpio_port_pins_t pins) {
    ARG_UNUSED(port);
    ARG_UNUSED(callback);
    ARG_UNUSED(pins);
    if (!mode_started) {
        return;
    }
    stable_count = 0;
    k_work_reschedule(&mode_work, K_NO_WAIT);
}
#endif

static const uint8_t mode_map[] = {
    LAB_MODE_WIRED,
    LAB_MODE_DONGLE,
    LAB_MODE_BLE,
};

static int read_selected_mode(void) {
    int selected = -1;
    gpio_port_value_t inputs;
    int err = lab_inputs_read_cached(mode_gpios[0].port, &inputs);
    if (err) {
        return err;
    }

    for (size_t i = 0; i < ARRAY_SIZE(mode_gpios); i++) {
        bool active = ((inputs & BIT(mode_gpios[i].pin)) != 0) ^
                      ((mode_gpios[i].dt_flags & GPIO_ACTIVE_LOW) != 0);
        if (active) {
            if (selected >= 0) {
                return -EINVAL;
            }
            selected = (int)i;
        }
    }

    return selected >= 0 ? selected : -EINVAL;
}

static bool detent_still_selected(uint8_t mode) {
    int selected = read_selected_mode();
    return selected >= 0 && mode_map[selected] == mode;
}

static void mode_select_update(struct k_work *work) {
    ARG_UNUSED(work);
    static int applied_detent = -1;

    int selected = read_selected_mode();
    int delay_ms = DT_PROP(DT_NODELABEL(lab_mode_select), poll_period_ms);
    if (selected >= 0) {
        if (stable_mode == selected) {
            if (stable_count < 3) {
                stable_count++;
            }
        } else {
            stable_mode = (uint8_t)selected;
            stable_count = 1;
        }

        uint8_t target = mode_map[selected];
        if (stable_count >= 3) {
            uint8_t actual = lab_mode_current();
            lab_mode_rgb_set_detent(actual);
            /* Retry a new detent until applied, then allow a key override. */
            if (applied_detent != selected) {
                if (actual == target) {
                    applied_detent = selected;
                } else {
                    applied_detent = -1;
                    lab_mode_set_checked(target, detent_still_selected);
                }
            }
            delay_ms = applied_detent == selected ? 100 : 20;
        }
    } else {
        stable_count = 0;
    }

    /* Keep sampling for missed edges and mode changes made by bindings. */
    k_work_reschedule(&mode_work, K_MSEC(delay_ms));
}

static int mode_select_init(void) {
    for (size_t i = 0; i < ARRAY_SIZE(mode_gpios); i++) {
        if (!gpio_is_ready_dt(&mode_gpios[i]) ||
            gpio_pin_configure_dt(&mode_gpios[i], GPIO_INPUT) != 0) {
            return -ENODEV;
        }
    }

    k_work_init_delayable(&mode_work, mode_select_update);
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    gpio_port_pins_t mask = 0;
    for (size_t i = 0; i < ARRAY_SIZE(mode_gpios); i++) {
        mask |= BIT(mode_gpios[i].pin);
    }
    gpio_init_callback(&mode_observer, mode_inputs_changed, mask);
    int err = lab_inputs_add_observer(mode_gpios[0].port, &mode_observer);
    if (err) {
        return err;
    }
#endif
    mode_ready = true;
    return 0;
}

SYS_INIT(mode_select_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int mode_select_start(void) {
    if (!mode_ready) {
        return -ENODEV;
    }
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    /* The first scheduled sample covers any edges ignored before settings. */
    mode_started = true;
#endif
    return k_work_reschedule(&mode_work, K_NO_WAIT) < 0 ? -EIO : 0;
}

SETTINGS_STATIC_HANDLER_DEFINE_WITH_CPRIO(lab_mode_select, "lab_mode_select", NULL, NULL,
                                          mode_select_start, NULL, 100);
