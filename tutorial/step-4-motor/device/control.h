#pragma once

#include <math.h>

#include "device/motor.h"

#define SPIN_AMP 0.2f    // 0..1 of the supply voltage, keep it low at first
#define SPIN_STEP 0.02f  // Radians per ms: 20 rad/s electrical, 7 pole pairs

// One gimbal axis: its motor and the state of its field
struct Axis {
  struct FIT1034 *motor;
  float theta_e;       // Electrical angle of the voltage vector, radians
  float theta_offset;  // Electrical angle at sensor zero, radians, set by control_init()
  volatile bool spin;  // true: SysTick runs open_loop_spin() for this axis
};

struct Control {
  struct Axis yaw, pitch, roll;
};

#define CAL_AMP 0.3f       // Field strength while aligning the rotor, 0..1
#define CAL_HOLD_MS 1000U  // Time for the rotor to snap to the field and settle
#define SEED_SETTLE_MS 50U
#define SENSOR_DIR 1.0f    // +1 if the sensor angle rises when theta_e rises, else -1

// Wrap an angle to 0..2*pi
static inline float angle_wrap(float theta) {
  theta = fmodf(theta, 2 * (float) M_PI);
  if (theta < 0.0f) theta += 2 * (float) M_PI;
  return theta;
}

// Mechanical angle from the sensor in radians, or -1.0f if the I2C read failed
static inline float sensor_theta_m(struct AS5600 *s) {
  double deg = AS5600_read(s);
  if (deg < 0.0) return -1.0f;
  return (float) (deg * M_PI / 180.0);
}

// theta_e = dir * pole_pairs * theta_m + offset
static inline float theta_e_from_m(float theta_m, float offset) {
  return angle_wrap(SENSOR_DIR * (float) FIT1034_pole_pairs * theta_m + offset);
}

// Start the spin, per axis, from where each rotor is now. Call it with spin off.
// 1. Align every connected rotor with a fixed field at theta_e = 0 and read its sensor:
//    theta_offset = -dir * pole_pairs * theta_m0.
// 2. Release the field, wait, read again and seed theta_e = f(theta_m, theta_offset).
// An axis whose sensor cannot be read is never driven (or is just released if it fails later)
// and does not spin. Returns the number of axes spinning.
// delay_ms() must not rely on this code.
static inline int control_init(struct Control *c, void (*delay_ms)(uint32_t)) {
  struct Axis *ax[3] = {&c->yaw, &c->pitch, &c->roll};
  bool ok[3];
  for (int i = 0; i < 3; i++) {  // Probe first: do not energize an axis without a sensor
    ok[i] = sensor_theta_m(ax[i]->motor->sensor) >= 0.0f;
    if (ok[i]) FIT1034_set_voltage(ax[i]->motor, 0.0f, CAL_AMP);
  }
  delay_ms(CAL_HOLD_MS);
  for (int i = 0; i < 3; i++) {
    if (!ok[i]) continue;
    float theta_m = sensor_theta_m(ax[i]->motor->sensor);
    FIT1034_set_voltage(ax[i]->motor, 0.0f, 0.0f);
    ok[i] = theta_m >= 0.0f;
    if (ok[i]) ax[i]->theta_offset = angle_wrap(-theta_e_from_m(theta_m, 0.0f));
  }
  delay_ms(SEED_SETTLE_MS);  // Rotors may have moved when the field was released
  int n = 0;
  for (int i = 0; i < 3; i++) {
    if (!ok[i]) continue;
    float theta_m = sensor_theta_m(ax[i]->motor->sensor);
    if (theta_m < 0.0f) continue;
    ax[i]->theta_e = theta_e_from_m(theta_m, ax[i]->theta_offset);  // Before the flag: the ISR reads it
    ax[i]->spin = true;
    n++;
  }
  return n;
}

// Advance an angle by step and wrap it to 0..2*pi
static inline float angle_advance(float theta, float step) {
  theta += step;
  if (theta >= 2 * (float) M_PI) theta -= 2 * (float) M_PI;
  return theta;
}

// Call every 1 ms from the SysTick handler. Keep it short: it runs in interrupt context.
// Open-loop spin: turn the voltage vector of each axis a little every ms.
// The motor will switch to theta_e at the first step.
static inline void open_loop_spin(struct Control *c) {
  struct Axis *ax[3] = {&c->yaw, &c->pitch, &c->roll};
  for (int i = 0; i < 3; i++) {
    if (!ax[i]->spin) continue;
    ax[i]->theta_e = angle_advance(ax[i]->theta_e, SPIN_STEP);
    FIT1034_set_voltage(ax[i]->motor, ax[i]->theta_e, SPIN_AMP);
  }
}
