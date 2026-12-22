/* SPDX-License-Identifier: Apache-2.0 */
#define DT_DRV_COMPAT lab_shared_inputs

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_utils.h>
#include <zephyr/kernel.h>

#include "lab_shared_inputs.h"


struct lab_inputs_config {
    struct gpio_driver_config common;
    const struct device *input_port;
    uint32_t cache_max_age_us;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    struct gpio_dt_spec irq;
#endif
};

struct lab_inputs_data {
    struct gpio_driver_data common;
    struct k_mutex lock;
    gpio_port_value_t sample;
    int64_t sampled_at_us;
    bool valid;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    const struct device *dev;
    bool observed;
    gpio_port_pins_t changed;
    gpio_port_pins_t rising;
    gpio_port_pins_t falling;
    gpio_port_pins_t level_high;
    gpio_port_pins_t level_low;
    sys_slist_t callbacks;
    sys_slist_t observers;
    struct gpio_callback irq_callback;
    struct k_work_delayable irq_work;
    struct k_work notify_work;
    uint8_t low_retries;
#endif
};

static int64_t inputs_now_us(void) { return k_ticks_to_us_floor64(k_uptime_ticks()); }

static int inputs_read(const struct device *dev, gpio_port_value_t *value, bool fresh) {
    const struct lab_inputs_config *config = dev->config;
    struct lab_inputs_data *data = dev->data;
    if (k_is_in_isr()) {
        return -EWOULDBLOCK;
    }

    k_mutex_lock(&data->lock, K_FOREVER);
    int64_t now_us = inputs_now_us();
    int64_t age_us = now_us - data->sampled_at_us;
    int err = 0;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    bool notify = false;
#endif
    if (fresh || !data->valid || age_us < 0 || age_us >= config->cache_max_age_us) {
        gpio_port_value_t sample;
        err = gpio_port_get_raw(config->input_port, &sample);
        /* A failed refresh must never make the old sample look current. */
        data->valid = err == 0;
        if (!err) {
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
            if (data->observed) {
                data->changed |= data->sample ^ sample;
            }
            data->observed = true;
            notify = true;
#endif
            data->sample = sample;
            /* Count transfer time in the age bound, rather than pretending
             * that a sample was acquired after the entire I2C read. */
            data->sampled_at_us = now_us;
        }
    }
    if (!err) {
        *value = data->sample;
    }
    k_mutex_unlock(&data->lock);
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    if (notify) {
        /* Serialize delivery with kscan/controls. No callbacks under the lock. */
        k_work_submit(&data->notify_work);
    } else if (err) {
        k_work_schedule(&data->irq_work, K_MSEC(20));
    }
#endif
    return err;
}

int lab_inputs_read_cached(const struct device *dev, gpio_port_value_t *value) {
    return inputs_read(dev, value, false);
}

static int inputs_port_get_raw(const struct device *dev, gpio_port_value_t *value) {
    /* The auxiliary kscan owns fresh sampling. Never add a cache delay to
     * BSW1 or the ordinary BSW2 key position event. */
    return inputs_read(dev, value, true);
}

static int inputs_pin_configure(const struct device *dev, gpio_pin_t pin, gpio_flags_t flags) {
    const struct lab_inputs_config *config = dev->config;
    struct lab_inputs_data *data = dev->data;
    if (k_is_in_isr()) {
        return -EWOULDBLOCK;
    }
    if (!(flags & GPIO_INPUT) || (flags & GPIO_OUTPUT)) {
        return -ENOTSUP;
    }
    k_mutex_lock(&data->lock, K_FOREVER);
    /* Logical polarity belongs to this controller, not the raw input port. */
    int err = gpio_pin_configure(config->input_port, pin, flags & ~GPIO_ACTIVE_LOW);
    data->valid = false;
    k_mutex_unlock(&data->lock);
    return err;
}

