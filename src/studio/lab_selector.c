/*
 * Copyright (c) 2026 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * EA3 product-owned Studio selector policy.
 *
 * Upstream selects the Studio transport by following
 * `zmk_endpoint_get_selected().transport`, which cannot express "this image
 * deliberately has no Studio path". On EA3 that matters in three cases:
 *
 *   - a BLE-mode host connection must report UNAVAILABLE, not a dead session;
 *   - a build without a persistent settings backend must not pretend to save;
 *   - a build with no CDC function must not claim USB availability.
 *
 * The policy is a pure function of (endpoint transport, capability mask) so it
 * can be unit-tested on the host without an event system.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk_studio, CONFIG_ZMK_STUDIO_LOG_LEVEL);

#include <zmk/endpoints.h>
#include <zmk/studio/core.h>
#include <zmk/studio/rpc.h>
#include <zmk/studio/lab_selector.h>

#if IS_ENABLED(CONFIG_LAB_STUDIO)

ZMK_EVENT_IMPL(zmk_studio_lab_availability_changed);

enum zmk_studio_lab_cap {
    /* This image links a Studio transport that reaches a PC over USB. */
    LAB_STUDIO_CAP_TRANSPORT = BIT(0),
    /* This image has a persistent settings backend, so edits survive a reset. */
    LAB_STUDIO_CAP_SETTINGS = BIT(1),
};

static const uint32_t lab_studio_caps =
    (IS_ENABLED(CONFIG_ZMK_STUDIO_TRANSPORT_CDC) || IS_ENABLED(CONFIG_ZMK_STUDIO_TRANSPORT_UART)
         ? LAB_STUDIO_CAP_TRANSPORT
         : 0) |
    (IS_ENABLED(CONFIG_SETTINGS_FCB) || IS_ENABLED(CONFIG_SETTINGS_NVS) ? LAB_STUDIO_CAP_SETTINGS
                                                                        : 0);

/**
 * @brief Decide Studio availability for one (endpoint transport, capability) pair.
 *
 * Kept free of side effects so the host test can walk the whole table.
 */
enum zmk_studio_lab_state zmk_studio_lab_evaluate(enum zmk_transport transport, uint32_t caps) {
    if (!(caps & LAB_STUDIO_CAP_TRANSPORT)) {
        /* Nothing a host could ever talk to, whatever the endpoint says. */
        return ZMK_STUDIO_LAB_UNAVAILABLE_NO_TRANSPORT;
    }

    if (!(caps & LAB_STUDIO_CAP_SETTINGS)) {
        /* A session that cannot save is worse than no session: it invites the
         * user to spend an hour remapping and lose it on the next power cycle.
         */
        return ZMK_STUDIO_LAB_UNAVAILABLE_NO_SETTINGS_BACKEND;
    }

    switch (transport) {
    case ZMK_TRANSPORT_USB:
        return ZMK_STUDIO_LAB_AVAILABLE;
    case ZMK_TRANSPORT_BLE:
        /* Studio-over-BLE is intentionally not built on EA3: BT_MAX_CONN is
         * fully used by three hosts plus the split link.
         */
        return ZMK_STUDIO_LAB_UNAVAILABLE_MODE_BLE;
    case ZMK_TRANSPORT_NONE:
    default:
        return ZMK_STUDIO_LAB_UNAVAILABLE_ENDPOINT_DOWN;
    }
}

static enum zmk_studio_lab_state current_state = ZMK_STUDIO_LAB_UNAVAILABLE_ENDPOINT_DOWN;

enum zmk_studio_lab_state zmk_studio_lab_state_get(void) { return current_state; }

bool zmk_studio_lab_transport_allowed(enum zmk_transport transport) {
    enum zmk_studio_lab_state next = zmk_studio_lab_evaluate(transport, lab_studio_caps);

    if (next != current_state) {
        current_state = next;
        LOG_DBG("Studio availability %d (transport %d)", next, transport);
        raise_zmk_studio_lab_availability_changed(
            (struct zmk_studio_lab_availability_changed){.state = next});
    }

    return next == ZMK_STUDIO_LAB_AVAILABLE;
}

/* Override the RPC core's weak hook only in EA3 Studio builds. */
bool zmk_studio_transport_allowed(enum zmk_transport transport) {
    return zmk_studio_lab_transport_allowed(transport);
}

#endif // IS_ENABLED(CONFIG_LAB_STUDIO)
