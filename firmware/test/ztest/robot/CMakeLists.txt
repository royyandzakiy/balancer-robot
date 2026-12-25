# ztest on native_sim: the robot library and the simulated plant, without the app's main
cmake_minimum_required(VERSION 3.20.0)

set(FIRMWARE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
list(APPEND ZEPHYR_EXTRA_MODULES ${FIRMWARE_DIR})
set(DTC_OVERLAY_FILE ${FIRMWARE_DIR}/app/boards/native_sim_native.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(balancer_ztest LANGUAGES C CXX)

target_sources(app PRIVATE src/robot_fixture.cpp src/test_closed_loop.cpp src/test_codec.cpp)
