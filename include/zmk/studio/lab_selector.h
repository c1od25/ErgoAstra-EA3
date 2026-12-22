/*
 * Copyright (c) 2026 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <zmk/endpoints_types.h>
#include <zmk/event_manager.h>

/**
 * Product-owned reasons why Studio is unavailable, or AVAILABLE when it is.
 *
 * The dongle images do not compile `zmk-feature-trimode`, so a runtime query
 * of the mode machine is not possible there. The decision is therefore made
 * from a compile-time capability mask plus the endpoint transport, which is
 * the same information the upstream selector already has.
 */
enum zmk_studio_lab_state {
    ZMK_STUDIO_LAB_AVAILABLE = 0,
    ZMK_STUDIO_LAB_UNAVAILABLE_MODE_BLE,
    ZMK_STUDIO_LAB_UNAVAILABLE_NO_SETTINGS_BACKEND,
    ZMK_STUDIO_LAB_UNAVAILABLE_NO_TRANSPORT,
    ZMK_STUDIO_LAB_UNAVAILABLE_ENDPOINT_DOWN,
};

/**
 * @brief True when this image may select @p transport for Studio.
 *
 * Called through `zmk_studio_transport_allowed()` by the RPC selector before
 * any transport is committed.
 * A rejected transport leaves the device with no Studio session rather than a
 * silently dead one.
 */
bool zmk_studio_lab_transport_allowed(enum zmk_transport transport);

/**
 * @brief Current availability, for the dongle UI status chip.
 */
enum zmk_studio_lab_state zmk_studio_lab_state_get(void);

/**
 * @brief Pure policy: availability for one endpoint transport and capability mask.
 *
 * Exposed so the host unit test can walk the whole table without an event system.
 * @param caps bitmask of enum zmk_studio_lab_cap (internal to the selector).
 */
enum zmk_studio_lab_state zmk_studio_lab_evaluate(enum zmk_transport transport, uint32_t caps);

struct zmk_studio_lab_availability_changed {
    enum zmk_studio_lab_state state;
};

ZMK_EVENT_DECLARE(zmk_studio_lab_availability_changed);
