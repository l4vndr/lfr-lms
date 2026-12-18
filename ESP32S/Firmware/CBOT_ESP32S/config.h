#pragma once

/* ========================================================================== */
/* USER CONFIGURATION                                                         */
/* ========================================================================== */

/* Wi-Fi station credentials. Leave WIFI_SSID empty to start the robot as a
 * SoftAP instead (connect to WIFI_AP_SSID / WIFI_AP_PASS, then browse to
 * http://192.168.4.1/). */
#define WIFI_SSID            ""
#define WIFI_PASS            ""
#define WIFI_AP_SSID         "CBOT-ESP32"
#define WIFI_AP_PASS         "cbot1234"

/* -------------------------------------------------------------------------- */
/* ESP32-S3 pin map (all pins available on ESP32-S3 SuperMini, incl. back pads) */
/* -------------------------------------------------------------------------- */
#define PIN_IR_S0            4
#define PIN_IR_S1            5
#define PIN_IR_S2            6
#define PIN_IR_S3            7
#define PIN_IR_ADC           1      /* ADC1_CH0 - safe while Wi-Fi is on */

#define PIN_I2C_SDA          8      /* OLED + MPU6050 shared I2C */
#define PIN_I2C_SCL          9

#define PIN_PWMA             10     /* TB6612FNG Motor A (left) */
#define PIN_AIN1             11
#define PIN_AIN2             12
#define PIN_PWMB             13     /* TB6612FNG Motor B (right) */
#define PIN_BIN1             14
#define PIN_BIN2             21
#define PIN_STBY             38

#define PIN_BTN1             39     /* active-low, internal pull-up */
#define PIN_BTN2             40
#define PIN_LED              41     /* external green status LED */
#define PIN_BUZZER           42     /* passive buzzer */

#define OLED_I2C_ADDR        0x3C
#define OLED_WIDTH           128
#define OLED_HEIGHT          64
#define OLED_CHUNK_BYTES     16     /* small chunks keep the shared I2C bus free */

/* Set to -1 to flip Z yaw-rate sign if the MPU6050 is mounted upside down. */
#define GYRO_Z_SIGN          1.0f

/* -------------------------------------------------------------------------- */
/* Control / PID tuning defaults                                              */
/* -------------------------------------------------------------------------- */
#define CONTROL_TICK_HZ              1000U
#define CONTROL_TICK_US              1000U

#define SENSOR_COUNT                 16U
#define SENSOR_POSITION_MIN          0
#define SENSOR_POSITION_CENTER       7500
#define SENSOR_POSITION_MAX          15000
#define SENSOR_CALIBRATION_MS        3000U
#define SENSOR_POS_HISTORY_LEN       100U
#define SENSOR_MUX_SETTLE_US         8U

/* 0: line is brighter (higher raw ADC) than background. 1: inverted. */
#ifndef SENSOR_LINE_INVERTED
#define SENSOR_LINE_INVERTED         0
#endif

#define CALIBRATION_SPIN_SPEED       100

#define LFR_KP_DEFAULT               0.05f
#define LFR_KI_DEFAULT               0.0f
#define LFR_KD_DEFAULT               2.4f
#define LFR_SPEED_DEFAULT            150

#define MAZE_START_SPEED             30
#define MAZE_LINE_SPEED              120
#define MAZE_KP_DEFAULT              0.06f
#define MAZE_KI_DEFAULT              0.0f
#define MAZE_KD_DEFAULT              1.0f
#define MAZE_RAMP_INTERVAL_TICKS     2U

/* Gyro-damped D term defaults (tunable live from the web dashboard). */
#define GYRO_BLEND_DEFAULT           0.60f  /* 0 = pure IR D, 1 = pure gyro D */
#define GYRO_SCALE_DEFAULT           0.30f  /* error-units/ms per deg/s */

#define PID_I_LIMIT                  3000.0f
#define PID_OUT_LIMIT                510.0f

/* -------------------------------------------------------------------------- */
/* LMS maze constants                                                        */
/* -------------------------------------------------------------------------- */
#define MAZE_MAX_PATH_LENGTH         120U
#define MAZE_TURN_SPEED              100
#define MAZE_INCH_SPEED              80
#define MAZE_TURN_TIMEOUT_MS         3000U
#define MAZE_BLIND_SPIN_MS           120U
#define MAZE_TURN_SETTLE_MS          50U
#define MAZE_JUNCTION_COOLDOWN_MS    300U
#define MAZE_DEAD_END_CONFIRM_MS     120U
#define MAZE_END_PROBE_MS            80U
#define MAZE_END_SETTLE_MS           20U
#define MAZE_END_AVG_DIFF            70
#define MAZE_END_MAX_MASK_CHANGES    2U
#define MAZE_END_MIN_ACTIVE_SENSORS  10U

#define MAZE_CENTER_LEFT             7U
#define MAZE_CENTER_RIGHT            8U
#define MAZE_LEFT_START              0U
#define MAZE_LEFT_END                3U
#define MAZE_STRAIGHT_START          4U
#define MAZE_STRAIGHT_END            11U
#define MAZE_RIGHT_START             12U
#define MAZE_RIGHT_END               15U

/* -------------------------------------------------------------------------- */
/* Buttons                                                                   */
/* -------------------------------------------------------------------------- */
#define BTN_EVT_BTN1_PRESS           0x01U
#define BTN_EVT_BTN1_RELEASE         0x02U
#define BTN_EVT_BTN2_PRESS           0x04U
#define BTN_EVT_BTN2_RELEASE         0x08U
#define BTN_EVT_BTN1_REPEAT          0x10U
#define BTN_EVT_BTN2_REPEAT          0x20U
#define BTN_DEBOUNCE_MS              20U
#define BTN_REPEAT_DELAY_MS          400U
#define BTN_REPEAT_RATE_MS           100U

/* -------------------------------------------------------------------------- */
/* PWM channels and timing (LEDC)                                             */
/* -------------------------------------------------------------------------- */
#define MOTOR_LEFT_CH    0
#define MOTOR_RIGHT_CH   1
#define BUZZER_CH        2
#define MOTOR_PWM_FREQ   20000U
#define MOTOR_PWM_BITS   8U
