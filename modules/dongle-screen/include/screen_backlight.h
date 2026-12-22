/* SPDX-License-Identifier: MIT */
#pragma once

#include <zephyr/drivers/pwm.h>

/* Called only by the owning display queue; the backend supplies its PWM device. */
int screen_backlight_init(const struct pwm_dt_spec *pwm);
void screen_backlight_start(void);
void screen_backlight_tick(void);
int screen_backlight_test(void);
