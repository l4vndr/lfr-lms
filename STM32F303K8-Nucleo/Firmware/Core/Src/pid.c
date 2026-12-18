#include "pid.h"

#define PID_I_LIMIT 3000
#define PID_OUT_LIMIT 510

int pid_update(pid_t *pid, int error) {
  float P;
  float I;
  float D;

  // Proportional
  P = error;

  // Integral with anti-windup
  pid->I += error;

  if (pid->I > PID_I_LIMIT)
    pid->I = PID_I_LIMIT;
  if (pid->I < -PID_I_LIMIT)
    pid->I = -PID_I_LIMIT;

  I = pid->I;

  // Derivative
  D = error - pid->prev;
  pid->prev = error;

  float output = pid->kp * P + pid->ki * I + pid->kd * D;

  // Output clamp
  if (output > PID_OUT_LIMIT)
    output = PID_OUT_LIMIT;
  if (output < -PID_OUT_LIMIT)
    output = -PID_OUT_LIMIT;

  return (int)output;
}
