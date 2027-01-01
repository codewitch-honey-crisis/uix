cmake_minimum_required(VERSION 3.24)
# uix's tests, on the desktop:
#   cmake -S tests -B tests/build && cmake --build tests/build && ctest --test-dir tests/build
project(uix_test VERSION 0.1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT TARGET htcw_uix)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_CURRENT_BINARY_DIR}/uix")
endif()

add_executable(uix_test
    src/main.cpp
    src/test_display.cpp
    src/test_controls.cpp
    src/test_input.cpp
    src/test_suite.cpp
    src/test_keys.cpp
    src/test_look.cpp
    src/test_text_box.cpp
    src/test_keyboard.cpp
    src/test_console.cpp
    src/test_encoder.cpp
    src/test_choices.cpp
    src/test_pages.cpp
    src/test_rig.hpp
    src/sim_panel.hpp
    src/test_harness.hpp
)
if(MSVC)
    target_compile_options(uix_test PRIVATE /W4 /Zc:__cplusplus /wd4127)
    target_compile_definitions(uix_test PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(uix_test PRIVATE -Wall -Wextra)
endif()
# (a test runs two displays, each on a thread of its own)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
target_link_libraries(uix_test htcw_uix Threads::Threads)
target_include_directories(uix_test PRIVATE "${PROJECT_SOURCE_DIR}/src")

enable_testing()
add_test(NAME uix_test COMMAND uix_test WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
