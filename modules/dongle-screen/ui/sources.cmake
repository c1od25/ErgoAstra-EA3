# Shared UI selection for both display backends. Hardware/runtime sources stay
# with their owner; this list must match custom_status_screen.c's widget gates.
set(lab_ui_root ${CMAKE_CURRENT_LIST_DIR})
zephyr_library_sources(${lab_ui_root}/src/custom_status_screen.c
  ${lab_ui_root}/src/theme.c)
foreach(widget OUTPUT BATTERY LAYER MOD SHOWKEY)
  string(TOLOWER ${widget} source)
  zephyr_library_sources(${lab_ui_root}/src/widgets/${source}_status.c)
endforeach()
foreach(widget WPM SCANNER GIF RAIN SLEEP SPLASH)
  string(TOLOWER ${widget} source)
  if((widget STREQUAL "SPLASH" AND CONFIG_DONGLE_SCREEN_SPLASH) OR
     CONFIG_DONGLE_SCREEN_${widget}_ACTIVE)
    zephyr_library_sources(${lab_ui_root}/src/widgets/${source}_status.c)
  endif()
endforeach()
file(GLOB font_sources CONFIGURE_DEPENDS ${lab_ui_root}/src/fonts/*.c)
zephyr_library_sources(${font_sources})
if(CONFIG_DONGLE_SCREEN_GIF_ACTIVE)
  file(GLOB gif_sources CONFIGURE_DEPENDS ${lab_ui_root}/src/gifs/*.c)
  zephyr_library_sources(${gif_sources})
endif()
