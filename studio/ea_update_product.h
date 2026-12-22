/* SPDX-License-Identifier: MIT */
#pragma once
#include "firmware_release.h"
#define EA_VERSION LAB_FIRMWARE_VERSION
#define EA_BOARD "051"
#define EA_LINEAGE "N"
#if defined(CONFIG_SOC_ESP32S3) && defined(CONFIG_LAB_ESP32S3_TINYUF2)
#define EA_TARGET "00030302"
#elif defined(CONFIG_SHIELD_EA3_RF24_V1_RF_LEFT)
#define EA_TARGET "00030101"
#elif defined(CONFIG_SHIELD_EA3_RF24_V1_RF_RIGHT)
#define EA_TARGET "00030201"
#else
#error Unsupported EA3 update target
#endif