static int inputs_pin_interrupt_configure(const struct device *dev, gpio_pin_t pin,
                                          enum gpio_int_mode mode, enum gpio_int_trig trig) {
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    struct lab_inputs_data *data = dev->data;
    if (k_is_in_isr()) {
        return -EWOULDBLOCK;
    }
    if ((mode != GPIO_INT_MODE_DISABLED && mode != GPIO_INT_MODE_EDGE &&
         mode != GPIO_INT_MODE_LEVEL) ||
        (mode == GPIO_INT_MODE_LEVEL && trig == GPIO_INT_TRIG_BOTH)) {
        return -ENOTSUP;
    }
    gpio_port_pins_t bit = BIT(pin);
    k_mutex_lock(&data->lock, K_FOREVER);
    data->rising &= ~bit;
    data->falling &= ~bit;
    data->level_high &= ~bit;
    data->level_low &= ~bit;
    if (mode == GPIO_INT_MODE_EDGE) {
        if (trig & GPIO_INT_TRIG_HIGH) {
            data->rising |= bit;
        }
        if (trig & GPIO_INT_TRIG_LOW) {
            data->falling |= bit;
        }
    } else if (mode == GPIO_INT_MODE_LEVEL) {
        if (trig == GPIO_INT_TRIG_HIGH) {
            data->level_high |= bit;
        }
        if (trig == GPIO_INT_TRIG_LOW) {
            data->level_low |= bit;
        }
    }
    k_mutex_unlock(&data->lock);
    if (mode != GPIO_INT_MODE_DISABLED) {
        /* Recheck the latest sample after arming, including already-held keys. */
        k_work_submit(&data->notify_work);
    }
    return 0;
#else
    ARG_UNUSED(dev);
    ARG_UNUSED(pin);
    ARG_UNUSED(trig);
    return mode == GPIO_INT_MODE_DISABLED ? 0 : -ENOTSUP;
#endif
}

#ifdef CONFIG_LAB_INPUT_INTERRUPTS
static int inputs_manage_callback(const struct device *dev, struct gpio_callback *callback,
                                  bool set) {
    struct lab_inputs_data *data = dev->data;
    return gpio_manage_callback(&data->callbacks, callback, set);
}

int lab_inputs_add_observer(const struct device *dev, struct gpio_callback *callback) {
    struct lab_inputs_data *data = dev->data;
    return gpio_manage_callback(&data->observers, callback, true);
}

static void inputs_notify_work(struct k_work *work) {
    struct lab_inputs_data *data = CONTAINER_OF(work, struct lab_inputs_data, notify_work);
    k_mutex_lock(&data->lock, K_FOREVER);
    gpio_port_pins_t changed = data->valid ? data->changed : 0;
    gpio_port_value_t sample = data->sample;
    gpio_port_pins_t pins =
        data->valid ? (changed & sample & data->rising) | (changed & ~sample & data->falling) |
                          (sample & data->level_high) | (~sample & data->level_low)
                    : 0;
    if (data->valid) {
        data->changed = 0;
    }
    k_mutex_unlock(&data->lock);
    /* Observers keep receiving edges while kscan masks its level interrupts. */
    gpio_fire_callbacks(&data->observers, data->dev, changed);
    gpio_fire_callbacks(&data->callbacks, data->dev, pins);
}

static void inputs_irq_work(struct k_work *work) {
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct lab_inputs_data *data = CONTAINER_OF(dwork, struct lab_inputs_data, irq_work);
    const struct lab_inputs_config *config = data->dev->config;
    gpio_port_value_t sample;
    int err = inputs_read(data->dev, &sample, true);
    if (err) {
        k_work_schedule(&data->irq_work, K_MSEC(20));
        return;
    }
    err = gpio_pin_interrupt_configure_dt(&config->irq, GPIO_INT_EDGE_TO_ACTIVE);
    int active = err ? err : gpio_pin_get_dt(&config->irq);
    /* A change during the read/arm window can leave INT low with no new edge.
     * Check the level after arming. Bound stuck-low recovery to avoid a storm. */
    if (active > 0) {
        if (data->low_retries < 4) {
            data->low_retries++;
        }
        k_work_schedule(&data->irq_work, K_MSEC(data->low_retries < 4 ? 1 : 20));
    } else if (active < 0) {
        k_work_schedule(&data->irq_work, K_MSEC(20));
    } else {
        data->low_retries = 0;
        /* schedule(), rather than reschedule(), cannot postpone a queued IRQ. */
        k_work_schedule(&data->irq_work, K_MSEC(CONFIG_LAB_INPUT_WATCHDOG_MS));
    }
}

