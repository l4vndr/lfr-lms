/*
 * ============================================================================
 *  C-BOT · ESP32-S3 Line Following Robot + Line Maze Solver
 * ============================================================================
 *
 *  Board        : ESP32-S3 (ESP32-S3 SuperMini / ESP32-S3 Dev Module)
 *  Framework    : Arduino IDE + Arduino-ESP32 core (FreeRTOS)
 *  Sensors      : LFS16-A 16-channel analog IR array through a 16:1 mux
 *  IMU          : MPU6050 gyroscope (Z yaw-rate, I2C)
 *  Motor driver : TB6612FNG + 2x N20 gear motors
 *  UI           : 0.96" SSD1306 OLED (I2C), 2 pushbuttons, status LED, buzzer
 *
 *  ARCHITECTURE (dual-core FreeRTOS):
 *    Core 1, prio 20 : controlTask  - deterministic 1 kHz loop:
 *                       newest IR scan -> calibration/position -> buttons ->
 *                       MPU6050 yaw rate -> gyro-damped PID -> motor PWM
 *    Core 1, prio 19 : sensorTask   - continuous 16-channel mux/ADC double
 *                       buffered scan; yields once per tick
 *    Core 0, prio 3  : uiTask       - non-blocking app/menu/LFR/LMS state
 *                       machines, OLED drawing + chunked I2C flush, LED, buzzer
 *    Core 0, prio 2  : netTask      - Wi-Fi HTTP telemetry, remote PID/gyro
 *                       tuning, browser dashboard, non-blocking serial log
 *
 *  GYRO-DAMPED PID:
 *    output = Kp*e + Ki*integral + Kd * ((1 - blend)*dError_IR + blend*dError_Gyro)
 *    dError_Gyro = -yawRate_dps * gyroScale
 *    The MPU6050 yaw rate replaces part of the IR derivative term, damping
 *    lateral wagging on straights and allowing higher cornering speed.
 *
 *  DEPENDENCIES: ESP32 Arduino core (Wire, WiFi, WebServer, FreeRTOS),
 *                U8g2 (SSD1306 OLED), ArduinoJson (HTTP telemetry/API).
 * ============================================================================
 */

/*
 * MODULE LAYOUT (Arduino IDE compiles every .cpp in this sketch folder):
 *   config.h ......... hardware pins, tuning defaults, timing constants
 *   util.h ........... clamp/map helpers
 *   sync.h/.cpp ...... shared critical-section lock
 *   i2c_bus.h/.cpp ... shared I2C mutex
 *   log.h/.cpp ....... FreeRTOS stream-buffer serial log
 *   buttons.h/.cpp ... debounced button events
 *   sensor.h/.cpp .... 16-channel mux scan, calibration, position
 *   oled.h/.cpp ...... U8g2 SSD1306 framebuffer + chunked flush
 *   gyro.h/.cpp ...... MPU6050 yaw-rate driver
 *   pwm.h/.cpp ....... LEDC compatibility layer
 *   motors.h/.cpp .... TB6612FNG motor driver
 *   buzzer.h/.cpp .... non-blocking tones/melodies
 *   status_led.h/.cpp  status LED patterns
 *   pid.h/.cpp ....... gyro-damped PID
 *   control.h/.cpp ... shared control state + 1 kHz controlTask
 *   maze.h/.cpp ...... maze detection + route simplification
 *   ui.h/.cpp ........ OLED screen layouts
 *   lfr.h/.cpp ....... LFR mode state machine
 *   lms.h/.cpp ....... LMS mode state machine
 *   app.h/.cpp ....... menu + uiTask dispatch
 *   network.h/.cpp ... Wi-Fi HTTP API/telemetry + log drain
 *   web_page.h ....... dashboard HTML
 */

#include <Arduino.h>
#include <Wire.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "app.h"
#include "buzzer.h"
#include "config.h"
#include "control.h"
#include "gyro.h"
#include "i2c_bus.h"
#include "log.h"
#include "motors.h"
#include "network.h"
#include "sensor.h"
#include "status_led.h"

void setup() {
    Serial.begin(115200);
    logInit();
    logPrintf("\nC-BOT ESP32-S3 firmware boot\n");

    i2cBusInit();

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    Wire.setTimeOut(20);

    controlInit();
    motorInit();
    statusLedInit();
    buzzerInit();
    gyroInit();
    appInit();

    xTaskCreatePinnedToCore(netTask, "netTask", 12288, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(uiTask, "uiTask", 8192, NULL, 3, NULL, 0);
    xTaskCreatePinnedToCore(sensorTask, "sensorTask", 4096, NULL, 19, NULL, 1);
    xTaskCreatePinnedToCore(controlTask, "controlTask", 4096, NULL, 20, NULL, 1);

    logPrintf("Control loop: 1 kHz (Core 1) | UI+Net: Core 0\n");
}

void loop() {
    /* All work runs in dedicated FreeRTOS tasks; keep the Arduino loop idle. */
    vTaskDelay(pdMS_TO_TICKS(1000));
}
