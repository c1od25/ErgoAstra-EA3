/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <zmk_feature_split_aux/aux_control.h>
#define LAB_BT_FEEDBACK_PHASE_MS 250

#include <studio_behaviors/host_controls.h>
/* Called only on the system queue after GPIO and indicator startup. */
void lab_bt_controls_ready(void);
void lab_bt_control_dispatch(enum zmk_split_bt_aux_command command);
void lab_bt_indicators_show_feedback(enum lab_bt_feedback feedback, int64_t now);
void lab_bt_execute_command(enum zmk_split_bt_aux_command command);
int lab_bt_indicators_init(void);
void lab_bt_indicators_update(int64_t now);
void lab_bt_indicators_command_completed(bool cleared, int64_t now);
