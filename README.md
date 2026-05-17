# Health Monitoring Sensor Node - PESP Group 7 (HMSN07)

This repository contains two Zephyr applications, sensor node application (hmsn07-sensor) and base node application (hmsn07-base), intended for Raspberry Pi Pico 2. The base node implements custom Zephyr Sensor API to interact with the sensor node via I2C. Both applications are [Zephyr workspace application][workspace_app], which means a core zephyr is required before building the application.

[workspace_app]: https://docs.zephyrproject.org/latest/develop/application/index.html#zephyr-workspace-app

## Getting Started

We assume that Zephyr workspace is already created. The first step is to clone both applications (``hmsn07-base`` & ``hmsn07-sensor``). Run the following
command:

```shell
cd my-workspace
git clone https://github.com/ahyar4y/1dt108_pes_project.git .
# build sensor node application
cd hmsn07-sensor
west build -p -b rpi_pico2/rp2350a/m33 app

# build base node application
cd ../hmsn07-base
west build -p -b rpi_pico2/rp2350a/m33 app
```

### Testing

```shell
# TBD
```

### Documentation

```shell
# TBD
```