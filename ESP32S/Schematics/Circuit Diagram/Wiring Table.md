# Component Wiring Tables (ESP32-S3)

> **Note:** Pins not listed are unconnected. All listed `GND` connections share a common circuit ground. GPIO assignments match the `PIN_*` defines in `Firmware/CBOT_ESP32S/config.h`.

### ESP32-S3 (SuperMini / Dev Module)

| ESP32-S3 Pin | Connected To | Function |
| :--- | :--- | :--- |
| GPIO4 | IR Sensor `S0` | Channel-select bit 0 |
| GPIO5 | IR Sensor `S1` | Channel-select bit 1 |
| GPIO6 | IR Sensor `S2` | Channel-select bit 2 |
| GPIO7 | IR Sensor `S3` | Channel-select bit 3 |
| GPIO1 | IR Sensor `SIG` | Analog sensor input (`ADC1_CH0`) |
| GPIO8 | MPU6050 `SDA`, OLED `SDA` | Shared I²C data (SDA) |
| GPIO9 | MPU6050 `SCL`, OLED `SCK` | Shared I²C clock (SCL) |
| GPIO10 | TB6612FNG `PWMA` | Motor A speed PWM (20 kHz, 8-bit) |
| GPIO11 | TB6612FNG `AIN1` | Motor A direction |
| GPIO12 | TB6612FNG `AIN2` | Motor A direction |
| GPIO13 | TB6612FNG `PWMB` | Motor B speed PWM (20 kHz, 8-bit) |
| GPIO14 | TB6612FNG `BIN1` | Motor B direction |
| GPIO21 | TB6612FNG `BIN2` | Motor B direction |
| GPIO38 | TB6612FNG `STBY` | Motor driver standby enable |
| GPIO39 | Pushbutton 1 Pin 2 (in) | User input (internal pull-up enabled) |
| GPIO40 | Pushbutton 2 Pin 2 (in) | User input (internal pull-up enabled) |
| GPIO41 | Green LED (+) via series resistor | Status LED drive |
| GPIO42 | Buzzer (+) | Passive buzzer drive (LEDC tone) |
| 3V3 | MPU6050 `VCC`, TB6612FNG `VCC`, OLED `VDD` | 3.3 V logic supply |
| 5V / VIN | LM2596 Out (+), IR Sensor `5V` | ~5 V board and sensor supply |
| GND | Common GND, LM2596 Out (−) | Ground reference |

> GPIO1 is on ADC1, so analog IR sensing continues to work while Wi-Fi is enabled. The OLED and MPU6050 share GPIO8/GPIO9 at 400 kHz; the firmware serializes access with a FreeRTOS mutex.

### Power Supply

**3S 18650 Battery**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| 12.6V | TB6612FNG `VM`, LM2596 In (+) | Battery positive |
| 0V | TB6612FNG `GND`, LM2596 In (−) | Battery negative |

**LM2596 Buck Converter**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| In (+ve) | Battery 12.6V | Input positive |
| In (−ve) | Battery 0V | Input negative |
| Out (+ve) | ESP32-S3 5V/VIN, IR Sensor `5V` | Regulated ~5 V output |
| Out (−ve) | ESP32-S3 GND, common ground | Ground reference |

### Motor Driver & Motors

**TB6612FNG Dual Motor Driver**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| PWMA | ESP32 GPIO10 | Motor A speed PWM |
| AI1 | ESP32 GPIO11 | Motor A direction |
| AI2 | ESP32 GPIO12 | Motor A direction |
| PWMB | ESP32 GPIO13 | Motor B speed PWM |
| BI1 | ESP32 GPIO14 | Motor B direction |
| BI2 | ESP32 GPIO21 | Motor B direction |
| STBY | ESP32 GPIO38 | Standby control |
| VM | Battery 12.6V | Motor supply |
| VCC | ESP32 3V3 | Logic supply |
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
| S0 | ESP32 GPIO4 | Channel-select bit 0 |
| S1 | ESP32 GPIO5 | Channel-select bit 1 |
| S2 | ESP32 GPIO6 | Channel-select bit 2 |
| S3 | ESP32 GPIO7 | Channel-select bit 3 |
| SIG | ESP32 GPIO1 | Selected analog output (`ADC1_CH0`) |
| 5V | LM2596 Out (+), ESP32 5V/VIN | Sensor supply (~5 V) |
| GND | Common GND | Ground reference |
| EN | Common GND | Permanently enabled (active-low) |

**MPU6050 Accelerometer & Gyroscope**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| SDA | ESP32 GPIO8, OLED SDA | Shared data line |
| SCL | ESP32 GPIO9, OLED SCK | Shared clock line |
| VCC | ESP32 3V3 | 3.3 V supply |
| GND | Common GND | Ground reference |

*Unconnected: `INT`, `AD0`, `XCL`, `XDA`.*

**0.96-Inch OLED Display (SSD1306, I²C address 0x3C)**

| Pin | Connected To | Function |
| :--- | :--- | :--- |
| SDA | ESP32 GPIO8, MPU6050 SDA | Shared data line |
| SCK | ESP32 GPIO9, MPU6050 SCL | Shared clock line |
| VDD | ESP32 3V3 | 3.3 V supply |
| GND | Common GND | Ground reference |

### User Inputs & Indicators

| Component | Pin | Connected To | Function |
| :--- | :--- | :--- | :--- |
| Pushbutton 1 | Pin 2 (in) | ESP32 GPIO39 | Button input |
| Pushbutton 1 | Pin 3 (out) | Common GND | Ground contact *(Pins 1 & 4 unused)* |
| Pushbutton 2 | Pin 2 (in) | ESP32 GPIO40 | Button input |
| Pushbutton 2 | Pin 3 (out) | Common GND | Ground contact *(Pins 1 & 4 unused)* |
| Green LED | + | ESP32 GPIO41 | LED drive *(add series resistor, e.g. 220–330 Ω)* |
| Green LED | − | Common GND | Return path |
| Buzzer | + (VCC) | ESP32 GPIO42 | Buzzer drive (passive buzzer) |
| Buzzer | − (GND) | Common GND | Return path |
