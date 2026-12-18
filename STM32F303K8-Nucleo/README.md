<a name="top"></a>

<p align="center">
  <img src="Pictures/image%201.jpeg" alt="C-BOT line following robot on a table" width="760">
</p>

<h1 align="center">C-BOT · STM32 Line Following Robot</h1>

<p align="center">
  <strong>Fast, tunable line following and line maze solving on an STM32F303K8 Nucleo.</strong><br>
  16 IR sensors · PID steering · OLED tuning UI · TB6612FNG drive · interrupt-driven control · LFR + LMS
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

[![MCU](https://img.shields.io/badge/MCU-STM32F303K8-03234B?logo=stmicroelectronics&logoColor=white)](https://www.st.com/en/microcontrollers-microprocessors/stm32f303k8.html)
[![Language](https://img.shields.io/badge/language-C11-00599C?logo=c&logoColor=white)](#about)
[![Build](https://img.shields.io/badge/build-CMake%20%2B%20Ninja-064F8C?logo=cmake&logoColor=white)](../README.md#build-and-flash)
[![HAL](https://img.shields.io/badge/driver-STM32%20HAL-03234B)](#how-it-works)
[![Toolchain](https://img.shields.io/badge/toolchain-arm--none--eabi--gcc-A42E2B)](../README.md#build-and-flash)
[![Status](https://img.shields.io/badge/status-LFR%20%2B%20LMS%20implemented-brightgreen)](#at-a-glance)

## About

C-BOT is a line-following robot built around the STM32F303K8 Nucleo. Track sensing uses a 16-channel analog IR array, steering uses a PID controller, and a TB6612FNG driver runs two N20 gear motors.

Firmware is C11 on STM32 HAL, built with CMake and Ninja. Sensing, control, motor drive, UI, audio, and maze logic are separate modules. A 1 kHz SysTick interrupt runs the control path (sensor processing, buttons, PID, motor outputs). The main loop runs non-blocking UI, logging, audio, and state machines.

The robot boots into an OLED menu with two modes:

- LFR: line following with runtime PID and speed tuning from the on-board buttons.
- LMS: line maze solving with left-first exploration, path recording, route simplification, and shortest-path replay.

Build/flash, operation, tuning, LMS mode, troubleshooting, and credits are centralized in the [master README](../README.md).

## At a Glance

| | |
|:-|:-|
| Board | STM32 Nucleo-F303K8 (Cortex-M4F, 64 MHz) |
| Sensing | LFS16-A 16-channel analog IR array behind a 16:1 analog mux |
| Control | 1 kHz interrupt-driven PID steering for LFR and LMS |
| Drive | TB6612FNG + 2× N20 metal gear motors |
| UI | 0.96-inch SSD1306 OLED, 2 pushbuttons, buzzer, status LED |
| Power | 3S Li-ion / Li-Po (11.1 V nominal, 12.6 V max) → LM2596 (~5 V to Nucleo `5V`) |
| Firmware | C11, STM32 HAL, CMake, Ninja |
| Status | LFR and LMS implemented; host unit tests for PID, buttons, maze logic, and math helpers |

## Features

- ADC end-of-conversion interrupts chain through the 16 mux channels into a double-buffered raw snapshot; the control loop reads only the newest complete scan.
- The 1 kHz SysTick control tick runs at highest priority and performs sensor processing, debounced button polling, PID steering, and motor output writes.
- Runtime tuning of `Kp`, `Kd`, and base speed from the two buttons.
- OLED dashboard showing gains, speed, edit mode, line position, and a position bar. Runtime frame transfers use interrupt-driven I²C.
- 8-bit PWM drive at approximately 17.9 kHz through the TB6612FNG, with per-side direction control.
- Non-blocking buzzer beeps for menu actions (2000 Hz, 60 ms) driven through TIM17.
- Non-blocking serial output: `printf` writes to a 1024-byte TX ring buffer drained by the USART2 TX interrupt at 115200 baud.
- LMS maze solver with manual repositioning, shortest-path replay, and non-blocking status LED patterns.
- Host unit tests for PID control, button debouncing, maze logic, and math helpers, built against stubbed hardware.
- Separate modules for sensor, control, PID, motor, UI, buttons, logger, buzzer, LED, maze logic, and mode state machines.

## Hardware

<p align="center">
  <img src="Schematics/Circuit%20Diagram/project-blaze.png" alt="C-BOT wiring diagram" width="900">
</p>

<p align="center"><em>Wiring overview generated in CirKit Designer. See the <a href="Schematics/Circuit%20Diagram/Wiring%20Table.md">full wiring table</a> for every connection.</em></p>

The full bill of materials is in [`Schematics/BoM.md`](Schematics/BoM.md). Shared components (TB6612FNG, N20 motors, LFS16-A array, OLED, buttons, buzzer, LED, buck converter, battery) are listed in the [master hardware table](../README.md#hardware); the BoM adds the Nucleo F303K8, MPU6050, castor, wheels, perfboard, and wire.

The 3S battery pack feeds the TB6612FNG `VM` and the LM2596. The LM2596 output is set to ~5 V and feeds the Nucleo `5V` pin and the IR array; the Nucleo `3V3` rail feeds the OLED, MPU6050, and TB6612FNG `VCC`. Do not connect the 5 V rail to the Nucleo `VIN` pin, which requires 7–12 V. See the [master power architecture](../README.md#power-architecture) for common-ground and bulk-capacitance rules.

## Wiring

Full pin-by-pin connections: [Wiring Table](Schematics/Circuit%20Diagram/Wiring%20Table.md).

## How It Works

The shared pipeline is described in the [master architecture](../README.md#shared-architecture). The STM32 implementation splits it across interrupts and a cooperative main loop.

### 1. Interrupt Model

| Priority | Interrupt | Responsibility |
|:-:|:-|:-|
| 0 | `SysTick_Handler` | 1 kHz `control_tick()`: sensor processing, debounced buttons, active control loop, motor outputs |
| 1 | `ADC1_2_IRQHandler` | Store one ADC sample, advance mux channel, start next single conversion |
| 2 | `I2C1_EV_IRQHandler` / `I2C1_ER_IRQHandler` | Interrupt-driven OLED frame transfers |
| 2 | `USART2_IRQHandler` | Non-blocking serial TX ring buffer |

The main loop handles lower-priority cooperative work: OLED state, application state machines, logging, buzzer timing, and status LED patterns. It does not write motor outputs directly. `HAL_Delay()` is not used in runtime tasks. The only blocking waits are boot-time OLED initialization and the initial clear.

### 2. Sensor Scan

The 16 sensors share one analog output. ADC1 runs in single-conversion mode with a 601.5-cycle sample time (~38 µs per channel at 16 MHz). Each end-of-conversion interrupt stores the sample, selects the next mux channel, and starts the next conversion. A full 16-channel scan takes about 0.6 ms (~1.6 kHz). Double buffering lets the 1 kHz control tick read the newest complete scan without reading a channel mid-conversion.

Calibration starts on BTN1 and runs for 3 s at calibration speed. [`sensor.h`](Firmware/Core/Inc/sensor.h) defines `SENSOR_LINE_INVERTED` (default `0`: higher raw reading = more active sensor); LFR and LMS share it.

### 3. Motor Drive

`motor_left()` and `motor_right()` clamp speed to ±255, set the TB6612FNG direction pins, and write the PWM compare value. TIM1/TIM3 run at approximately 17.9 kHz.

### 4. User Interface

The OLED shows a boot screen, the mode menu, mode status messages, and the LFR tuning dashboard. Buttons are active-low with internal pull-ups and 20 ms debounce. The buzzer emits short beeps on menu actions. The status LED shows LMS progress and result patterns.

## Project Structure

```text
STM32F303K8-Nucleo/
├── Firmware/
│   ├── Core/
│   │   ├── Inc/                 # Application headers
│   │   └── Src/                 # Application sources
│   ├── Drivers/                 # STM32 HAL and CMSIS
│   ├── cmake/                   # Toolchain and CubeMX CMake files
│   ├── CMakeLists.txt           # Project sources and include paths
│   ├── CMakePresets.json        # Debug/Release presets
│   ├── project_blaze_iitb.ioc   # STM32CubeMX project
│   └── STM32F303XX_FLASH.ld     # Linker script
├── Schematics/
│   ├── BoM.md                   # Full bill of materials
│   └── Circuit Diagram/
│       ├── project-blaze.png    # Wiring overview
│       └── Wiring Table.md      # Pin-by-pin connections
├── Pictures/
│   └── image 1.jpeg             # Robot photo
├── Tests/
│   ├── stubs/                   # Minimal host-side HAL stubs
│   ├── CMakeLists.txt           # Host test build
│   ├── test_common.h            # Lightweight test assertions
│   ├── test_buttons.c           # Button debounce/repeat tests
│   ├── test_maze.c              # Maze logic tests
│   ├── test_pid.c               # PID tests
│   └── test_utils.c             # Math helper tests
└── README.md
```

### Firmware Modules

| File | Responsibility |
|:-|:-|
| `main.c` | Clock, GPIO, ADC, I²C, timer, and UART init; starts `app_run()` |
| `app.c` | Top-level menu and LFR/LMS mode dispatch; runs cooperative tasks |
| `control.c` | Prioritized 1 kHz control tick: calibration, open-loop, LFR PID, maze PID, motor outputs |
| `sensor.c` | ADC EOC mux scan, double buffering, calibration, polarity mapping, position averaging |
| `buttons.c` | 1 ms debounced press/release/repeat events |
| `lfr.c` | Non-blocking LFR state machine and live tuning UI |
| `maze.c` | Pure LMS logic: zone detection, junction cases, masks, route recording/simplification |
| `maze_run.c` | Non-blocking LMS state machine: probe, turns, recording, replay, errors, UI |
| `pid.c` | PID update with anti-windup and clamping |
| `motor.c` | TB6612FNG direction and PWM control |
| `ui.c` | OLED splash, menu, status messages, PID dashboard, sensor bars |
| `status_led.c` | Non-blocking status LED patterns |
| `buzzer.c` | Non-blocking tone playback (menu beeps) |
| `log.c` | Non-blocking USART2 TX ring buffer for `printf` |
| `utils.c` | `clamp()` and `map_val()` helpers |
| `ssd1306*.c/h` | SSD1306 OLED driver, async frame flush, and fonts |

`main.c`, `stm32f3xx_hal_msp.c`, and `stm32f3xx_it.c` are CubeMX-generated. Keep custom code inside the `USER CODE BEGIN/END` blocks so regeneration does not erase it.

## License

This project is licensed under the [MIT License](../LICENSE).

<p align="center">
  <a href="#top">Back to top</a>
</p>
