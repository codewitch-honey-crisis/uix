# Copyright (c) 2026 honey the codewitch
#
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_HTCW_UIX)
zephyr_library()
zephyr_include_directories(../src)
zephyr_library_include_directories(../src)
zephyr_interface_library_named(HTCW_UIX)
zephyr_library_sources(
    ../src/source/uix_core.cpp
    ../src/source/uix_dirty_rects.cpp
    ../src/source/uix_display.cpp
    ../src/source/uix_control.cpp
    ../src/source/uix_codes.cpp
    ../src/source/uix_scroll.cpp
    ../src/source/uix_input.cpp
    ../src/source/uix_label.cpp
    ../src/source/uix_text_box.cpp
    ../src/source/uix_keyboard.cpp
    ../src/source/uix_console.cpp
)
zephyr_library_link_libraries(HTCW_UIX)
target_link_libraries(HTCW_UIX INTERFACE zephyr_interface)

endif()
