/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdint.h>

/* Called from the system workqueue when the physical selector is stable. */
void lab_mode_rgb_set_detent(uint8_t mode);
void lab_mode_rgb_confirm_clear(void);
