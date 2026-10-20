zephyr_library()
if(CONFIG_SHIELD_CORNECIRQUE_LEFT OR CONFIG_SHIELD_CORNECIRQUE_RIGHT)
  zephyr_library_sources(src/active_time.c src/active_time_ble.c)
endif()
if(CONFIG_SHIELD_CORNECIRQUE_LEFT AND CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM)
  zephyr_library_sources(src/status_screen.c)
endif()
zephyr_include_directories(${WEST_TOPDIR}/zmk/app/include)
message(STATUS "WEST_TOPDIR=${WEST_TOPDIR}")

if(CONFIG_SHIELD_CORNECIRQUE_LEFT)
  zephyr_library_sources(src/circular_scroll.c src/input_processor_circular_scroll.c)
  zephyr_library_link_libraries(m)
endif()


