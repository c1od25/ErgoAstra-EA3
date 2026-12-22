/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>

/* Only for an lab,shared-inputs GPIO controller. The regular GPIO read API
 * always samples hardware; slow controls may reuse a bounded-age snapshot. */
int lab_inputs_read_cached(const struct device *dev, gpio_port_value_t *value);

#ifdef CONFIG_LAB_INPUT_INTERRUPTS
/* Change observers are independent of the kscan's per-pin interrupt masks.
 * Callbacks run on the system workqueue and must defer sampling to their work. */
int lab_inputs_add_observer(const struct device *dev, struct gpio_callback *callback);
#endif

static inline int lab_inputs_pin_get_cached(const struct gpio_dt_spec *spec) {
    gpio_port_value_t value;
    int err = lab_inputs_read_cached(spec->port, &value);
    if (err) {
        return err;
    }
    bool active = (value & BIT(spec->pin)) != 0;
    return active ^ ((spec->dt_flags & GPIO_ACTIVE_LOW) != 0);
}
