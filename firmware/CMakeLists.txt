# Host build of the platform-free core (src/core/) and its GTest suite. Not the firmware: the
# Zephyr app is firmware/app (west build), and the Zephyr module build is zephyr/CMakeLists.txt.
cmake_minimum_required(VERSION 3.28)

include(project_options.cmake)

project(
  balancer-firmware-host
  LANGUAGES CXX
  DESCRIPTION "Host unit tests for the balancer firmware core")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(cmake/configure_target.cmake)

# Header-only; the Zephyr build compiles the same headers through zephyr/CMakeLists.txt
add_library(balancer_core INTERFACE)
target_include_directories(balancer_core INTERFACE ${PROJECT_SOURCE_DIR}/src)
target_compile_features(balancer_core INTERFACE cxx_std_23)

if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(test/unit)
endif()
