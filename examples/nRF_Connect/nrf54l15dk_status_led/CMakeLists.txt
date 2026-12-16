# =============================================================================
# @file         CMakeLists.txt
# @author       Hamas Saeed | AMS-IoT
# @version      Rev_1.0.0
# @date         16 Nov 2026
# @brief        HMS_StatusLED nRF54L15 DK example
# =============================================================================
# COPYRIGHT 2026 AMS-IoT Pvt Ltd.
# =============================================================================

cmake_minimum_required(VERSION 3.20.0)

set(HMS_STATUSLED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
set(ZEPHYR_EXTRA_MODULES "${HMS_STATUSLED_DIR}")

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(hms_statusled_example LANGUAGES C CXX ASM)

add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-std=c++17>)

target_sources(app PRIVATE src/main.cpp)
