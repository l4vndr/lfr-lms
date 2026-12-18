<a name="top"></a>

<p align="center">
  <img src="Pictures/image%202.png" alt="P-Bot Arduino Nano line-following and maze-solving robot" width="340">
</p>

<h1 align="center">P-Bot · Arduino Nano Line Following &amp; Maze Robot</h1>

<p align="center">
  <strong>A compact differential-drive robot with PID line following and left-first line-maze solving.</strong><br>
  5-channel analog IR baseline · 16-channel mux alternative · TB6612FNG drive · route recording, simplification, and replay
</p>

<p align="center">
  <a href="../README.md#operating-the-robot">Operating</a> ·
  <a href="#hardware">Hardware</a> ·
  <a href="#wiring">Wiring</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="../README.md#tuning">Tuning</a> ·
  <a href="../README.md#build-and-flash">Build</a> ·
  <a href="../README.md#troubleshooting">Troubleshooting</a>
</p>

[![Board](https://img.shields.io/badge/board-Arduino%20Nano%20ATmega328P-00979D?logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Language](https://img.shields.io/badge/language-Arduino%20C%2B%2B-00599C?logo=cplusplus&logoColor=white)](#firmware-variants)
[![Driver](https://img.shields.io/badge/driver-TB6612FNG-FF6F00)](#wiring)
[![Status](https://img.shields.io/badge/status-LMS%20baseline%20%2B%2016--ch%20solver-brightgreen)](#notes-and-limits)

## About

P-Bot is an Arduino Nano robot. It follows a line, explores a line maze left-first, records its decisions, simplifies the route, and replays it. A TB6612FNG dual motor driver runs two DC gear motors, and an analog IR array reads the track.

The repository contains three sketches:

- **5 Array** (`P-Bot.ino`): the hardware-matched baseline. It matches the [wiring table](Schematics/Circuit%20Diagram/Wiring%20Table.md) and [BoM](Schematics/BoM.md) and includes calibration, PID line following, maze exploration, route simplification, and replay.
- **16 Array** (`MAZE_MONSTER.ino`): the 16-channel multiplexed array build. It has a fuller maze-solver state machine, final-platform probing, wait-for-repositioning replay, serial diagnostics, emergency-stop input, and status LED patterns. It needs its own wiring.
- **16 Array Old** (`sketch_nov11a.ino`): the C-BOT Mini OS OLED prototype the project started from. It has a menu, LFR dashboard, and buzzer; LMS is still a placeholder.

Build/flash, operation, tuning, LMS mode, troubleshooting, and credits are centralized in the [master README](../README.md). Shared architecture and power rules are in the [master architecture](../README.md#shared-architecture) and [power architecture](../README.md#power-architecture) sections.

## At a Glance

| | |
|:-|:-|
| Board | Arduino Nano (ATmega328P, 16 MHz) |
| Sensing | 5 analog IR channels (`A0`–`A3`, `A6`) baseline; optional 16:1 analog mux array |
| Control | PID line following, left-first maze exploration, route simplification, replay |
| Drive | TB6612FNG + 2× DC gear motors |
| UI | 2 pushbuttons, red/green LEDs; optional SSD1306 OLED + buzzer on the legacy sketch |
| Power | LiPo pack (2S, 7.4 V nominal / 8.4 V max recommended) → TB6612FNG `VM`; LM2596 (~5 V) → Nano `5V`, TB6612FNG `VCC`, IR array |
| Serial | 115200 baud (16 Array only); 5 Array and legacy sketch have no serial output |
| Status | 5-channel LMS baseline; 16-channel LMS implemented; OLED LMS placeholder |

## Firmware Variants

| Sketch | Sensors | What it does | Status |
|:-|:-|:-|:-|
| [`Firmware/5 Array/P-Bot.ino`](Firmware/5%20Array/P-Bot.ino) | 5 analog IR | Calibrates, follows line with PID, explores maze left-first, simplifies `L/S/R/B` path, flashes 10×, replays | Baseline; matches schematic/BoM |
| [`Firmware/16 Array/MAZE_MONSTER.ino`](Firmware/16%20Array/MAZE_MONSTER.ino) | 16 via mux | Full LMS flow with 80 ms final-platform probe, wait for manual repositioning, replay, emergency stop, serial log, LED status | Full solver; different pinout |
| [`Firmware/16 Array Old/sketch_nov11a.ino`](Firmware/16%20Array%20Old/sketch_nov11a.ino) | 16 via mux | C-BOT splash/menu, LFR with live sensor bars and timer, buzzer | Legacy; LMS is `TODO` |

## Features

- **5-channel line sensing:** the bundled `QTRSensorsAnalog` code reads `A0`–`A3` and `A6` with 4 samples per sensor and per-sensor min/max calibration.
- **16-channel option:** 4 mux-select lines scan all 16 IR channels into a calibrated array.
- **PID steering:** compile-time gains per sketch with the shared steering formula.
- **Maze solving:** left-first exploration and `X-B-Y` route simplification with a blocking 5-channel and a non-blocking 16-channel implementation.
- **Replay:** the 16-channel version waits for the robot to be returned to the start; the 5-channel version replays after its flash sequence.
- **Status feedback:** red/green LEDs on the 5-channel sketch; single status LED patterns and serial logs on the 16-channel sketch.
- **Legacy OLED UI:** 128×64 SSD1306 splash, menu, sensor-bar display, and elapsed-time readout.

## Hardware

<p align="center">
  <img src="Schematics/Circuit%20Diagram/circuit.png" alt="Arduino Nano robot circuit diagram" width="900">
</p>

<p align="center"><em>Wiring overview generated in CirKit Designer. Follow the <a href="Schematics/Circuit%20Diagram/Wiring%20Table.md">wiring table</a> as the authoritative pin-by-pin reference.</em></p>

## Wiring

Full pin-by-pin connections: [Wiring Table](Schematics/Circuit%20Diagram/Wiring%20Table.md).

### 5 Array Pin Map (matches the wiring table)

| Arduino Nano Pin | Function |
|:-|:-|
| `A0`, `A1`, `A2`, `A3`, `A6` | IR sensor channels 0–4 |
| `D2` | Red LED through 220 Ω to ground |
| `D3` | Green LED through 220 Ω to ground |
| `D4`, `D5` | TB6612FNG `AIN1`, `AIN2` (left motor direction) |
| `D6` | TB6612FNG `PWMA` (left motor PWM) |
| `D7`, `D8` | TB6612FNG `BIN1`, `BIN2` (right motor direction) |
| `D9` | TB6612FNG `PWMB` (right motor PWM) |
| `D10` | TB6612FNG `STBY` (must be high to enable) |
| `D11` | `BTN2`: start maze solving |
| `D12` | `BTN1`: calibrate |
| `GND` | Common ground |

Motor channel A is the left motor and channel B is the right motor. If one side runs backward, swap that motor's two leads or invert its direction-pin definitions in the sketch.

### 16 Array Pin Map (`MAZE_MONSTER.ino`)

| Function | Pins |
|:-|:-|
| Mux select `S0`–`S3` | `D4`, `D5`, `D2`, `D3` |
| Sensor input | `A2` |
| Left motor | `AIN1 = D10`, `AIN2 = D8`, `PWMA = D6` |
| Right motor | `BIN1 = D11`, `BIN2 = D12`, `PWMB = D9` |
| Driver standby | `STBY = A3` |
| Buttons | `A0` calibrate / emergency stop, `A1` start / replay |
| Status LED | `D13` |

The legacy OLED sketch has its own pin map at the top of its source file and uses `A4`/`A5` for I²C.

## How It Works

The 5 Array and 16 Array sketches use the shared sensing → calibration → line position → PID → differential drive pipeline described in the [master README](../README.md#shared-architecture). The details below cover the Nano-specific implementations.

### 1. Sensor Reading and Calibration

- **5 Array:** press `BTN1` (`D12`). The blocking loop spins in place while sampling all five sensors and records each channel's minimum and maximum, normalizing to 0–1000. `qtrrc.readLine()` returns a weighted line position from 0 to 4000, with 2000 as the center (`error = position − 2000`).
- **16 Array:** press `A0`. The robot spins for 3 seconds, records per-channel min/max on the 16 mux channels (ADC prescaler `/16`), and normalizes to 0–1000. Sensor weights run from `+7` at the left end through `0` at the center pair to `-7` at the right end.

### 2. PID Control

The steering formula and terms are shared (see the [master README](../README.md#pid-steering)). Per-sketch behavior:

- **5 Array:** `follow_line()` clamps motor outputs to 0–200; the line-detection threshold is `700`; motion is blocking (`delay()`/`while` loops).
- **16 Array:** line speed ramps from `30` to `120`; left/right outputs clamp to −100…255; turn speed is `100`; forward inch speed is `80`.

### 3. Maze Solving

- **16 Array:** implements the shared non-blocking LMS flow on its own pin map.
- **5 Array:** blocking variant that detects junctions from the outer/center sensors and treats an all-sensors-active condition as the end platform. It has no menu, serial logging, or emergency-stop input.

### 4. Route Storage

- **5 Array:** route buffer holds 100 steps; if it fills, the sketch stops the motors and flashes the red LED rapidly.
- **16 Array:** route buffers are 120 steps each, with a memory-full error.
- Both use the shared tokens (`L`, `S`, `R`, `B`) and `X-B-Y` simplification.

## Project Structure

```text
Arduino Nano/
├── Firmware/
│   ├── 5 Array/
│   │   └── P-Bot.ino              # 5-channel baseline LMS (matches wiring/BoM)
│   ├── 16 Array/
│   │   └── MAZE_MONSTER.ino       # 16-channel mux LMS, serial + LED status
│   └── 16 Array Old/
│       └── sketch_nov11a.ino      # OLED C-BOT prototype (LFR working, LMS TODO)
├── Pictures/
│   ├── image 1.png
│   └── image 2.png
├── Schematics/
│   ├── BoM.md                     # Bill of materials
│   └── Circuit Diagram/
│       ├── circuit.png            # Wiring overview
│       └── Wiring Table.md        # Pin-by-pin connections
└── README.md
```

## Notes and Limits

- **5 Array sketch:** all motion is blocking; there is no OLED, no serial output, and no emergency-stop input. The route buffer is bounded at 100 steps and halts with a rapid red LED error if exceeded. Both LEDs flash 10× (~4 s) at the final platform, then replay starts immediately without a repositioning wait.
- **16 Array sketch:** implements the full maze flow and feedback on a 16-channel pinout that differs from the 5 Array wiring table. Sensor polarity is selected by `isBlackLine` at the top of the sketch. Reset the board after `FINISHED` or `ERROR` to run again.
- **Legacy OLED sketch:** useful as an LFR display prototype; LMS is a placeholder. It relies on the Adafruit SSD1306/GFX libraries.

## License

This project is licensed under the [MIT License](../LICENSE).

<p align="center">
  <a href="#top">Back to top</a>
</p>
