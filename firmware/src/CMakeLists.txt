zephyr_library_named(balancer)

# "core/...", "rt/..." etc. for this library, the app and the tests
zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR})

zephyr_library_sources(
  robot.cpp
  actuation/drive.cpp
  commands/commands.cpp
  comms/codec.cpp
  rt/control_loop.cpp
  sensing/imu.cpp
  sensing/wheels.cpp
  supervisor/supervisor.cpp
  telemetry/telemetry.cpp)
zephyr_library_sources_ifdef(CONFIG_BALANCER_BLE comms/ble_gatt.c comms/ble_bridge.cpp)
zephyr_library_sources_ifdef(CONFIG_BALANCER_SETTINGS settings/param_storage.cpp)
zephyr_library_sources_ifdef(CONFIG_BALANCER_SHELL shell/shell_cmds.cpp)

# The ESP32 FPU is single precision and double is software: flag every implicit promotion to double.
# Not -fsingle-precision-constant, which would also rewrite the double math in Zephyr headers.
zephyr_library_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wdouble-promotion>)
