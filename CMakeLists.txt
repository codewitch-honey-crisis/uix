cmake_minimum_required(VERSION 3.24)
if(NOT DEFINED IDF_TARGET)
    project(htcw_uix VERSION 2.3.0)

    # gfx: one that the project has added already, or else the folder beside this one (as in
    # gfx3_test), or else the released one
    if(NOT TARGET htcw_gfx)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../gfx/src/gfx.hpp")
            add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../gfx" "${CMAKE_CURRENT_BINARY_DIR}/gfx")
        else()
            include(FetchContent)
            FetchContent_Declare(htcw_gfx
                GIT_REPOSITORY https://github.com/codewitch-honey-crisis/gfx.git
                GIT_TAG 3.2.0
                GIT_SHALLOW ON
                FIND_PACKAGE_ARGS 3.2.0
            )
            FetchContent_MakeAvailable(htcw_gfx)
        endif()
    endif()

    # (a new source file goes in three lists: this one, the ESP-IDF one below, and
    # zephyr/CMakeLists.txt. PlatformIO and Arduino find theirs.)
    add_library(htcw_uix STATIC
        src/source/uix_core.cpp
        src/source/uix_dirty_rects.cpp
        src/source/uix_display.cpp
        src/source/uix_control.cpp
        src/source/uix_codes.cpp
        src/source/uix_scroll.cpp
        src/source/uix_input.cpp
        src/source/uix_label.cpp
        src/source/uix_text_box.cpp
        src/source/uix_keyboard.cpp
        src/source/uix_console.cpp
        # The headers, for the editor: VS Code's CMake Tools only tells IntelliSense
        # how to parse files that belong to a target. They aren't compiled.
        src/uix.h
        src/htcw_uix.h
        src/uix.hpp
        src/uix_core.hpp
        src/uix_dirty_rects.hpp
        src/uix_display.hpp
        src/uix_control.hpp
        src/uix_theme.hpp
        src/uix_button.hpp
        src/uix_range.hpp
        src/uix_switch.hpp
        src/uix_image_box.hpp
        src/uix_battery.hpp
        src/uix_painter.hpp
        src/uix_graph.hpp
        src/uix_codes.hpp
        src/uix_scroll.hpp
        src/uix_list.hpp
        src/uix_input.hpp
        src/uix_label.hpp
        src/uix_text_box.hpp
        src/uix_keyboard.hpp
        src/uix_console.hpp
        src/uix_check_box.hpp
        src/uix_spin_box.hpp
        src/uix_roller.hpp
        src/uix_message_box.hpp
        src/uix_tile_view.hpp
    )
    target_compile_features(htcw_uix PUBLIC cxx_std_17)
    target_link_libraries(htcw_uix PUBLIC htcw_gfx)
    target_include_directories(htcw_uix PUBLIC
        "${PROJECT_SOURCE_DIR}/src"
    )
else()
    # ESP-IDF component
    idf_component_register(
        SRCS
            "./src/source/uix_core.cpp"
            "./src/source/uix_dirty_rects.cpp"
            "./src/source/uix_display.cpp"
            "./src/source/uix_control.cpp"
            "./src/source/uix_codes.cpp"
            "./src/source/uix_scroll.cpp"
            "./src/source/uix_input.cpp"
            "./src/source/uix_label.cpp"
            "./src/source/uix_text_box.cpp"
            "./src/source/uix_keyboard.cpp"
            "./src/source/uix_console.cpp"
        INCLUDE_DIRS "./src"
        REQUIRES htcw_gfx esp_timer
    )
endif()
