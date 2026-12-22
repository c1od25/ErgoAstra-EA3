if(CONFIG_LAB_SHARED_INPUTS OR CONFIG_LAB_MODE_SELECT OR CONFIG_LAB_BT_CONTROLS)
  zephyr_library()
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_sources_ifdef(CONFIG_LAB_SHARED_INPUTS src/inputs/lab_shared_inputs.c)
  zephyr_library_sources_ifdef(CONFIG_LAB_MODE_SELECT src/lab_mode_select.c)
  zephyr_library_sources_ifdef(CONFIG_LAB_BT_CONTROLS src/inputs/lab_bt_button.c src/controls/lab_bt_actions.c src/indicators/lab_bt_indicators.c)
endif()

add_subdirectory(studio)

if(CONFIG_ZMK_TRIMODE_STANDALONE_HALF)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/indicators/lab_mode_rgb.c ${CMAKE_CURRENT_LIST_DIR}/src/indicators/lab_mode_activity.c)
endif()
