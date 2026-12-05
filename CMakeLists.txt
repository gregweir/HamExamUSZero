# Adapted from the CardputerZero Template (MIT).
# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
# SPDX-FileCopyrightText: 2026 Greg Weir
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.22)
# CMake project VERSION is numeric. The Debian revision is tracked separately.
project(hamexamuszero VERSION 1.0.0 LANGUAGES C CXX ASM)
set(APP_PACKAGE_REVISION 1)
set(APP_VERSION "${PROJECT_VERSION}-${APP_PACKAGE_REVISION}")

option(USE_DESKTOP "Build the SDL2 desktop preview" ON)
set(APP_FRAMEBUFFER_DEVICE "/dev/fb0" CACHE STRING "Linux framebuffer")
set(APP_KEY_INPUT_DEVICE "" CACHE STRING "Optional Linux evdev keyboard path")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(IMAGEMAGICK NAMES magick convert REQUIRED)

include(FetchContent)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
set(LV_BUILD_CONF_PATH "${PROJECT_SOURCE_DIR}/src/lv_conf.h" CACHE PATH "" FORCE)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.5.0
    GIT_SHALLOW TRUE)
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl nlohmann_json)
set_property(DIRECTORY "${lvgl_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)

target_compile_definitions(lvgl PUBLIC HEUZ_DESKTOP=$<BOOL:${USE_DESKTOP}>)
if(USE_DESKTOP)
    find_package(SDL2 CONFIG REQUIRED)
    target_link_libraries(lvgl PUBLIC SDL2::SDL2)
endif()

set(BANK_DIR "${CMAKE_CURRENT_BINARY_DIR}/data")
file(GLOB FIGURE_INPUTS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/data/figures/*")
# Capture additions and removals as well as edits to figure bytes.
file(GENERATE OUTPUT "${BANK_DIR}/figure-inputs.txt" CONTENT "${FIGURE_INPUTS}\n")
set(BANK_FILES "${BANK_DIR}/figures.S" "${BANK_DIR}/figures.inc")
foreach(bank technician general extra)
    list(APPEND BANK_FILES "${BANK_DIR}/${bank}.json.gz")
endforeach()
foreach(figure IN LISTS FIGURE_INPUTS)
    get_filename_component(name "${figure}" NAME)
    list(APPEND BANK_FILES "${BANK_DIR}/figures/${name}")
endforeach()
add_custom_command(OUTPUT ${BANK_FILES}
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/convert_banks.py"
            --output "${BANK_DIR}" --magick "${IMAGEMAGICK}"
    DEPENDS scripts/convert_banks.py
            data/technician-2026-2030.json
            data/general-2023-2027.json
            data/extra-2024-2028.json
            "${BANK_DIR}/figure-inputs.txt"
            ${FIGURE_INPUTS}
    VERBATIM)
add_custom_target(data DEPENDS ${BANK_FILES})
configure_file(src/banks.S.in generated/banks.S @ONLY)
set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/banks.S"
    PROPERTY OBJECT_DEPENDS ${BANK_FILES})

add_library(exam_core STATIC src/exam.cpp src/storage.cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/banks.S")
add_dependencies(exam_core data)
target_include_directories(exam_core PUBLIC src)
target_link_libraries(exam_core PRIVATE nlohmann_json::nlohmann_json lvgl)
target_compile_definitions(exam_core PRIVATE LODEPNG_NO_COMPILE_CPP)
target_compile_options(exam_core PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING AND USE_DESKTOP)
    add_executable(core_test tests/core.cpp)
    target_link_libraries(core_test PRIVATE exam_core)
    add_test(NAME core COMMAND core_test)
    add_test(NAME converter COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_converter.py")
endif()

set(EXAM_FONT "${PROJECT_SOURCE_DIR}/assets/fonts/DejaVuSans-Exam.ttf")
configure_file(src/fonts.S.in generated/fonts.S @ONLY)
set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.S" PROPERTY OBJECT_DEPENDS "${EXAM_FONT}")

add_library(exam_view STATIC src/app.cpp src/figures.cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.S")
add_dependencies(exam_view data)
target_include_directories(exam_view PRIVATE "${BANK_DIR}")
target_link_libraries(exam_view PUBLIC exam_core lvgl)
target_compile_definitions(exam_view PRIVATE HEUZ_VERSION="${APP_VERSION}")
add_executable(hamexamuszero src/main.cpp src/keyboard.cpp)
target_link_libraries(hamexamuszero PRIVATE exam_view)
target_compile_definitions(hamexamuszero PRIVATE
    APP_FRAMEBUFFER_DEVICE="${APP_FRAMEBUFFER_DEVICE}"
    APP_KEY_INPUT_DEVICE="${APP_KEY_INPUT_DEVICE}")
foreach(target exam_view hamexamuszero)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()

if(BUILD_TESTING AND USE_DESKTOP)
    add_executable(preview_test tests/preview.cpp src/keyboard.cpp)
    target_link_libraries(preview_test PRIVATE exam_view)
    add_test(NAME preview COMMAND preview_test)
    set_tests_properties(preview PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
endif()

if(NOT USE_DESKTOP)
    include(cmake/cm0-package.cmake)
endif()
