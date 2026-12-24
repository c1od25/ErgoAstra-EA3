# EA3 screen module: one LVGL UI shared by both display backends.
#   dongle_screen  ZMK display runtime + ZMK ST7789V driver (nRF52840, ESP32-S3)
#   ea3_rp_screen  standalone RP2040/RP2350 runtime and panel driver
zephyr_include_directories(include)
if(CONFIG_LAB_RP_SCREEN OR CONFIG_LAB_ESP32S3_DISPLAY_RUNTIME OR CONFIG_SHIELD_DONGLE_SCREEN)
  zephyr_library()
endif()

if(CONFIG_LAB_RP_SCREEN OR CONFIG_LAB_ESP32S3_DISPLAY_RUNTIME)
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_sources(runtime/backlight.c)
endif()

if(CONFIG_SHIELD_DONGLE_SCREEN)
  # Amends the library above: Zephyr's own ST7789V driver is replaced by the
  # EA3 copy so a board overlay can relocate panel parameters and orientation.
  add_subdirectory(${ZEPHYR_CURRENT_MODULE_DIR}/drivers/display)
endif()
