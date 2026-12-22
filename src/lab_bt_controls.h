/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LAB_BT_CLEAR_HOLD_MS 2000

/* Pure timing logic shared by firmware and host tests. */
struct lab_bt_button {
    bool raw;
    bool pressed;
    bool armed;
    bool fired;
    int64_t raw_since;
    int64_t pressed_since;
};

static inline int lab_bt_button_update(struct lab_bt_button *button, bool raw, int64_t now) {
    if (raw != button->raw) {
        button->raw = raw;
        button->raw_since = now;
    }
    if (now - button->raw_since < 20) {
        return 0;
    }
    if (!button->armed) {
        /* A held key at boot or after a read error cannot clear pairings. */
        if (!raw) {
            button->armed = true;
        }
        return 0;
    }
    if (raw != button->pressed) {
        button->pressed = raw;
        if (raw) {
            button->pressed_since = now;
            button->fired = false;
        } else if (!button->fired) {
            button->fired = true;
            return now - button->pressed_since >= LAB_BT_CLEAR_HOLD_MS ? 2 : 1;
        }
    }
    if (button->pressed && !button->fired &&
        now - button->pressed_since >= LAB_BT_CLEAR_HOLD_MS) {
        button->fired = true;
        return 2;
    }
    return 0;
}

static inline bool lab_bt_profile_led(unsigned int profile, int64_t elapsed) {
    if (profile >= 3 || elapsed < 0) {
        return false;
    }
    unsigned int phase = elapsed % 3000;
    return phase < (profile + 1) * 300 && phase % 300 < 120;
}

static inline bool lab_bt_clear_led(int64_t elapsed) {
    return elapsed >= 0 && elapsed < 900 && elapsed % 300 < 150;
}
