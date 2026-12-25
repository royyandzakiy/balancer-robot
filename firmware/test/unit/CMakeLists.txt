include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP ON
  SYSTEM)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE) # match the CRT of the tests on MSVC/clang-cl
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(
  unit_tests
  test_closed_loop.cpp
  test_control.cpp
  test_estimation.cpp
  test_params.cpp
  test_plant.cpp
  test_primitives.cpp
  test_telemetry.cpp)
target_link_libraries(unit_tests PRIVATE balancer_core GTest::gtest_main)
configure_target(unit_tests)

include(GoogleTest)
gtest_discover_tests(unit_tests)
