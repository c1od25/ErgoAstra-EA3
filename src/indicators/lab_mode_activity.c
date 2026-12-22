/* SPDX-License-Identifier: MIT */
#include <zmk/activity.h>
#include <zmk_feature_trimode/mode.h>

bool zmk_activity_should_stay_active(void) { return lab_mode_current() == LAB_MODE_WIRED; }
