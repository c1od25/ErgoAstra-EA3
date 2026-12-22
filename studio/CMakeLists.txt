target_sources_ifdef(CONFIG_ZMK_STUDIO_TRANSPORT_CDC app PRIVATE cdc_rpc_transport.c)

if(CONFIG_LAB_USB_UPDATE OR CONFIG_LAB_USB_RESET)
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_LIST_DIR})
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/lab_update.c)
endif()

if(CONFIG_LAB_STUDIO)
  zephyr_include_directories(../include)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/studio/lab_selector.c)
  if(CONFIG_LAB_RF24_NRF24_PRX)
    target_include_directories(app PRIVATE ${CMAKE_CURRENT_LIST_DIR})
    target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/studio/lab_firmware_info.c)
    # Extend only the EA3 receiver's generated schema; leave the pinned module untouched.
    set(lab_messages_dir "${CMAKE_BINARY_DIR}/lab-studio-messages")
    file(MAKE_DIRECTORY "${lab_messages_dir}/proto/zmk")
    foreach(proto studio.proto meta.proto behaviors.proto keymap.proto
                  studio.options.in behaviors.options.in keymap.options.in)
      configure_file("${ZEPHYR_ZMK_STUDIO_MESSAGES_MODULE_DIR}/proto/zmk/${proto}"
                     "${lab_messages_dir}/proto/zmk/${proto}" COPYONLY)
    endforeach()
    configure_file("${CMAKE_CURRENT_LIST_DIR}/proto/core.proto"
                   "${lab_messages_dir}/proto/zmk/core.proto" COPYONLY)
    # Zephyr evaluates modules in a child directory before project(zmk).
    # Hand the generated schema back to that project without editing ZMK.
    set(CMAKE_PROJECT_zmk_INCLUDE "${lab_messages_dir}/use-schema.cmake" CACHE INTERNAL
        "EA3 Studio schema integration")
    configure_file("${CMAKE_CURRENT_LIST_DIR}/proto/use-schema.cmake"
                   "${lab_messages_dir}/use-schema.cmake" COPYONLY)
    target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/studio/lab_sync_status.c)
    if(CONFIG_LAB_RF24_WIRELESS_SETTINGS)
      target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/studio/lab_wireless_rpc.c)
    endif()
  endif()
  if(CONFIG_SETTINGS AND NOT CONFIG_SETTINGS_NONE)
    target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../src/studio/lab_settings_reset.c)
  endif()
endif()
if(NOT (CONFIG_LAB_STUDIO AND CONFIG_LAB_RF24_NRF24_PRX))
  if(CMAKE_PROJECT_zmk_INCLUDE STREQUAL "${CMAKE_BINARY_DIR}/lab-studio-messages/use-schema.cmake")
    unset(CMAKE_PROJECT_zmk_INCLUDE CACHE)
  endif()
endif()
