cmake_minimum_required(VERSION 3.24)
# Draws the pictures in docs/images, with uix itself. The fonts and images it reads
# are in the test repository, https://github.com/codewitch-honey-crisis/gfx3_test
#
#   cmake -S docs/samples -B docs/samples/build -DUIX_DOC_ASSETS=<path to gfx3_test>
#   cmake --build docs/samples/build --config Release
#   docs/samples/build/uix_doc_samples          (Release\ on Visual Studio)
project(uix_doc_samples VERSION 0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(NOT TARGET htcw_uix)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_BINARY_DIR}/uix")
endif()

# (in the test repository, this is the uix folder in it)
set(UIX_DOC_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/../../.." CACHE PATH "The folder with test_fonts and test_images in it")
if(NOT EXISTS "${UIX_DOC_ASSETS}/test_fonts" OR NOT EXISTS "${UIX_DOC_ASSETS}/test_images")
    message(FATAL_ERROR "Set UIX_DOC_ASSETS to a copy of https://github.com/codewitch-honey-crisis/gfx3_test")
endif()

add_executable(uix_doc_samples main.cpp examples.hpp png_out.hpp)
if(MSVC)
    target_compile_options(uix_doc_samples PRIVATE /W4 /Zc:__cplusplus /wd4127)
    target_compile_definitions(uix_doc_samples PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(uix_doc_samples PRIVATE -Wall -Wextra)
endif()
target_compile_definitions(uix_doc_samples PRIVATE
    UIX_DOC_ASSETS="${UIX_DOC_ASSETS}"
    UIX_DOC_LOGO="${CMAKE_CURRENT_SOURCE_DIR}/../../logo.svg"
    UIX_DOC_IMAGES="${CMAKE_CURRENT_SOURCE_DIR}/../images")
target_link_libraries(uix_doc_samples PRIVATE htcw_uix)
