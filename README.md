# HALMET Example Firmware

This repository provides example firmware for [HALMET: Hat Labs Marine Engine & Tank interface](https://shop.hatlabs.fi/products/halmet).

To get started with the example firmware, follow the generic SensESP [Getting Started](https://signalk.org/SensESP/pages/getting_started/) instructions but use this repository instead of the SensESP Project Template.

By default, the example firmware is configured to read the engine RPM from input D1 and the fuel level from input A1. D2 is configured as a low oil pressure alarm input.

To customize the software for your own purposes, edit the `src/main.cpp` file.
Parts intended to be customized are marked with `EDIT:` comments.

This checkout is the SV Malé HALMET project based on the official Hat Labs
firmware. Project responsibilities and the HALMET↔DISPLAY boundary are
documented in [AI_WORKING_STATE.md](AI_WORKING_STATE.md) and
[`docs/project/`](docs/project/).

## SV Malé hardware milestone – 2026-11-11

**REAL HARDWARE VERIFIED:** the flashed `halmet_espidf` firmware transfers
actual pressure, temperature and relative humidity from the local Adafruit
BME280 at I2C `0x77` through HALMET → Modbus RTU / RS-485 → DISPLAY.
The BME280 is the sole source for these three values; there is no NMEA 2000
fallback. The DISPLAY HALMET icon is green with RS-485 connected and grey
when disconnected.

Wi-Fi station/AP, Bluetooth/BLE, Signal K, mDNS and HTTP are deliberately
not started. NMEA 2000, local sensors and I/O, Modbus RTU and USB/Serial
remain available. This is not a blanket hardware acceptance of other sensors,
NMEA 2000 sources or calibration/persistence functions.
See [CURRENT_STATE.md](docs/project/CURRENT_STATE.md) for the verified scope.

## Building and flashing

`pio run` builds the `halmet_espidf` environment, which compiles ESP-IDF from source so that `sdkconfig.defaults` takes effect. This is the verified build to flash with `pio run -e halmet_espidf -t upload` over USB/Serial. The first build downloads ESP-IDF (several hundred megabytes) and takes several minutes; later builds are incremental.

The `halmet` environment (`pio run -e halmet`) uses the precompiled Arduino libraries and builds in a fraction of the time. Use it for quick compile checks only. The SV Malé application uses the local SensESP minimal builder rather than starting networking in either environment.

On Windows, keep the project on a short path without spaces; the ESP-IDF build fails on long paths.

The tacho input uses the ESP32 pulse counter (PCNT) peripheral through `DigitalInputPcntCounter`; this example targets the original ESP32 that HALMET carries and does not build for other ESP32 variants without changes.

## Upgrading from an earlier version

The environment names changed meaning. `halmet` used to be the build to flash; it is now the Arduino compile-check build described above, and `halmet_espidf` is what you flash. Plain `pio run` and `pio run -t upload` pick `halmet_espidf` automatically.

A previously generated `sdkconfig.halmet_espidf` in the project root overrides `sdkconfig.defaults` and survives `pio run -t fullclean`. After pulling a change to `sdkconfig.defaults`, delete `sdkconfig.halmet_espidf`; it is regenerated on the next build.

Flashing and diagnostics use USB/Serial. Network OTA and web configuration are not started; previously stored Wi-Fi/Signal K settings are not used and require no migration. The partition table (`default_8MB.csv`) is unchanged.