static void inputs_irq_callback(const struct device *port, struct gpio_callback *callback,
                                gpio_port_pins_t pins) {
    ARG_UNUSED(port);
    ARG_UNUSED(pins);
    struct lab_inputs_data *data = CONTAINER_OF(callback, struct lab_inputs_data, irq_callback);
    const struct lab_inputs_config *config = data->dev->config;
    /* Only native GPIO masking and work submission are allowed in this ISR. */
    gpio_pin_interrupt_configure_dt(&config->irq, GPIO_INT_DISABLE);
    k_work_reschedule(&data->irq_work, K_NO_WAIT);
}
#endif

static int inputs_port_set_masked_raw(const struct device *dev, gpio_port_pins_t mask,
                                      gpio_port_value_t value) {
    ARG_UNUSED(dev);
    ARG_UNUSED(mask);
    ARG_UNUSED(value);
    return -ENOTSUP;
}

static int inputs_port_set_bits_raw(const struct device *dev, gpio_port_pins_t pins) {
    ARG_UNUSED(dev);
    ARG_UNUSED(pins);
    return -ENOTSUP;
}

static const struct gpio_driver_api inputs_api = {
    .pin_configure = inputs_pin_configure,
    .port_get_raw = inputs_port_get_raw,
    .port_set_masked_raw = inputs_port_set_masked_raw,
    .port_set_bits_raw = inputs_port_set_bits_raw,
    .port_clear_bits_raw = inputs_port_set_bits_raw,
    .port_toggle_bits = inputs_port_set_bits_raw,
    .pin_interrupt_configure = inputs_pin_interrupt_configure,
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    .manage_callback = inputs_manage_callback,
#endif
};

static int inputs_init(const struct device *dev) {
    const struct lab_inputs_config *config = dev->config;
    struct lab_inputs_data *data = dev->data;
    if (!device_is_ready(config->input_port)) {
        return -ENODEV;
    }
    k_mutex_init(&data->lock);
    data->valid = false;
#ifdef CONFIG_LAB_INPUT_INTERRUPTS
    data->dev = dev;
    sys_slist_init(&data->callbacks);
    sys_slist_init(&data->observers);
    k_work_init_delayable(&data->irq_work, inputs_irq_work);
    k_work_init(&data->notify_work, inputs_notify_work);
    if (!gpio_is_ready_dt(&config->irq)) {
        return -ENODEV;
    }
    int err = gpio_pin_configure_dt(&config->irq, GPIO_INPUT);
    if (err) {
        return err;
    }
    gpio_init_callback(&data->irq_callback, inputs_irq_callback, BIT(config->irq.pin));
    err = gpio_add_callback(config->irq.port, &data->irq_callback);
    if (err) {
        return err;
    }
    /* Start with a port sample to cover a low INT or held inputs at boot. */
    k_work_reschedule(&data->irq_work, K_NO_WAIT);
#endif
    return 0;
}

/* PCA9555 initializes at 70; the kscan and EA3 controls initialize at 90. */
BUILD_ASSERT(CONFIG_GPIO_PCA_SERIES_INIT_PRIORITY < 80);
BUILD_ASSERT(CONFIG_KSCAN_INIT_PRIORITY > 80);

#ifdef CONFIG_LAB_INPUT_INTERRUPTS
#define LAB_INPUTS_IRQ_CONFIG(n) .irq = GPIO_DT_SPEC_INST_GET(n, irq_gpios),
#else
#define LAB_INPUTS_IRQ_CONFIG(n)
#endif

#define LAB_INPUTS_DEFINE(n)                                                                       \
    BUILD_ASSERT(DT_INST_PROP(n, cache_max_age_us) > 0 &&                                          \
                 DT_INST_PROP(n, cache_max_age_us) <= 2000);                                       \
    static const struct lab_inputs_config inputs_config_##n = {                                    \
        .common = {.port_pin_mask =                                                                \
                       GPIO_DT_INST_PORT_PIN_MASK_NGPIOS_EXC(n, DT_INST_PROP(n, ngpios))},         \
        .input_port = DEVICE_DT_GET(DT_INST_PHANDLE(n, input_port)),                               \
        .cache_max_age_us = DT_INST_PROP(n, cache_max_age_us),                                     \
        LAB_INPUTS_IRQ_CONFIG(n)};                                                                 \
    static struct lab_inputs_data inputs_data_##n;                                                 \
    DEVICE_DT_INST_DEFINE(n, inputs_init, NULL, &inputs_data_##n, &inputs_config_##n, POST_KERNEL, \
                          80, &inputs_api);

DT_INST_FOREACH_STATUS_OKAY(LAB_INPUTS_DEFINE)
