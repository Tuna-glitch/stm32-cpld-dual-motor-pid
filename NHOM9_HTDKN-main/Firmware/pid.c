#include "pid.h"

static float pid_clamp(float val, float minVal, float maxVal) {
  if (val > maxVal) {
    return maxVal;
  }
  if (val < minVal) {
    return minVal;
  }
  return val;
}

void PID_Init(PID_Controller_t *pid, float kp, float ki, float kd, float outMin,
              float outMax) {
  if (!pid) {
    return;
  }
  pid->kp = kp;
  pid->ki = ki;
  pid->kd = kd;
  pid->outMin = outMin;
  pid->outMax = outMax;
  pid->dFilterTau = 0.05f; /* 50 ms derivative low-pass filter for coarse 44-CPR encoder */
  PID_Reset(pid);
}

void PID_SetGains(PID_Controller_t *pid, float kp, float ki, float kd) {
  if (!pid) {
    return;
  }
  pid->kp = kp;
  pid->ki = ki;
  pid->kd = kd;
}

void PID_Reset(PID_Controller_t *pid) {
  if (!pid) {
    return;
  }
  pid->integral = 0.0f;
  pid->prevMeas = 0.0f;
  pid->prevDeriv = 0.0f;
  pid->firstSample = true;
}

float PID_Compute(PID_Controller_t *pid, float setpoint, float measurement,
                  float dt) {
  if (!pid || dt <= 0.0f) {
    return 0.0f;
  }

  float error = setpoint - measurement;

  /* Proportional term */
  float pTerm = pid->kp * error;

  /* Derivative-on-measurement with 1st-order low-pass filter (avoids setpoint
   * kick) */
  float dTerm = 0.0f;
  if (pid->firstSample) {
    pid->prevMeas = measurement;
    pid->prevDeriv = 0.0f;
    pid->firstSample = false;
  } else {
    float rawDeriv = (measurement - pid->prevMeas) / dt;
    float alpha = dt / (pid->dFilterTau + dt);
    float filtDeriv = pid->prevDeriv + alpha * (rawDeriv - pid->prevDeriv);
    pid->prevDeriv = filtDeriv;
    pid->prevMeas = measurement;
    dTerm = -pid->kd * filtDeriv;
  }

  /* Candidate output before updating integrator */
  float preOut = pTerm + pid->integral + dTerm;

  /* Conditional integration anti-windup (clamping) */
  bool satHigh = (preOut >= pid->outMax) && (error > 0.0f);
  bool satLow = (preOut <= pid->outMin) && (error < 0.0f);
  if (!satHigh && !satLow) {
    pid->integral += pid->ki * error * dt;
    pid->integral = pid_clamp(pid->integral, pid->outMin, pid->outMax);
  }

  return pid_clamp(pTerm + pid->integral + dTerm, pid->outMin, pid->outMax);
}
