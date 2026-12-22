/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zmk/behavior.h>
#include <zmk/ble.h>
#include <zmk/split/central.h>
#include <zmk/split/bluetooth/service.h>
#include <zmk_feature_trimode/mode.h>
#include "lab_bt_internal.h"
LOG_MODULE_REGISTER(lab_bt_actions, CONFIG_LOG_DEFAULT_LEVEL);
static bool ready;
void lab_bt_controls_ready(void) { ready = true; }
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
void zsb_host_action(bool clear) {
    lab_bt_control_dispatch(clear ? ZMK_SPLIT_BT_AUX_CLEAR_PROFILES : ZMK_SPLIT_BT_AUX_NEXT_PROFILE);
}
#else
void zsb_host_feedback(uint8_t feedback, int64_t now) {
    lab_bt_indicators_show_feedback(feedback, now);
}
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
static void send_feedback_to_right(enum lab_bt_feedback feedback) {
    BUILD_ASSERT(sizeof(DEVICE_DT_NAME(DT_NODELABEL(lab_bt))) <= ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN);
    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(lab_bt)),
        .param1 = feedback,
    };
    int err = zmk_split_central_invoke_behavior(0, &binding,
                                               (struct zmk_behavior_binding_event){0}, true);
    if (err && err != -ENOTCONN && err != -ENODEV) {
        LOG_WRN("BSW2 feedback not sent (%d)", err);
    }
}

void lab_bt_execute_command(enum zmk_split_bt_aux_command command) {
    if (!ready || lab_mode_current() != LAB_MODE_BLE) {
        return;
    }
    if (command == ZMK_SPLIT_BT_AUX_NEXT_PROFILE) {
        if (zmk_ble_prof_next() != 0) {
            return;
        }
    } else if (command == ZMK_SPLIT_BT_AUX_CLEAR_PROFILES) {
        zmk_ble_clear_all_bonds();
    } else {
        return;
    }
    bool cleared = command == ZMK_SPLIT_BT_AUX_CLEAR_PROFILES;
    lab_bt_indicators_command_completed(cleared, k_uptime_get());
    send_feedback_to_right(cleared ? LAB_BT_FEEDBACK_CLEAR
                                  : LAB_BT_FEEDBACK_PROFILE_1 + zmk_ble_active_profile_index());
}

void zmk_split_bt_aux_received(enum zmk_split_bt_aux_command command) {
    /* The split receiver calls this on the system workqueue after checking
     * the encrypted connection, slot identity and connection generation. */
    lab_bt_execute_command(command);
}
#endif

void lab_bt_control_dispatch(enum zmk_split_bt_aux_command command) {
#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
    lab_bt_execute_command(command);
#else
    if (lab_mode_current() != LAB_MODE_BLE) {
        return;
    }
    int err = zmk_split_bt_aux_send(command);
    if (err) {
        LOG_WRN("BSW2 command not sent (%d)", err);
    }
#endif
}
