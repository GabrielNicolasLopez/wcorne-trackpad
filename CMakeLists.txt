zephyr_library()
zephyr_library_sources(src/swipe_back.c)
zephyr_include_directories(${WEST_TOPDIR}/zmk/app/include)
message(STATUS "WEST_TOPDIR=${WEST_TOPDIR}")