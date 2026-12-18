#ifndef PID_H
#define PID_H

typedef struct
{
    float kp;
    float ki;
    float kd;

    int prev;
    int I;

} pid_t;

int pid_update(pid_t *pid, int error);

#endif
