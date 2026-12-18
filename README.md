<a name="top"></a>

<h1 align="center">Line Following &amp; Line Maze Solving Robots</h1>

<p align="center">
   16/5-channel IR sensing · PID steering · left-first maze solving · route simplification and replay
</p>

<p align="center">
  <a href="#overview">Overview</a> ·
  <a href="#platform-comparison">Platforms</a> ·
  <a href="#shared-architecture">Architecture</a> ·
  <a href="#control">Control</a> ·
  <a href="#build-and-flash">Build</a> ·
  <a href="#tuning">Tuning</a> ·
  <a href="#lms-mode">LMS</a> ·
  <a href="#troubleshooting">Troubleshooting</a>
</p>

[![Platforms](https://img.shields.io/badge/platforms-Arduino%20Nano%20%7C%20STM32F303K8%20%7C%20ESP32--S3-informational)](#platform-comparison)
[![Language](https://img.shields.io/badge/language-C%20%2F%20C%2B%2B-00599C?logo=cplusplus&logoColor=white)](#platform-comparison)
[![Driver](https://img.shields.io/badge/driver-TB6612FNG-FF6F00)](#hardware)
[![Control](https://img.shields.io/badge/control-1%20kHz%20PID-4B9B45)](#control)
[![Status](https://img.shields.io/badge/status-LFR%20%2B%20LMS-brightgreen)](#platform-comparison)

## Overview

C-BOT / P-Bot / Project Blaze (STM32 only) is a differential-drive line-following and line-maze-solving robot implemented as three independent, self-contained firmware ports. There is no shared library; each port is built and flashed on its own. This README covers the shared design.
Pin maps, build specifics, and implementation details live in the [platform READMEs](#per-platform-documentation).

**LFR:**  line following with PID steering and, where supported, runtime gain/speed tuning and gyroscope dampening.
**LMS:**  left-first maze exploration, path recording, route simplification, and shortest-path replay.

## Platform Comparison

|                | Arduino Nano                                              | STM32F303K8 Nucleo                                    | ESP32-S3                          |
| :------------- | :-------------------------------------------------------- | :---------------------------------------------------- | :-------------------------------- |
| Folder         | [`Arduino Nano/`](Arduino%20Nano/README.md)               | [`STM32F303K8-Nucleo/`](STM32F303K8-Nucleo/README.md) | [`ESP32S/`](ESP32S/README.md)     |
| MCU            | ATmega328P, 16 MHz                                        | Cortex-M4F, 64 MHz (or 72MHz)                         | Xtensa LX7, dual-core 240MHz      |
| Firmware       | 3 Arduino sketches                                        | C11 + STM32 HAL, CMake/Ninja                          | Arduino-ESP32 + FreeRTOS          |
| Track sensing  | 5 analog IR; 16 via 16:1 mux                              | 16 via 16:1 mux                                       | 16 via 16:1 mux                   |
| Control path   | Blocking loops (5-ch); non-blocking state machine (16-ch) | 1 kHz SysTick ISR                                     | 1 kHz `controlTask` on Core 1     |
| Runtime tuning | Compile-time only                                         | On-board buttons                                      | On-board buttons + web API        |
| Extras         | C-Bot OS with sensor visualization                        | C-Bot OS with sensor visualization and PID tuning     | MPU6050 feedback, Wi-Fi dashboard |


## Hardware

BoMs: [Arduino Nano](Arduino%20Nano/Schematics/BoM.md) · [STM32F303K8 Nucleo](STM32F303K8-Nucleo/Schematics/BoM.md) · [ESP32-S3](ESP32S/Schematics/BoM.md).
Pin maps and wiring live in each port's README/wiring table.

### Power Architecture

```mermaid
flowchart TB
    BAT["Battery pack<br/>3S Li-ion / Li-Po on STM32 and ESP32-S3<br/>2S LiPo on Nano"] --> VM["TB6612FNG Motor Driver"]
    BAT --> BUCK["LM2596 buck<br/>output ~5 V"]
    VM --> MOTORS["2× DC gear motors"]
    BUCK --> IR["IR sensor array"]
    BUCK --> MCU5["MCU 5 V rail<br/>STM32: 5V pin<br/>ESP32-S3: 5V/VIN pin<br/>Nano: 5V pin"]
    MCU5 -->|"STM32 / ESP32-S3<br/>3V3 rail"| DEV["OLED · MPU6050<br/>TB6612FNG VCC"]
    MCU5 -->|"Nano"| NVCC["TB6612FNG VCC"]
```

- Motors get the full raw power of the cell whereas the control electronics work with 5V, provided via the buck converter.

## Control

```mermaid
flowchart TD
    CAL["Per-sensor calibration<br/>min/max → 0–1000"]
    CAL --> POS["Weighted line position<br/>and software low pass filter"]
    POS --> PID["PID steering<br/>error = center − position<br/>output = Kp·error + Ki·integral + Kd·(error − previous_error)"]
    PID --> DRIVE["Differential drive<br/>left = speed − output<br/>right = speed + output"]
    DRIVE --> MOTORS["TB6612FNG → motors"]
```

## Operating the Robot

```mermaid
flowchart TD
    POWER["Power on"] --> MENU{"OLED menu build?"}
    MENU -->|"STM32 / ESP32-S3 / legacy OLED"| SELECT["C-BOT splash → menu<br/>BTN1: move · BTN2: enter"]
    MENU -->|"Nano 5 / 16 Array"| PROMPT["Boot directly into button prompts"]
    SELECT -->|LFR| LFR_CAL["Place array on line<br/>BTN1: calibrate"]
    SELECT -->|"LMS (STM32 / ESP32-S3)"| LMS_CAL["BTN1: calibrate"]
    PROMPT -->|LFR| LFR_CAL
    PROMPT -->|"LMS (Nano 5 / 16)"| LMS_CAL
    LFR_CAL --> LFR_GO["BTN2: start following"]
    LMS_CAL --> LMS_GO["BTN2: start exploration"]
    LMS_GO --> SOLVED{"Final platform reached?"}
    SOLVED -->|"STM32 / ESP32-S3 / Nano 16"| REPOS["Reposition at start, same orientation<br/>BTN2: replay simplified route"]
    SOLVED -->|"Nano 5 Array"| IMMEDIATE["Immediate replay<br/>no reposition wait"]
    REPOS --> AFTER["After solve or error<br/>STM32 / ESP32-S3: BTN2 → menu<br/>Nano 16: reset"]
    IMMEDIATE --> DONE["Done"]
    AFTER --> DONE
```

## Build and Flash

### Arduino Nano

Requires Arduino IDE 2.x or `arduino-cli` with the AVR board package; select **Tools → Board → Arduino Nano** with the matching processor/bootloader. The legacy OLED sketch also needs **Adafruit GFX Library** and **Adafruit SSD1306**.

```bash
# 5 Array baseline; add :cpu=atmega328old if your Nano uses the old bootloader
arduino-cli compile --fqbn arduino:avr:nano "Arduino Nano/Firmware/5 Array"
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:nano "Arduino Nano/Firmware/5 Array"
```

The 5 Array and 16 Array sketches need no external libraries; there is no CMake build or host test suite.

### STM32F303K8 Nucleo

Requires CMake ≥ 3.22, Ninja, `arm-none-eabi-gcc` on `PATH`, ST-Link, and STM32CubeProgrammer or OpenOCD.

```bash
cd STM32F303K8-Nucleo/Firmware
cmake --preset Debug && cmake --build --preset Debug   # Release: --preset Release
STM32_Programmer_CLI -c port=SWD -w build/Debug/project_blaze_iitb.elf -v -rst

cd ../Tests  # host tests; no board or ARM toolchain needed
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

[STM32 README](STM32F303K8-Nucleo/README.md).

### ESP32-S3

Requires Arduino IDE 2.x or `arduino-cli` with ESP32 Arduino core 3.x (tested 3.3.12) plus **U8g2** and **ArduinoJson** (tested with U8g2 2.36.19 and ArduinoJson 7.4.3). Open `ESP32S/Firmware/CBOT_ESP32S/CBOT_ESP32S.ino`, select **ESP32S3 Dev Module** (or the matching SuperMini board), wire per the [wiring table](ESP32S/Schematics/Circuit%20Diagram/Wiring%20Table.md), optionally set `WIFI_SSID`/`WIFI_PASS`, and upload.

```bash
arduino-cli lib install "U8g2" "ArduinoJson"
arduino-cli compile --fqbn esp32:esp32:esp32s3 ESP32S/Firmware/CBOT_ESP32S
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:esp32s3 ESP32S/Firmware/CBOT_ESP32S
```

Install the U8g2 and ArduinoJson libraries before compiling; hold BOOT while resetting if upload does not enter the bootloader.

Serial is **115200 8N1**: `logPrintf()` writes to a 2048-byte FreeRTOS stream buffer drained by `netTask`, so logging does not block control.

With blank `WIFI_SSID`, join SoftAP `CBOT-ESP32` / `cbot1234` at `http://192.168.4.1/`; see [Network Telemetry](ESP32S/README.md#network-telemetry--remote-tuning) and the [ESP32-S3 README](ESP32S/README.md).

## Tuning

- `Kp` — corrects current error; too high oscillates, too low drifts off line.
- `Ki` — removes steady-state offset; 0 by default and not exposed in the on-board UI.
- `Kd` — damps error changes; too high amplifies sensor noise.
- Faster speeds leave less time to correct. Tune maze timings only after LFR is stable.

### On-Board Controls (STM32 / ESP32-S3)

| Action | Effect |
|:-|:-|
| Press both buttons while LFR runs | Cycle edit mode `KP` → `KD` → `SPD` |
| BTN1 / BTN2 | `Kp ± 0.005` (`KP`), `Kd ± 0.05` (`KD`), base speed `± 10` (`SPD`) |
| Hold BTN1 or BTN2 | Repeat after 400 ms, then every 100 ms |
| Hold both buttons 1.2 s | Stop and return to the menu |

The OLED shows edit mode (`KP`/`KD`/`SPD`), `POS` (0–15000), and on ESP32-S3 live yaw rate `GZ` (`--` when absent).

The ESP32-S3 web dashboard also tunes `Kp`, `Ki`, `Kd`, speed, `GYRO_BLEND`, and `GYRO_SCALE` live; `GYRO_BLEND` sets the gyro share of the derivative, `GYRO_SCALE` converts deg/s to error units/ms, and a wrong gyro sign is fixed with `GYRO_Z_SIGN`.

## LMS Mode

LMS explores a line maze, records every decision, simplifies the route, and replays the shortest sequence.

```mermaid
flowchart LR
    CAL["Calibrate<br/>3 s spin"] --> EXP["Explore<br/>left-first L / S / R / B"]
    EXP --> FOLLOW["PID line following"]
    FOLLOW --> NODE{"Junction or dead end?"}
    NODE -->|"No"| FOLLOW
    NODE -->|"Dead end"| BACK["Record B and turn"] --> FOLLOW
    NODE -->|"Junction / broad surface"| PROBE["80 ms forward probe<br/>+ 20 ms settle"]
    PROBE --> END{"Stable broad platform?"}
    END -->|"No"| ACTION["Choose left → straight → right<br/>record and turn"] --> FOLLOW
    END -->|"Yes"| SIMP["Finish exploration<br/>print and simplify route"]
    SIMP --> WAIT["Reposition at start<br/>3 flashes, LED solid on"]
    WAIT -->|"Start replay"| SOLVE["Replay shortest path"]
    SOLVE --> SFOLLOW["PID line following"]
    SFOLLOW --> SNODE{"Junction or dead end?"}
    SNODE -->|"Dead end"| UTURN{"Next token is B?"}
    UTURN -->|"Yes"| TURN["U-turn"] --> SFOLLOW
    UTURN -->|"No"| ERR["Error<br/>10 rapid flashes"]
    SNODE -->|"Junction"| SPROBE["Probe final platform"]
    SPROBE --> SEND{"Final platform?"}
    SEND -->|"No"| STEP["Execute next route token"] --> SFOLLOW
    SEND -->|"Yes"| DONE["Maze solved<br/>5 flashes, LED solid on"]
```

### Algorithm

- **Sensor zones & junctions:** left `0–3`, center `4–11` (center pair `7`/`8`), right `12–15`. A branch needs ≥ 2 active sensors; straight needs ≥ 1 in center; a wide surface has ≥ 10. Classes: straight, left/right turn, T, cross, dead end.
- **Explore & probe:** order left → straight → right, U-turn at dead ends; 300 ms cooldown/latch and 120 ms dead-end confirmation prevent repeats. Final-platform probe: 80 ms forward at speed 80 + 20 ms settle; average normalized sensor change ≤ 70, ≤ 2 active-mask changes, ≥ 10 active sensors.
- **Turns:** 120 ms blind spin at speed 100, then seek until the center sensors lose the old line and acquire the new one, then 50 ms settle; timeout 3000 ms.
- **Record & simplify:** tokens `L`/`S`/`R`/`B` with a 120-step guard; relative turns become angles and `X-B-Y` triples are reduced repeatedly (`L-B-L → S`, `L-B-S → R`), then the optimized route is printed.
- **Replay & safety:** reposition at start, then replay the simplified route with the same node detection and final-platform check. Safety covers BTN1 emergency stop, path-memory/route errors, turn timeouts, unexpected dead ends, and LED error patterns.

### LMS Controls, Messages & LED

- **STM32 / ESP32-S3:** BTN1 calibrates/recalibrates or emergency-stops during active phases; BTN2 starts exploration, starts replay at `Place at start`, and returns to the menu after solved/error. Nano 16 maps to `A0`/`A1`; Nano 5 uses `BTN1` (`D12`) and `BTN2` (`D11`).
- **OLED & serial:** statuses include `LMS MODE`, `Exploring...`, `Solving...`, `Place at start`, `MAZE SOLVED`, and `LMS ERROR` with a reason (`PATH FULL`, `TURN FAILED`, `BAD DEAD END`, `ROUTE EXHAUSTED`, `EMERGENCY STOP`). Route and probe details print on serial.
- **Status LED:** on during node handling and off after each step; 3 slow flashes then solid = exploration complete/waiting to reposition; 5 slow flashes then solid = maze solved; 10 rapid flashes then solid = error/e-stop. Nano 5 flashes both LEDs 10× before replay.

## Troubleshooting

| Symptom | Likely cause | Fix |
|:-|:-|:-|
| Motors do not move / one runs backward | `STBY` low, battery off, missing common ground, motor polarity | Hold `STBY` high, charge battery, check grounds; swap backward motor leads or invert its direction pins |
| Robot veers off line / line reads inverted | Poor calibration, wrong sensor order, polarity mismatch | Recalibrate on the track; verify sensor mapping; flip `SENSOR_LINE_INVERTED` (Nano 16: `isBlackLine`) and rebuild |
| Oscillates / twitches | `Kp` too high / `Kd` too low, or `Kd` too high / sensor noise | Lower `Kp`, raise `Kd`; or lower `Kd`, shield sensor wires, improve decoupling |
| LMS stops at every junction / turn failed | Cooldown/dead-end confirm too short, or lost line | Tune `MAZE_JUNCTION_COOLDOWN_MS` / `MAZE_DEAD_END_CONFIRM_MS`; check calibration/lighting and carefully raise `MAZE_TURN_TIMEOUT_MS` |
| LMS path memory full / wrong sketch behavior | Route exceeds buffer; legacy OLED LMS is `TODO`; Nano 5 has no reposition wait | Check maze/serial route log; use `P-Bot.ino` or `MAZE_MONSTER.ino` rather than legacy LMS |
| Buttons or buzzer not working | Wiring/pull-up or wrong buzzer type | Buttons pull to GND (20 ms debounce); firmware expects a passive buzzer |
| OLED blank or slowly updating | I²C wiring/address, missing library, or expected non-blocking refresh | Check SDA/SCL, 3.3 V, common ground, address `0x3C`; install Adafruit GFX + SSD1306 for legacy Nano, U8g2 + ArduinoJson for ESP32-S3; slow refresh is expected |
| Serial garbled or missing | Wrong baud, stream-buffer overflow, or sketch has no serial output | Use 115200 8N1; reduce logging; Nano 5 Array and legacy OLED sketch have no serial output |
| ESP32-S3 gyro missing / fights turns / Wi-Fi unreachable | MPU6050 I²C issue, wrong gyro sign/scale, or Wi-Fi config | Check `WHO_AM_I` at `0x68`/`0x69` on GPIO8/9; set `GYRO_Z_SIGN = -1.0f`, lower `GYRO_SCALE`/`GYRO_BLEND`/`Kd`; blank `WIFI_SSID` → join `CBOT-ESP32` / `cbot1234` at `http://192.168.4.1/` |
| Build/upload fails | Wrong board/core/toolchain or bootloader | Nano: correct ATmega328P/old-bootloader option; STM32: install `arm-none-eabi-gcc`, Ninja, CMake ≥ 3.22, check ST-Link; ESP32: core 3.x, ESP32-S3 board, hold BOOT while resetting |
| ESP32-S3 loop overruns in telemetry | I²C bus contention or heavy logging | Check pull-ups/wiring, keep OLED chunks small, avoid high-rate Serial printing; view `overruns` in `/api/status` |

## Per-Platform Documentation

| Port | Read next |
|:-|:-|
| Arduino Nano | [Firmware variants, pin maps, calibration/PID/maze notes, legacy OLED sketch](Arduino%20Nano/README.md) |
| STM32F303K8 Nucleo | [Interrupt model, firmware modules, wiring, unit tests, project structure](STM32F303K8-Nucleo/README.md) |
| ESP32-S3 | [FreeRTOS tasks, gyro-damped PID, Wi-Fi telemetry, status and roadmap](ESP32S/README.md) |

## Credits

Arin Kumar ([@l4vndr](https://github.com/l4vndr)), Jitesh Saagar ([@JiteshSaagar](https://github.com/JiteshSaagar)), and Moquaddas Waris ([@moquaddaswaris](https://github.com/moquaddaswaris)). SSD1306 driver/font work by Olivier Van den Eede (4ilo) and Aleksander Alekseev (afiskon); QTR sensor code by Pololu; GFX and SSD1306 libraries by Adafruit for the Nano legacy OLED sketch; U8g2 by olikraus and ArduinoJson by Benoit Blanchon for the ESP32-S3 firmware.

## License

This project is licensed under the [MIT License](LICENSE).

<p align="center">
  <a href="#top">Back to top</a>
</p>
