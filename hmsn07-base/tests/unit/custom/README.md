# Base Station Driver Unit Tests

Unit tests for the hmsn07 driver's channel_get logic on the base station.

## What is tested

- `hmsn07_channel_get` with heart rate data — verifies correct value is returned in `val.val1`
- `hmsn07_channel_get` with SpO2 data — verifies correct value is returned in `val.val1`
- `hmsn07_channel_get` with temperature data — verifies temperature is correctly split into `val.val1` (integer) and `val.val2` (decimal)
- `hmsn07_channel_get` with invalid channel — verifies `-ENOTSUP` is returned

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
cd /mnt/c/proj/1dt108_pes_project/hmsn07-base/tests/unit/custom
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
Running TESTSUITE hmsn07_driver
PASS - test_channel_get_heart_rate
PASS - test_channel_get_invalid
PASS - test_channel_get_spo2
PASS - test_channel_get_temperature
SUITE PASS - 100.00% [hmsn07_driver]: pass = 4, fail = 0, skip = 0, total = 4
PROJECT EXECUTION SUCCESSFUL
```