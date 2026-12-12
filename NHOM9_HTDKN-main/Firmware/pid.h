#ifndef _PID_H
#define _PID_H

#include <stdbool.h>

typedef struct {
    float kp;
    float ki;
    float kd;
    float outMin;
    float outMax;
    float integral;
    float prevMeas;
    float prevDeriv;
    float dFilterTau;
    bool  firstSample;
} PID_Controller_t;

void  PID_Init(PID_Controller_t *pid, float kp, float ki, float kd, float outMin, float outMax);
void  PID_SetGains(PID_Controller_t *pid, float kp, float ki, float kd);
void  PID_Reset(PID_Controller_t *pid);
float PID_Compute(PID_Controller_t *pid, float setpoint, float measurement, float dt);

#endif

