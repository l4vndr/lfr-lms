# Component Wiring Tables

> **Note:** Pins not listed are unconnected. All listed `GND` connections share a common circuit ground. The table matches the 5 Array baseline sketch (`Firmware/5 Array/P-Bot.ino`). The 16 Array (`MAZE_MONSTER.ino`) and legacy OLED sketches use their own pin maps, documented in the [Nano README](../../README.md) and at the top of each sketch.

### Arduino Nano (ATmega328P)

| Arduino Nano Pin | Connected To | Function |
| :--- | :--- | :--- |
| A0 | 5-channel IR sensor output 0 | Sensor channel 0 |
| A1 | 5-channel IR sensor output 1 | Sensor channel 1 |
| A2 | 5-channel IR sensor output 2 | Sensor channel 2 |
| A3 | 5-channel IR sensor output 3 | Sensor channel 3 |
| A4 | — | Unconnected; available for I²C SDA |
| A5 | — | Unconnected; available for I²C SCL |
| A6 | 5-channel IR sensor output 4 | Sensor channel 4 |
| D2 | 220 Ω resistor → red LED anode | Status LED drive |
| D3 | 220 Ω resistor → green LED anode | Status LED drive |
| D4 | TB6612FNG `AIN1` | Motor A direction |
| D5 | TB6612FNG `AIN2` | Motor A direction |
| D6 | TB6612FNG `PWMA` | Motor A speed PWM |
| D7 | TB6612FNG `BIN1` | Motor B direction |
| D8 | TB6612FNG `BIN2` | Motor B direction |
| D9 | TB6612FNG `PWMB` | Motor B speed PWM |
| D10 | TB6612FNG `STBY` | Motor driver standby enable |
| D11 | Pushbutton 2 (`BTN2`) | Start / explore input (active-low to GND) |
| D12 | Pushbutton 1 (`BTN1`) | Calibrate input (active-low to GND) |
| 5V | LM2596 Out (+), TB6612FNG `VCC`, IR sensor VCC | Regulated ~5 V logic and sensor rail |
| VIN | — | 7–12 V input only; leave unconnected in this build |
| GND | Common ground | Shared by Nano, driver, sensor, LEDs, buttons, buck converter, and battery |

> **Power note:** The TB6612FNG `VCC` pin is a logic supply rated to 5.5 V maximum. It must connect to the regulated 5 V rail (Nano `5V` / LM2596 output), never to Nano `VIN`. Power the Nano from either USB or the regulated 5 V buck rail, not both.

### Power Supply

**LiPo Battery (2S, 7.4 V nominal / 8.4 V max recommended)**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| + | TB6612FNG `VM`, LM2596 In (+) | Motor and buck converter supply |
| − | LM2596 In (−), common GND | Ground reference |

> The original Nano BoM recorded only "LiPo Battery"; a 2S pack is recommended so `VM` stays well within the TB6612FNG 13.5 V limit and the LM2596 input range. Confirm your pack's voltage before connecting, and use a protected, fused pack.

**LM2596 Buck Converter (set to ~5 V)**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| In (+ve) | Battery + | Input positive |
| In (−ve) | Battery − | Input negative |
| Out (+ve) | Nano `5V`, TB6612FNG `VCC`, IR sensor VCC | Regulated ~5 V output |
| Out (−ve) | Common GND | Ground reference |

### Motor Driver & Motors

**TB6612FNG Dual Motor Driver**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| PWMA | Nano D6 | Motor A speed PWM |
| AIN1 | Nano D4 | Motor A direction |
| AIN2 | Nano D5 | Motor A direction |
| PWMB | Nano D9 | Motor B speed PWM |
| BIN1 | Nano D7 | Motor B direction |
| BIN2 | Nano D8 | Motor B direction |
| STBY | Nano D10 | Standby control (drive high to run) |
| VM | Battery + | Motor supply |
| VCC | Regulated 5 V rail | Logic supply (5.5 V maximum) |
| GND | Common GND, Battery − | Ground reference |
| AO1 | Motor A IN1 | Motor A output |
| AO2 | Motor A IN2 | Motor A output |
| BO1 | Motor B IN1 | Motor B output |
| BO2 | Motor B IN2 | Motor B output |

> The motors are not labeled M1/M2; the table identifies them by driver channel. If a side runs backward, swap that motor's two leads or invert its direction pins in firmware.

**DC Motors**

| Motor | Pin | Connected To |
| :--- | :--- | :--- |
| Motor A | IN1 | TB6612FNG AO1 |
| Motor A | IN2 | TB6612FNG AO2 |
| Motor B | IN1 | TB6612FNG BO1 |
| Motor B | IN2 | TB6612FNG BO2 |

### Sensors & Display

**5-Channel Analog IR Sensor Array**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| OUT0 | Nano A0 | Sensor channel 0 |
| OUT1 | Nano A1 | Sensor channel 1 |
| OUT2 | Nano A2 | Sensor channel 2 |
| OUT3 | Nano A3 | Sensor channel 3 |
| OUT4 | Nano A6 | Sensor channel 4 |
| VCC | Regulated 5 V rail | Sensor supply |
| GND | Common GND | Ground reference |

### User Inputs & Indicators

| Component | Pin | Connected To | Function |
| :--- | :--- | :--- | :--- |
| Pushbutton 1 (`BTN1`) | Pin 1 (in) | Nano D12 | Calibration input |
| Pushbutton 1 (`BTN1`) | Pin 3 (out) | Common GND | Ground contact |
| Pushbutton 2 (`BTN2`) | Pin 1 (in) | Nano D11 | Start / explore input |
| Pushbutton 2 (`BTN2`) | Pin 3 (out) | Common GND | Ground contact |
| Red LED | Anode | Nano D2 via 220 Ω resistor | Status LED drive |
| Red LED | Cathode | Common GND | Return path |
| Green LED | Anode | Nano D3 via 220 Ω resistor | Status LED drive |
| Green LED | Cathode | Common GND | Return path |
