# The balancer firmware. Freestanding: ZEPHYR_BASE comes from the devcontainer. firmware/ is added
# as a Zephyr module, which brings the robot library, the drivers and their bindings.
cmake_minimum_required(VERSION 3.20.0)

list(APPEND ZEPHYR_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(balancer_firmware LANGUAGES C CXX)

target_sources(app PRIVATE src/main.cpp)
