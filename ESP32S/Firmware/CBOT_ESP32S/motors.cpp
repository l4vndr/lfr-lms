#include "motors.h"

#include "pwm.h"
#include "util.h"

void motorInit(void) {
    pinMode(PIN_AIN1, OUTPUT);
    pinMode(PIN_AIN2, OUTPUT);
    pinMode(PIN_BIN1, OUTPUT);
    pinMode(PIN_BIN2, OUTPUT);
    pinMode(PIN_STBY, OUTPUT);
    digitalWrite(PIN_AIN1, LOW);
    digitalWrite(PIN_AIN2, LOW);
    digitalWrite(PIN_BIN1, LOW);
    digitalWrite(PIN_BIN2, LOW);
    digitalWrite(PIN_STBY, HIGH);   /* enable TB6612FNG */

    pwmAttach(PIN_PWMA, MOTOR_LEFT_CH, MOTOR_PWM_FREQ, MOTOR_PWM_BITS);
    pwmAttach(PIN_PWMB, MOTOR_RIGHT_CH, MOTOR_PWM_FREQ, MOTOR_PWM_BITS);
    pwmWrite(PIN_PWMA, MOTOR_LEFT_CH, 0);
    pwmWrite(PIN_PWMB, MOTOR_RIGHT_CH, 0);
}

void motorLeft(int s) {
    s = clampInt(s, -255, 255);
    if (s < 0) {
        digitalWrite(PIN_AIN1, HIGH);
        digitalWrite(PIN_AIN2, LOW);
        pwmWrite(PIN_PWMA, MOTOR_LEFT_CH, (uint32_t)(-s));
    } else if (s > 0) {
        digitalWrite(PIN_AIN1, LOW);
        digitalWrite(PIN_AIN2, HIGH);
        pwmWrite(PIN_PWMA, MOTOR_LEFT_CH, (uint32_t)s);
    } else {
        pwmWrite(PIN_PWMA, MOTOR_LEFT_CH, 0);
    }
}

void motorRight(int s) {
    s = clampInt(s, -255, 255);
    if (s < 0) {
        digitalWrite(PIN_BIN1, HIGH);
        digitalWrite(PIN_BIN2, LOW);
        pwmWrite(PIN_PWMB, MOTOR_RIGHT_CH, (uint32_t)(-s));
    } else if (s > 0) {
        digitalWrite(PIN_BIN1, LOW);
        digitalWrite(PIN_BIN2, HIGH);
        pwmWrite(PIN_PWMB, MOTOR_RIGHT_CH, (uint32_t)s);
    } else {
        pwmWrite(PIN_PWMB, MOTOR_RIGHT_CH, 0);
    }
}

void motorStop(void) {
    motorLeft(0);
    motorRight(0);
}
