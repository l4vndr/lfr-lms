#include "pid.h"

void gyroPidReset(GyroPidState *s) {
    s->integral = 0.0f;
    s->prevError = 0.0f;
}

/*
 * Fused derivative:
 *   dIR   = error - prevError
 *   dGyro = -yawRate_dps * gyroScale     (error-units per tick)
 *   dUsed = (1 - blend) * dIR + blend * dGyro
 *   out   = Kp*error + Ki*integral + Kd*dUsed
 * Positive yaw rate is a left (CCW) turn, which opposes positive line error,
 * so the minus sign provides damping in both turn directions.
 */
int gyroPidUpdate(GyroPidState *s, const PidConfig *cfg, float error,
                  float yawRateDps, bool gyroValid) {
    float dIr = error - s->prevError;
    s->prevError = error;

    s->integral += error;
    if (s->integral > PID_I_LIMIT) s->integral = PID_I_LIMIT;
    if (s->integral < -PID_I_LIMIT) s->integral = -PID_I_LIMIT;

    float dInput = dIr;
    if (gyroValid) {
        float dGyro = -yawRateDps * cfg->gyroScale;
        dInput = (1.0f - cfg->gyroBlend) * dIr + cfg->gyroBlend * dGyro;
    }

    float output =
        cfg->kp * error + cfg->ki * s->integral + cfg->kd * dInput;
    if (output > PID_OUT_LIMIT) output = PID_OUT_LIMIT;
    if (output < -PID_OUT_LIMIT) output = -PID_OUT_LIMIT;
    return (int)output;
}
