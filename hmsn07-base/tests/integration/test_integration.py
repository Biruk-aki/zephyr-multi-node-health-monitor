"""
Integration test for HMSN07 base station.

Requires:
- Both boards powered and connected via I2C
- Base station connected to PC via USB serial

Usage:
    pytest test_integration.py --port COM23
"""

import pytest
import serial
import time
import re





@pytest.fixture
def board(pytestconfig):
    port = pytestconfig.getoption("--port")
    ser = serial.Serial(port, baudrate=115200, timeout=3)
    time.sleep(2)
    ser.reset_input_buffer()
    yield ser
    ser.write(b'q')
    ser.close()


def read_lines(ser, count=5):
    lines = []
    for _ in range(count):
        line = ser.readline().decode('utf-8', errors='ignore').strip()
        if line:
            lines.append(line)
    return lines


def test_heart_rate(board):
    """Press 1 - expect Heart rate lines with a numeric value"""
    board.write(b'1')
    time.sleep(3)
    lines = read_lines(board, count=8)

    matched = [l for l in lines if l.startswith("Heart rate:")]
    assert len(matched) > 0, f"No heart rate output received. Got: {lines}"

    for line in matched:
        m = re.search(r"Heart rate: (\d+) BPM", line)
        assert m is not None, f"Could not parse heart rate value from: {line}"
        # No range check - analog sensor (sen-ky039hs) may not be connected

    board.write(b'q')
    time.sleep(1)
    board.reset_input_buffer()


def test_spo2(board):
    """Press 2 - expect SpO2 lines with a numeric value 0-100"""
    board.write(b'2')
    time.sleep(3)
    lines = read_lines(board, count=8)

    matched = [l for l in lines if l.startswith("Blood oxygen")]
    assert len(matched) > 0, f"No SpO2 output received. Got: {lines}"

    for line in matched:
        m = re.search(r"Blood oxygen \(SpO2\): (\d+) %", line)
        assert m is not None, f"Could not parse SpO2 value from: {line}"
        value = int(m.group(1))
        assert 0 <= value <= 100, f"SpO2 out of range: {value}"

    board.write(b'q')
    time.sleep(1)
    board.reset_input_buffer()


def test_temperature(board):
    """Press 3 - expect Temperature lines with a value between 10 and 50 C"""
    board.write(b'3')
    time.sleep(3)
    lines = read_lines(board, count=8)

    matched = [l for l in lines if l.startswith("Temperature:")]
    assert len(matched) > 0, f"No temperature output received. Got: {lines}"

    for line in matched:
        m = re.search(r"Temperature: ([\d]+)\.([\d]+) C", line)
        assert m is not None, f"Could not parse temperature value from: {line}"
        value = float(f"{m.group(1)}.{m.group(2)}")
        assert 10.0 <= value <= 50.0, f"Temperature out of range: {value}"

    board.write(b'q')
    time.sleep(1)
    board.reset_input_buffer()