# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

set(IDF_TARGET esp32s3)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/ports/waveshare/components")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/tools/fetch_christmas_scene.py"
    RESULT_VARIABLE christmas_fetch_result
    OUTPUT_QUIET)
if(NOT "${christmas_fetch_result}" STREQUAL "0")
    message(FATAL_ERROR "Could not fetch the original PointSanta scene from GitHub.")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(travel_clock_esp32)
