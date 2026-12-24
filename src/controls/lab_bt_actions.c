/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zmk/ble.h>
#include <zmk_feature_trimode/mode.h>
#include "lab_bt_internal.h"

static bool ready;
void lab_bt_controls_ready(void) { ready = true; }

#if IS_ENABLED(CONFIG_ZMK_BLE_HID)
/* Left BSW2 and Studio bindings from either half share the host action. */
void zsb_host_action(bool clear) {
    if (!ready || lab_mode_current() != LAB_MODE_BLE) {
        return;
    }
    if (clear) {
        zmk_ble_clear_all_bonds();
    } else if (zmk_ble_prof_next() != 0) {
        return;
    }
    lab_bt_indicators_command_completed(clear, k_uptime_get());
}
#endif
