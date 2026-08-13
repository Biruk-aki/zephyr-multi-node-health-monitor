Markdown
# Health Monitoring Sensor Node (HMSN07)
> **PESP Group 7 Project** — Dual-Node Biometric Telemetry System

A collaborative, multi-node embedded system built on **Zephyr RTOS** for the **Raspberry Pi Pico 2 (RP2350)**. The architecture separates sensor data acquisition from data aggregation across two microcontrollers, communicating via a **custom Zephyr Sensor API driver over I2C** and streaming real-time metrics over USB serial.

---

## 🏗 System Architecture

```text
┌──────────────────────────────────────┐                       ┌──────────────────────────────────────┐                       ┌───────────────────┐
│        SENSOR NODE (Pico 2)          │                       │       BASE STATION (Pico 2)          │                       │ TERMINAL DISPLAY  │
│                                      │                       │                                      │                       │                   │
│  ├── Heart Rate (Analog Sen-KY039HS) ├─────── I2C Bus ───────►│  ├── Custom Zephyr Sensor API        ├────── USB Serial ────►│  Telemetry Output │
│  ├── SpO2 Oximeter (I2C)             │  (hmsn07 Driver)      │  └── Serial Driver                   │        Stream        │  (Host Dashboard) │
│  └── Temperature Sensor (I2C)        │                       │                                      │                       │                   │
└──────────────────────────────────────┘                       └──────────────────────────────────────┘                       └───────────────────┘
Node Breakdown
📡 Sensor Node (hmsn07-sensor)

Samples analog PPG signals (Heart Rate), I2C pulse oximetry (SpO 
2
​
 ), and ambient/body temperature.

Processes raw sensor metrics locally under Zephyr RTOS threads.

⚙️ Base Station Node (hmsn07-base)

Implements a custom Zephyr Sensor API driver to request and aggregate metrics over I2C.

Formats and streams live telemetry to a host terminal over USB.

🛠 Tech Stack
Component	Specification
Microcontrollers	Raspberry Pi Pico 2 (rpi_pico2/rp2350a/m33)
RTOS	Zephyr RTOS (Multi-threading, Workspace Applications)
Interconnect	I2C (Inter-node), USB Serial (Telemetry stream)
Sensors	Analog Sen-KY039HS, I2C PPG Oximeter, I2C Temperature
Testing Framework	Python (pytest + pyserial) for HIL integration
🚀 Getting Started
Both applications are structured as Zephyr Workspace Applications. Ensure your core Zephyr environment and west build tool are initialized prior to building.

Bash
# 1. Clone repository into your Zephyr workspace
cd my-workspace
git clone [https://github.com/Biruk-aki/zephyr-multi-node-health-monitor.git](https://github.com/Biruk-aki/zephyr-multi-node-health-monitor.git) .

# 2. Build Sensor Node Application
cd hmsn07-sensor
west build -p -b rpi_pico2/rp2350a/m33 app

# 3. Build Base Station Application
cd ../hmsn07-base
west build -p -b rpi_pico2/rp2350a/m33 app
🧪 Automated Integration Testing
This project includes a Python-based Hardware-in-the-Loop (HIL) integration test suite using pytest and pyserial to verify end-to-end communication over physical serial COM ports.

For setup details, pin wiring, dependencies, and test commands, check out the dedicated Integration Tests Guide.