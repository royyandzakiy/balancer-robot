# Firmware commands

Run in the firmware devcontainer, from `firmware/`. Builds go to `build/<name>` (gitignored).

## native_sim (simulated robot)

```bash
west build -s app -d build/native_sim -p always -b native_sim/native
./build/native_sim/zephyr/zephyr.exe --flash_in_ram
```

`--flash_in_ram`: the flash simulator cannot use `flash.bin` on the Windows bind mount, so settings would fall back
to defaults. Leave it out (or use `--flash=/tmp/balancer.bin`) to test persistence. BLE needs `--bt-dev=hci0`
and a host adapter; without it the robot runs without BLE.

At the shell:

```
robot status                  state, estimate, loop timing, telemetry counters
robot arm                     balancing starts once upright (it already is in the sim)
robot drive 0.3 0.5           m/s, rad/s; expires after 500 ms, so repeat it
robot param list | get pitch.kp | set pitch.kp 18 | save | reset
robot ctrl [pitch_pid]        list or switch the controller (not while balancing)
robot mode tuning|app|gamepad who may drive
robot telem [mask decimation] latest sample, or configure the BLE stream
robot disarm                  motors off, clears a fault
sim state | push 0.3 | reset [pitch deg]
```

## ESP32-S3

```bash
west build -s app -d build/esp32s3 -p always -b esp32s3_devkitc/esp32s3/procpu --no-sysbuild
west flash -d build/esp32s3 --runner esp32 --esp-device /dev/ttyUSB0
python3 -m serial.tools.miniterm --raw /dev/ttyUSB0 115200
```

On Windows, attach the board's USB serial port to WSL with `usbipd attach --wsl --busid <id>` first. The pins in
`app/boards/esp32s3_devkitc_esp32s3_procpu.overlay` are placeholders (plan phase 6).

## Tests

```bash
cmake --preset gcc-linux-debug && cmake --build --preset gcc-linux-debug && ctest --preset test-gcc-linux-debug
west twister -T app -T test/ztest -p native_sim -p esp32s3_devkitc/esp32s3/procpu --outdir /tmp/twister
```

- Host GTest of `src/core` (also `gcc-linux-asan`, and `clang-cl-debug` on Windows).
- Twister: app builds for both boards, ztest (`test/ztest/robot`) and the pytest system tests (`test/pytest`,
  through `app/sample.yaml`) on native_sim. `--outdir /tmp/...` keeps twister output off the bind mount.

Python tools, from the repo root: `pip install -r tools/requirements.txt`, then `python -m pytest tools` and
`python tools/robot_client.py --help`.

## Template samples

```bash
west build -s samples/emul-shell-gpio -p always -b native_sim/native && ./samples/emul-shell-gpio/build/zephyr/zephyr.exe
west twister -T samples -p native_sim
```
