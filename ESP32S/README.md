<a name="top"></a>

<h1 align="center">C-BOT · ESP32-S3 Line Following Robot</h1>

<p align="center">
  <strong>Gyro-damped line following and line maze solving on an ESP32-S3.</strong></p>
<p align="center">
  16 IR sensors · MPU6050 yaw-rate fusion · 1 kHz FreeRTOS control · OLED UI · Wi-Fi telemetry · TB6612FNG drive · LFR + LMS
</p>

<p align="center">
  <a href="../README.md#operating-the-robot">Operating</a> ·
  <a href="#hardware">Hardware</a> ·
  <a href="#wiring">Wiring</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#gyro-damped-pid">Gyro PID</a> ·
  <a href="../README.md#tuning">Tuning</a> ·
  <a href="../README.md#build-and-flash">Build</a> ·
  <a href="../README.md#troubleshooting">Troubleshooting</a>
</p>

[![MCU](https://img.shields.io/badge/MCU-ESP32--S3-E7352C?logo=espressif&logoColor=white)](https://www.espressif.com/en/products/socs/esp32-s3)
[![Framework](https://img.shields.io/badge/framework-Arduino--ESP32-00979D?logo=arduino&logoColor=white)](https://github.com/espressif/arduino-esp32)
[![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-4B9B45)](#freertos-architecture)
[![Language](https://img.shields.io/badge/language-C%2B%2B11-00599C?logo=cplusplus&logoColor=white)](#about)
[![Build](https://img.shields.io/badge/build-Arduino%20IDE%20%2F%20arduino--cli-064F8C)](../README.md#build-and-flash)
[![Status](https://img.shields.io/badge/status-LFR%20%2B%20LMS%20implemented-brightgreen)](#status-and-roadmap)

## About

C-BOT is a line-following robot with a line-maze solver, built around the **ESP32-S3**. This project is the ESP32-S3 version of the firmware: a modular Arduino sketch ([`Firmware/CBOT_ESP32S/CBOT_ESP32S.ino`](Firmware/CBOT_ESP32S/CBOT_ESP32S.ino) plus module `.h`/`.cpp` files in the same folder, with pin/tuning defaults in [`config.h`](Firmware/CBOT_ESP32S/config.h)) that uses FreeRTOS, the ESP32 Arduino core (`Wire`, `WiFi`, `WebServer`, and FreeRTOS), **U8g2** for the SSD1306 OLED, and **ArduinoJson** for HTTP telemetry.

Track sensing uses a 16-channel analog IR array behind a 16:1 analog mux. A TB6612FNG driver runs two N20 gear motors, and an MPU6050 gyroscope on the shared I²C bus provides Z-axis yaw rate for derivative damping.

Firmware work is split across both cores:

- **Core 1:** deterministic 1 kHz control loop (`controlTask`) plus a dedicated IR scan task (`sensorTask`).
- **Core 0:** non-blocking UI, OLED driver, buzzer, status LED, app/LFR/LMS state machines, Wi-Fi telemetry, remote tuning, and serial logging.

The robot boots into an OLED menu with two modes:

- **LFR:** line following with runtime PID and speed tuning from the on-board buttons or the web dashboard.
- **LMS:** line maze solving with left-first exploration, path recording, route simplification, and shortest-path replay.

Build/flash, operation, tuning, LMS mode, troubleshooting, and credits are centralized in the [master README](../README.md). Shared architecture and power rules are in the [master architecture](../README.md#shared-architecture) and [power architecture](../README.md#power-architecture) sections.

## At a Glance

|           |                                                                             |
| :-------- | :-------------------------------------------------------------------------- |
| Board     | ESP32-S3 (ESP32-S3 SuperMini / ESP32-S3 Dev Module)                         |
| Framework | Arduino-ESP32 core 3.x (tested with 3.3.12), FreeRTOS, U8g2, ArduinoJson  |
| Sensing   | LFS16-A 16-channel analog IR array behind a 16:1 analog mux                 |
| IMU       | MPU6050 (I²C, Z-axis yaw rate, ±500 dps, ~42 Hz DLPF)                       |
| Control   | 1 kHz `controlTask` on Core 1 with gyro-damped PID                          |
| Drive     | TB6612FNG + 2× N20 metal gear motors, 20 kHz 8-bit LEDC PWM                 |
| UI        | 0.96" SSD1306 OLED (I²C, `0x3C`), 2 pushbuttons, passive buzzer, status LED |
| Network   | Wi-Fi STA or SoftAP + HTTP dashboard/JSON API on Core 0                     |
| Power     | 3S Li-ion / Li-Po (11.1 V nominal, 12.6 V max) → LM2596 → ~5 V for board and IR array |
| Status    | LFR + LMS implemented; gyro damping and web telemetry/tuning included       |

## Features

- **16-channel IR sensing:** a dedicated Core 1 `sensorTask` scans the 16:1 mux (`S0`–`S3`) into a double-buffered raw snapshot; the control loop always reads the newest complete scan.
- **Per-sensor calibration and weighted position:** shared 0–1000 calibration and 0–15000 position pipeline on Core 1.
- **Gyro-damped PID at 1 kHz:** the IR derivative is blended with MPU6050 yaw-rate derivative; falls back automatically to pure IR derivative if the gyro is absent or a read fails.
- **Dual-core FreeRTOS design:** 1 kHz control on Core 1, non-blocking UI/OLED/network/audio/LED on Core 0, with a mutex-protected shared I²C bus and critical-section-protected shared state.
- **Non-blocking OLED UI:** U8g2-backed SSD1306 driver with a 1024-byte framebuffer and chunked 16-byte I²C frame transfers, so the shared bus is never held for a long blocking refresh.
- **Non-blocking buzzer, status LED, and serial logging:** tone/pattern schedulers plus a 2048-byte FreeRTOS stream buffer drained by the network task.
- **LFR and LMS modes:** shared modes with on-board live tuning of `Kp`, `Kd`, and base speed, repeat-on-hold, edit-mode indicator, live gyro readout (`GZ`), position bar, and LMS emergency stop.
- **Network telemetry and remote tuning:** `/api/status` JSON, `/api/tune` live PID/gyro/speed updates, and a self-contained browser dashboard.
- **Small library set:** only the ESP32 Arduino core plus **U8g2** (SSD1306 graphics/font) and **ArduinoJson** (HTTP JSON); install with `arduino-cli lib install U8g2 ArduinoJson`.

## Hardware

This version targets an **ESP32-S3** board. The sketch uses the explicit GPIO map defined in [`config.h`](Firmware/CBOT_ESP32S/config.h). If your board or wiring differs, update the `PIN_*` defines and the [wiring table](Schematics/Circuit%20Diagram/Wiring%20Table.md).

> **ADC safety with Wi-Fi:** the IR `SIG` pin is on **GPIO1 / ADC1**, which remains usable while Wi-Fi is active. Avoid ADC2 pins for analog sensing when the radio is running.

The full bill of materials is in [`Schematics/BoM.md`](Schematics/BoM.md). The 3S battery pack feeds the TB6612FNG `VM` and the LM2596; the LM2596 output is set to ~5 V and feeds the board `5V`/`VIN` pin and the IR array. The board `3V3` rail supplies the OLED, MPU6050, and TB6612FNG logic. See the [master power architecture](../README.md#power-architecture) for common-ground and bulk-capacitance rules.

## Wiring

Full pin-by-pin connections: [`Schematics/Circuit Diagram/Wiring Table.md`](Schematics/Circuit%20Diagram/Wiring%20Table.md).
Access to the I²C bus is serialized with a FreeRTOS mutex.

### FreeRTOS Architecture

| Core | Task | Priority | Rate | Responsibility |
|:-:|:-|:-:|:-|:-|
| 1 | `controlTask` | 20 | 1 kHz (`vTaskDelayUntil`) | Newest IR scan, calibration/position, button debounce, MPU6050 yaw-rate read, gyro-damped PID, motor outputs, loop timing telemetry |
| 1 | `sensorTask` | 19 | Continuous (1 ms yield) | 16-channel mux select + ADC sample into double-buffered raw scan |
| 0 | `uiTask` | 3 | 1 ms tick | Menu / LFR / LMS state machines, OLED drawing + chunked non-blocking frame flush, status LED, buzzer scheduler |
| 0 | `netTask` | 2 | 2 ms tick | Wi-Fi STA/SoftAP, HTTP server (`/`, `/api/status`, `/api/tune`), serial log drain |

Shared state is protected by FreeRTOS critical sections (`portMUX_TYPE`) or the I²C mutex (`g_i2cMutex`). The control task is pinned to Core 1 so Core 0 UI and network work cannot delay the 1 kHz loop. The OLED frame transfer locks I²C only for one small 16-byte chunk per tick, and the gyro read uses a short mutex timeout with automatic fallback to IR-only derivative if the bus is momentarily busy. Arduino `loop()` stays idle because all work runs in dedicated tasks.

### Sensor Scan

`sensorTask` selects mux channels 0–15, waits an 8 µs settle time, and reads the selected analog output with 12-bit ADC resolution and `ADC_11db` attenuation into a double-buffered `raw[16]` array. `controlTask` always consumes the newest complete scan. Calibration maps each channel from its recorded min/max to 0–1000.

### Control and Motor Drive

- **LFR / LMS PID:** shared steering logic; LMS weighs active sensors `{7,6,5,4,3,2,1,0,0,-1,-2,-3,-4,-5,-6,-7}`, ramps maze speed +1 every 2 ticks from 30 toward 120, and holds the last motor output if no sensor is active.
- **Motor drive:** speeds are clamped to ±255, direction pins are set per side, and LEDC writes 8-bit PWM at 20 kHz. LMS motor outputs are clamped to −100…255 during line following.
- **Buttons:** debounced at 1 kHz (20 ms) and generate press, release, and repeat events (400 ms delay, 100 ms rate).
- **Buzzer and LED:** non-blocking LEDC tone scheduler and status LED pattern scheduler. Menu actions emit a short beep.

### Non-Blocking UI

The U8g2 SSD1306 driver keeps a 1024-byte framebuffer. A frame is flushed page by page in 16-byte I²C chunks, one chunk per `uiTask` tick, so the shared I²C bus is never held for a long blocking transfer. The UI skips redraws while a frame is in flight and coalesces pending updates.

## Gyro-Damped PID

The MPU6050 is configured for ±500 dps (`GYRO_CONFIG = 0x08`, 65.5 LSB/dps), ~42 Hz DLPF, and a 1 kHz internal sample rate. At boot the firmware checks `WHO_AM_I` at `0x68`/`0x69` and estimates the zero-rate bias while stationary (200 samples). The control task reads `GYRO_ZOUT_H/L` every 1 ms.

The derivative term is fused:

```text
error        = 7500 − position                    (LFR)
d_IR         = error − previous_error
d_gyro       = −yawRate_dps × GYRO_SCALE
d_used       = (1 − GYRO_BLEND) × d_IR + GYRO_BLEND × d_gyro
output       = Kp × error + Ki × integral + Kd × d_used
```

- `GYRO_BLEND` (default `0.60`) selects how much of the derivative comes from yaw rate instead of the IR derivative. `0` = pure IR D-term, `1` = pure gyro D-term.
- `GYRO_SCALE` (default `0.30` error-units/ms per deg/s) converts gyroscope angular rate into the same units as the IR derivative.
- Positive yaw rate is a left (CCW) turn, which opposes positive line error; the minus sign makes the gyro term damping in both turn directions.
- If the MPU6050 is missing or a read fails, the controller automatically uses the pure IR derivative (`d_used = d_IR`). If the gyro sign appears reversed due to mounting, set `GYRO_Z_SIGN` to `-1.0f`.
- `Ki` is supported (default `0`), the integral is clamped to ±3000, and the PID output is clamped to ±510.
- The same fused controller (`gyroPidUpdate`) runs both LFR and LMS line following, so gyro damping applies in maze exploration and replay as well.

## Network Telemetry & Remote Tuning

The network task runs on Core 0 and only reads or updates shared control config through brief critical sections, so it does not block the 1 kHz control loop. Telemetry reflects live control state: app/menu/LMS state, control mode, calibration status, line position, active mask, calibrated sensor values, yaw rate, motor outputs, PID integral, gains, base speed, gyro blend/scale, loop rate, max loop time, overrun count, uptime, Wi-Fi RSSI, and free heap.

### Endpoints

| Method & Path | Purpose |
|:-|:-|
| `GET /` | Self-contained browser dashboard (polls every 250 ms) |
| `GET /api/status` | JSON telemetry snapshot |
| `GET /api/tune?kp=&ki=&kd=&speed=&gyro_blend=&gyro_scale=` | Update LFR PID/gyro/speed parameters live; returns JSON confirmation |

Example request:

```bash
curl "http://<robot-ip>/api/tune?kp=0.05&ki=0&kd=2.4&speed=150&gyro_blend=0.6&gyro_scale=0.3"
```

All parameters are optional; omitted values keep their current settings. Values are clamped to safe ranges (`kp`/`ki` 0–5, `kd` 0–50, speed 0–255, `gyro_blend` 0–1, `gyro_scale` 0–5). Remote tuning targets the LFR configuration; LMS uses the `MAZE_*` defaults each time exploration or solving starts.

### Connecting

- **SoftAP (default when `WIFI_SSID` is empty):** SSID `CBOT-ESP32`, password `cbot1234`, browse to `http://192.168.4.1/`. The dashboard and API work offline with no router.
- **STA:** fill `WIFI_SSID` / `WIFI_PASS`; the robot reconnects automatically, retrying every 5 s while disconnected. The IP address is printed to Serial Monitor and shown in the dashboard.

## License

This project is licensed under the [MIT License](../LICENSE).

<p align="center">
  <a href="#top">Back to top</a>
</p>
