/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define LAB_BT_FEEDBACK_PHASE_MS 250

#include <studio_behaviors/host_controls.h>
/* Called only on the system queue after GPIO and indicator startup. */
void lab_bt_controls_ready(void);
int lab_bt_indicators_init(void);
void lab_bt_indicators_update(int64_t now);
void lab_bt_indicators_command_completed(bool cleared, int64_t now);
