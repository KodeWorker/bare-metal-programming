#pragma once

#include <stdbool.h>

struct PID_controller {
  float Kp, Ki, Kd;
  float out_min, out_max;  // Output clamp, also bounds the integral
  float integral;          // Running sum of error * dt
  float prev_error;
  float d_tau;             // Derivative low-pass time constant in seconds, 0 = no filter
  float rate_f;            // Filtered error rate
  bool  primed;            // false until the first update, avoids a derivative kick
};

// error in the same units as the setpoint, dt in seconds (> 0)
static inline float PID_controller_update(struct PID_controller *c, float error, float dt) {
  if (dt <= 0.0f) return 0.0f;

  c->integral += error * dt;
  if (c->Ki != 0.0f) {  // Clamp the integral term, not the raw sum
    float lim_hi = c->out_max / c->Ki, lim_lo = c->out_min / c->Ki;
    if (lim_lo > lim_hi) { float t = lim_lo; lim_lo = lim_hi; lim_hi = t; }  // Ki < 0
    if (c->integral > lim_hi) c->integral = lim_hi;
    if (c->integral < lim_lo) c->integral = lim_lo;
  }

  float rate = c->primed ? (error - c->prev_error) / dt : 0.0f;
  c->rate_f += (dt / (c->d_tau + dt)) * (rate - c->rate_f);  // d_tau = 0 gives gain 1: no filtering
  rate = c->rate_f;
  c->prev_error = error;
  c->primed = true;

  float cmd = c->Kp * error + c->Ki * c->integral + c->Kd * rate;
  if (cmd > c->out_max) cmd = c->out_max;
  if (cmd < c->out_min) cmd = c->out_min;
  return cmd;
}
