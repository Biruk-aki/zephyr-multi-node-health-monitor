# Base Station Integration Tests

Integration tests for the HMSN07 system. These tests verify the full chain:
sensor node reads real sensor data → sends over I2C → base station driver receives it → prints over serial.

## What is tested

- `test_heart_rate` — sends mode `1` to base station, verifies `"Heart rate: X BPM"` appears with a parseable number. No range check since analog sensor (sen-ky039hs) may not be connected.
- `test_spo2` — sends mode `2` to base station, verifies `"Blood oxygen (SpO2): X %"` appears with a value between 0 and 100. 0% is valid when no finger is detected.
- `test_temperature` — sends mode `3` to base station, verifies `"Temperature: X.XX C"` appears with a value between 10.0 and 50.0 degrees.

## Hardware required

- Sensor node (Raspberry Pi Pico 2) — powered, flashed, connected to base station via I2C
- Base station (Raspberry Pi Pico 2) — powered, flashed, connected to PC via USB
- Both boards wired together over I2C

## Software required

- Python 3
- pytest
- pyserial

## Setup (first time only)

```bash
pip install pytest pyserial
```

## How to run

Close any serial monitor (PuTTY, VS Code serial monitor) before running — only one program can use the COM port at a time.

Find your COM port in Windows Device Manager under "Ports (COM & LPT)".

Then run:

```bash
cd hmsn07-base/tests/integration
pytest test_integration.py --port <YOUR_COM_PORT> -v
```

Replace `<YOUR_COM_PORT>` with your actual port, for example:

```bash
pytest test_integration.py --port COM23 -v
```

## Expected output

```
collected 3 items

test_integration.py::test_heart_rate PASSED    [ 33%]
test_integration.py::test_spo2 PASSED          [ 66%]
test_integration.py::test_temperature PASSED   [100%]

3 passed in 24.07s
```