/* SPDX-License-Identifier: MIT */

#include <errno.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/devicetree.h>
#include <zmk/settings.h>
#include "firmware_release.h"
#ifdef CONFIG_ERGOASTRA_UPDATE
#include <ea_update.h>
#endif

#if defined(CONFIG_SOC_ESP32S3)
#include <soc/rtc_cntl_reg.h>
#include <zephyr/sys/sys_io.h>
#define LAB_UPDATE_ROLE "dongle"
#else
#include <hal/nrf_power.h>
#include <dt-bindings/zmk/reset.h>
#if defined(CONFIG_LAB_USB_RESET)
#define LAB_UPDATE_ROLE "half"
#elif defined(CONFIG_SHIELD_EA3_RF24_V1_RF_LEFT)
#define LAB_UPDATE_ROLE "left"
#else
#define LAB_UPDATE_ROLE "right"
#endif
#endif

#if defined(CONFIG_LAB_USB_RESET)
static const char identity[] =
    "EA3-RESET/1 " LAB_UPDATE_ROLE " " LAB_FIRMWARE_VARIANT " " LAB_FIRMWARE_VERSION;
static int reset_result = -EAGAIN;

#if defined(CONFIG_SHIELD_SETTINGS_RESET)
BUILD_ASSERT(!IS_ENABLED(CONFIG_ZMK_SETTINGS_RESET_ON_START),
             "EA3 reports the result of its own settings erase");

static int lab_reset_half_settings(void) {
    reset_result = zmk_settings_erase();
    return reset_result;
}

/* Keep the settings_reset shield's initialization order. */
SYS_INIT(lab_reset_half_settings, POST_KERNEL, 60);
#else
void lab_usb_reset_completed(int result) { reset_result = result; }
#endif
#else
static const char identity[] =
    "EA3-UPDATE/1 " LAB_UPDATE_ROLE " " LAB_FIRMWARE_VARIANT " " LAB_FIRMWARE_VERSION;
#endif
static char nonce[17];
static int64_t expires_at;

static int update_id(const struct shell *shell, size_t argc, char **argv) {
    if (strlen(argv[1]) != sizeof(nonce) - 1 ||
        strspn(argv[1], "0123456789abcdef") != sizeof(nonce) - 1) {
        return -EINVAL;
    }
    memcpy(nonce, argv[1], sizeof(nonce));
    expires_at = k_uptime_get() + 15000;
#if defined(CONFIG_LAB_USB_RESET)
    shell_print(shell, "%s %s %d", identity, nonce, reset_result);
#else
    shell_print(shell, "%s %s", identity, nonce);
#endif
    return 0;
}

static int update_uf2(const struct shell *shell, size_t argc, char **argv) {
    if (!nonce[0] || k_uptime_get() >= expires_at ||
        strcmp(argv[1], LAB_UPDATE_ROLE) || strcmp(argv[2], nonce)) {
        return -EINVAL;
    }
    nonce[0] = '\0';

#ifdef CONFIG_ERGOASTRA_UPDATE
    return ea_update_schedule();
#else
#if defined(CONFIG_SOC_ESP32S3)
    /* TinyUF2 0.35.0 reads the ESP-IDF reset hint in RTC STORE6. */
    const uint32_t hint = 0x11F2;
    sys_write32(BIT(31) | (hint << 16) | hint, RTC_CNTL_STORE6_REG);
#else
    nrf_power_gpregret_set(NRF_POWER, 0, RST_UF2);
#endif
    sys_reboot(SYS_REBOOT_WARM);
    return 0;
#endif
}

#if defined(CONFIG_LAB_USB_RESET)
SHELL_CMD_ARG_REGISTER(ea3_reset_id, NULL, "Report settings reset status: <nonce>", update_id, 2, 0);
#else
SHELL_CMD_ARG_REGISTER(ea3_update_id, NULL, "Identify EA3 update target: <nonce>", update_id, 2, 0);
#endif
SHELL_CMD_ARG_REGISTER(ea3_update_uf2, NULL, "Enter UF2: <role> <nonce>", update_uf2, 3, 0);
