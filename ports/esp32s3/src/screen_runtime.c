/* SPDX-License-Identifier: MIT
 * Delayed single-queue lifecycle derived from EA3-SCREEN/runtime/display.c.
 * Keep the ESP32-S3 SPI/MIPI/LEDC drivers and existing panel tuning.
 */
#include <errno.h>
#include <lvgl.h>
#include <lvgl_zephyr.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <screen_backlight.h>

LOG_MODULE_REGISTER(lab_s3_screen, LOG_LEVEL_INF);

#define PANEL DT_CHOSEN(zephyr_display)
#define DBI DT_PARENT(PANEL)
static const struct device *panel = DEVICE_DT_GET(PANEL);
static const struct pwm_dt_spec backlight = PWM_DT_SPEC_GET(DT_NODELABEL(disp_bl));
static struct k_work_q queue;
K_THREAD_STACK_DEFINE(queue_stack, CONFIG_ZMK_DISPLAY_DEDICATED_THREAD_STACK_SIZE);
static atomic_t started, initialized;
static int flush_error;

struct k_work_q *zmk_display_work_q(void) { return &queue; }
bool zmk_display_is_initialized(void) { return atomic_get(&initialized) != 0; }

/* Pinned LVGL has already swapped RGB565 bytes before calling flush. Always
 * complete it, including failures, so LVGL never waits on an abandoned buffer.
 * Synchronous MIPI writes keep the single VDB alive until the transfer ends.
 */
static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *pixels) {
    uint16_t width = lv_area_get_width(area), height = lv_area_get_height(area);
    const struct display_buffer_descriptor desc = {
        .width = width,
        .height = height,
        .pitch = width,
        .buf_size = (size_t)width * height * 2,
        .frame_incomplete = !lv_display_flush_is_last(disp),
    };
    if (!flush_error) {
        flush_error = display_write(panel, area->x1, area->y1, &desc, pixels);
    }
    lv_display_flush_ready(disp);
}

static void tick(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(tick_work, tick);
static void tick(struct k_work *work) {
    ARG_UNUSED(work);
    if (!zmk_display_is_initialized()) {
        return;
    }
    uint32_t next = lv_timer_handler();
    screen_backlight_tick();
    if (flush_error) {
        atomic_clear(&initialized);
        LOG_ERR("display_write rc=%d; display stopped, USB/RF continue", flush_error);
        return;
    }
    /* Handler returns the remaining time after rendering. Yield for USB/RF,
     * and service backlight at least every 20ms without an extra fixed wait.
     */
    k_work_schedule_for_queue(&queue, &tick_work, K_MSEC(CLAMP(next, 1U, 20U)));
}

static int ensure_ready(const struct device *dev) {
    return device_is_ready(dev) ? 0 : device_init(dev);
}

static enum display_orientation orientation(void) {
#if CONFIG_DONGLE_SCREEN_HORIZONTAL
    return IS_ENABLED(CONFIG_DONGLE_SCREEN_FLIPPED) ? DISPLAY_ORIENTATION_ROTATED_270
                                                    : DISPLAY_ORIENTATION_ROTATED_90;
#else
    return IS_ENABLED(CONFIG_DONGLE_SCREEN_FLIPPED) ? DISPLAY_ORIENTATION_ROTATED_180
                                                    : DISPLAY_ORIENTATION_NORMAL;
#endif
}

static void initialize(struct k_work *work) {
    ARG_UNUSED(work);
    LOG_INF("init backlight");
    int rc = screen_backlight_init(&backlight);
    if (rc) {
        goto fail;
    }
    LOG_INF("init SPI");
    rc = ensure_ready(DEVICE_DT_GET(DT_PHANDLE(DBI, spi_dev)));
    if (rc) {
        goto fail;
    }
    LOG_INF("init MIPI DBI");
    rc = ensure_ready(DEVICE_DT_GET(DBI));
    if (rc) {
        goto fail;
    }
    LOG_INF("init ST7789");
    rc = ensure_ready(panel);
    if (rc) {
        goto fail;
    }
    rc = display_set_orientation(panel, orientation());
    if (rc) {
        goto fail;
    }
    LOG_INF("init LVGL");
    rc = lvgl_init();
    if (rc) {
        goto fail;
    }
    lv_display_t *disp = lv_display_get_default();
    if (!disp) {
        rc = -ENOMEM;
        goto fail;
    }
    lv_display_set_flush_cb(disp, flush);
    LOG_INF("init UI");
    lv_obj_t *screen = zmk_display_status_screen();
    if (!screen) {
        rc = -ENOMEM;
        goto fail;
    }
    lv_screen_load(screen);
    LOG_INF("render first frame");
    lv_refr_now(disp);
    rc = flush_error;
    if (rc) {
        goto fail;
    }
    rc = display_blanking_off(panel);
    if (rc) {
        goto fail;
    }
    /* Event callbacks can now hand work to the fully constructed UI. */
    atomic_set(&initialized, 1);
    LOG_INF("display ready");
    screen_backlight_start();
    k_work_schedule_for_queue(&queue, &tick_work, K_MSEC(20));
    return;
fail:
    LOG_ERR("display initialization rc=%d; USB/RF continue", rc);
}
K_WORK_DELAYABLE_DEFINE(init_work, initialize);

int zmk_display_init(void) {
    if (!atomic_cas(&started, 0, 1)) {
        return 0;
    }
    const struct k_work_queue_config config = {.name = "ESP display"};
    k_work_queue_start(&queue, queue_stack, K_THREAD_STACK_SIZEOF(queue_stack), 8, &config);
    return k_work_schedule_for_queue(&queue, &init_work, K_MSEC(1500)) < 0 ? -EIO : 0;
}
