#pragma once

#include <math.h>

#include "device/motor.h"

#define SPIN_AMP 0.2f    // 0..1 of the supply voltage, keep it low at first
#define SPIN_STEP 0.02f  // Radians per ms: 20 rad/s electrical, 7 pole pairs

struct Control {
  struct FIT1034 *yaw, *pitch, *roll;
  // Electrical angle of the voltage vector per axis, radians
  struct { float yaw, pitch, roll; } theta_e;
  // Electrical angle at sensor zero per axis, radians, set by control_calibrate()
  struct { float yaw, pitch, roll; } theta_offset;
  volatile bool spin;  // true: SysTick runs open_loop_spin()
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

// Align every rotor with a fixed field at theta_e = 0, read the sensors, and
// store theta_offset = -dir * pole_pairs * theta_m0. Returns false if any read failed.
// Call it with spin off. delay_ms() must not rely on this code.
static inline bool control_calibrate(struct Control *c, void (*delay_ms)(uint32_t)) {
  FIT1034_set_voltage(c->yaw, 0.0f, CAL_AMP);
  FIT1034_set_voltage(c->pitch, 0.0f, CAL_AMP);
  FIT1034_set_voltage(c->roll, 0.0f, CAL_AMP);
  delay_ms(CAL_HOLD_MS);
  float y = sensor_theta_m(c->yaw->sensor);
  float p = sensor_theta_m(c->pitch->sensor);
  float r = sensor_theta_m(c->roll->sensor);
  FIT1034_set_voltage(c->yaw, 0.0f, 0.0f);
  FIT1034_set_voltage(c->pitch, 0.0f, 0.0f);
  FIT1034_set_voltage(c->roll, 0.0f, 0.0f);
  if (y < 0.0f || p < 0.0f || r < 0.0f) return false;
  c->theta_offset.yaw = angle_wrap(-theta_e_from_m(y, 0.0f));
  c->theta_offset.pitch = angle_wrap(-theta_e_from_m(p, 0.0f));
  c->theta_offset.roll = angle_wrap(-theta_e_from_m(r, 0.0f));
  return true;
}

// Start the spin from where each rotor is now: theta_e = f(theta_m, theta_offset).
// Returns false if any read failed (theta_e is then left unchanged).
static inline bool control_seed(struct Control *c, void (*delay_ms)(uint32_t)) {
  delay_ms(SEED_SETTLE_MS);  // Rotor may have moved when the field was released
  float y = sensor_theta_m(c->yaw->sensor);
  float p = sensor_theta_m(c->pitch->sensor);
  float r = sensor_theta_m(c->roll->sensor);
  if (y < 0.0f || p < 0.0f || r < 0.0f) return false;
  c->theta_e.yaw = theta_e_from_m(y, c->theta_offset.yaw);
  c->theta_e.pitch = theta_e_from_m(p, c->theta_offset.pitch);
  c->theta_e.roll = theta_e_from_m(r, c->theta_offset.roll);
  return true;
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
  c->theta_e.yaw = angle_advance(c->theta_e.yaw, SPIN_STEP);
  c->theta_e.pitch = angle_advance(c->theta_e.pitch, SPIN_STEP);
  c->theta_e.roll = angle_advance(c->theta_e.roll, SPIN_STEP);
  FIT1034_set_voltage(c->yaw, c->theta_e.yaw, SPIN_AMP);
  FIT1034_set_voltage(c->pitch, c->theta_e.pitch, SPIN_AMP);
  FIT1034_set_voltage(c->roll, c->theta_e.roll, SPIN_AMP);
}
