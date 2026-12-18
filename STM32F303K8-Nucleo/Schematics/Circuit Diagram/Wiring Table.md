# Component Wiring Tables

> **Note:** Pins not listed are unconnected. All listed `GND` connections share a common circuit ground.

### STM32 Nucleo F303K8

| STM32 Pin | Connected To | Function |
| :--- | :--- | :--- |
| PA10 | IR Sensor S0 | Channel-select bit 0 |
| PA9 | IR Sensor S1 | Channel-select bit 1 |
| PA12 | IR Sensor S2 | Channel-select bit 2 |
| PB0 | IR Sensor S3 | Channel-select bit 3 |
| PA3 | IR Sensor SIG | Analog sensor input |
| PB6 | MPU6050 SCL, OLED SCK | Shared clock line (I²C1_SCL) |
| PB7 | MPU6050 SDA, OLED SDA | Shared data line (I²C1_SDA) |
| PB1 | TB6612FNG PWMA | Motor A speed PWM |
| PA11 | TB6612FNG AI1 | Motor A direction |
| PF1 | TB6612FNG AI2 | Motor A direction |
| PA8 | TB6612FNG PWMB | Motor B speed PWM |
| PB5 | TB6612FNG BI1 | Motor B direction |
| PB4 | TB6612FNG BI2 | Motor B direction |
| PA4 | TB6612FNG STBY | Motor driver standby enable |
| PA0 | Pushbutton 1 Pin 2 (in) | User input (internal pull-up enabled) |
| PA1 | Pushbutton 2 Pin 2 (in) | User input (internal pull-up enabled) |
| PB3 | Green LED (+) | Status LED drive |
| PA7 | Buzzer VCC | Buzzer drive |
| 3V3 | MPU6050 VCC, TB6612FNG VCC, OLED VDD | 3.3 V logic supply |
| 5V | LM2596 Out (+), IR Sensor 5V | Regulated 5 V board and sensor supply |
| VIN | — | 7–12 V supply input; not used in this build |
| GND | Common GND, LM2596 Out (−) | Ground reference |

> **Power note:** Set the LM2596 output to ~5 V and feed the Nucleo `5V` pin. The Nucleo `VIN` pin requires 7–12 V and must not be connected to the 5 V rail.

### Power Supply

**3S 18650 Battery**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| 12.6V | TB6612FNG VM, LM2596 In (+) | Battery positive |
| 0V | TB6612FNG GND, LM2596 In (−) | Battery negative |


**LM2596 Buck Converter**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| In (+ve) | Battery 12.6V | Input positive |
| In (−ve) | Battery 0V | Input negative |
| Out (+ve) | STM32 5V, IR Sensor 5V | Regulated ~5 V output |
| Out (−ve) | STM32 GND | Ground reference |

### Motor Driver & Motors

**TB6612FNG Dual Motor Driver**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| PWMA | STM32 PB1 | Motor A speed PWM |
| AI1 | STM32 PA11 | Motor A direction |
| AI2 | STM32 PF1 | Motor A direction |
| PWMB | STM32 PA8 | Motor B speed PWM |
| BI1 | STM32 PB5 | Motor B direction |
| BI2 | STM32 PB4 | Motor B direction |
| STBY | STM32 PA4 | Standby control |
| VM | Battery 12.6V | Motor supply |
| VCC | STM32 3V3 | Logic supply |
| GND | Common GND, Battery 0V | Ground reference |
| A01 | Motor A IN1 | Motor A output |
| A02 | Motor A IN2 | Motor A output |
| B01 | Motor B IN2 | Motor B output *(reversed)* |
| B02 | Motor B IN1 | Motor B output *(reversed)* |

**DC Mini Metal Gear Motors**

| Motor | Pin | Connected To |
| :--- | :--- | :--- |
| Motor A | IN1 | TB6612FNG A01 |
| Motor A | IN2 | TB6612FNG A02 |
| Motor B | IN1 | TB6612FNG B02 *(reversed)* |
| Motor B | IN2 | TB6612FNG B01 *(reversed)* |

### Sensors & Display

**LFS16-A Analog 16 IR Sensor Array**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| S0 | STM32 PA10 | Channel-select bit 0 |
| S1 | STM32 PA9 | Channel-select bit 1 |
| S2 | STM32 PA12 | Channel-select bit 2 |
| S3 | STM32 PB0 | Channel-select bit 3 |
| SIG | STM32 PA3 | Selected analog output |
| 5V | LM2596 Out (+), STM32 5V | Sensor supply (~5 V) |
| GND | Common GND | Ground reference |
| EN | Common GND | Permanently enabled (active-low) |

**MPU6050 Accelerometer & Gyroscope**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| SDA | STM32 PB7, OLED SDA | Shared data line |
| SCL | STM32 PB6, OLED SCK | Shared clock line |
| VCC | STM32 3V3 | 3.3 V supply |
| GND | Common GND | Ground reference |

*Unconnected: `INT`, `AD0`, `XCL`, `XDA`.*

**0.96-Inch OLED Display**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| SDA | STM32 PB7, MPU6050 SDA | Shared data line |
| SCK | STM32 PB6, MPU6050 SCL | Shared clock line |
| VDD | STM32 3V3 | 3.3 V supply |
| GND | Common GND | Ground reference |

### User Inputs & Indicators

| Component | Pin | Connected To | Function |
| :--- | :--- | :--- | :--- |
| Pushbutton 1 | Pin 2 (in) | STM32 PA0 | Button input |
| Pushbutton 1 | Pin 3 (out) | Common GND | Ground contact *(Pins 1 & 4 unused)* |
| Pushbutton 2 | Pin 2 (in) | STM32 PA1 | Button input |
| Pushbutton 2 | Pin 3 (out) | Common GND | Ground contact *(Pins 1 & 4 unused)* |
| Green LED | + | STM32 PB3 | LED drive *(add series resistor)* |
| Green LED | − | Common GND | Return path |
| Buzzer | VCC | STM32 PA7 | Buzzer drive |
| Buzzer | GND | Common GND | Return path |
