# Sensor Node Unit Tests

Unit tests for the I2C callback functions of the sensor node.

## What is tested

- `i2c_write_received_cb` — verifies the correct sensor mode is set when the base station sends a mode byte (0x00, 0x01, 0x02, 0x03, 0xFF)
- `i2c_read_requested_cb` — verifies the correct first byte is returned when the base station requests data
- `i2c_stop_cb` — verifies the buffer index resets to 0 after a read is complete

## Requirements

- WSL (Windows Subsystem for Linux)
- Python 3
- west, pyelftools (see setup below)
- Zephyr SDK installed at `C:/Users/<user>/zephyr-sdk-0.17.4`

## Setup (first time only)

Open WSL and run:

```bash
pip3 install west pyelftools --break-system-packages
export PATH=$HOME/.local/bin:$PATH
export ZEPHYR_BASE=/mnt/c/Users/<user>/zephyrproject/zephyr
export ZEPHYR_SDK_INSTALL_DIR=/mnt/c/Users/<user>/zephyr-sdk-0.17.4
```

Replace `<user>` with your Windows username.

## Build and run

```bash
cd /mnt/c/proj/1dt108_pes_project/hmsn07-sensor/tests/lib/custom
west build -b native_sim .
./build/zephyr/zephyr.exe
```

To rebuild from scratch:

```bash
rm -rf build
west build -b native_sim .
./build/zephyr/zephyr.exe
```

## Expected output

```
Running TESTSUITE sensor_callbacks
PASS - test_read_requested_capability
PASS - test_read_requested_heart_rate
PASS - test_stop_resets_buffer
PASS - test_write_received_all
PASS - test_write_received_capability
PASS - test_write_received_heart_rate
PASS - test_write_received_spo2
PASS - test_write_received_temperature
SUITE PASS - 100.00% [sensor_callbacks]: pass = 8, fail = 0, skip = 0, total = 8
PROJECT EXECUTION SUCCESSFUL
```
