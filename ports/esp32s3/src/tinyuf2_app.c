/* SPDX-License-Identifier: MIT */
#include <esp_app_desc.h>

/* The IDF bootloader validates this descriptor before selecting ota_0. */
const esp_app_desc_t lab_app_desc __attribute__((section(".lab_app_desc"), used, aligned(4))) = {
    .magic_word = ESP_APP_DESC_MAGIC_WORD,
    .secure_version = 0,
    .version = "EA3-TinyUF2-v5",
    .project_name = "EA3-ESP32S3",
    .idf_ver = "Zephyr-4.1-EA3",
};
