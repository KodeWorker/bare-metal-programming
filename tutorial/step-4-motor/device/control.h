#pragma once

#include <math.h>
#include <stdio.h>

#include "device/motor.h"

#define SPIN_AMP 0.2f    // 0..1 of the supply voltage, keep it low at first
#define SPIN_STEP 0.02f  // Radians per ms: 20 rad/s electrical, 7 pole pairs

// One gimbal axis: its motor and the state of its field
struct Axis {
  struct FIT1034 *motor;
  float theta_e;       // Electrical angle of the voltage vector, radians
  float theta_offset;  // Electrical angle at sensor zero, radians, set by control_init()
  volatile bool spin;  // true: SysTick runs open_loop_spin() for this axis
  uint32_t ramp_ms;    // Spin-up progress 0..SPIN_RAMP_MS, only the SysTick ISR writes it
};

struct Control {
  struct Axis yaw, pitch, roll;
};

#define CAL_AMP 0.3f        // Field strength while aligning the rotor, 0..1
#define CAL_RAMP_MS 400U    // Field grows 0 -> CAL_AMP over this time, so the rotor eases into place
#define CAL_STEP_MS 10U     // Update period of the alignment ramp
#define CAL_HOLD_MS 1000U   // Time at full CAL_AMP for the rotor to settle
#define SPIN_RAMP_MS 1000U  // Spin speed and amplitude ramp up over this time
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
// 1. Ramp a fixed field at theta_e = 0 up to CAL_AMP, hold it, and read each sensor:
//    theta_offset = -dir * pole_pairs * theta_m0.
// 2. Keep the field on, so the rotor does not sag, and hand it to the spin ramp:
//    theta_e starts at 0 and amplitude at CAL_AMP, and open_loop_spin() ramps both.
// An axis whose sensor cannot be read is never driven (or is just released if it fails later)
// and does not spin. Returns the number of axes spinning.
// delay_ms() and log() must not rely on this code.
static inline int control_init(struct Control *c, void (*delay_ms)(uint32_t),
                               void (*log)(const char *)) {
  struct Axis *ax[3] = {&c->yaw, &c->pitch, &c->roll};
  bool ok[3];
  char msg[96];
  log("cal: probing sensors\r\n");
  for (int i = 0; i < 3; i++) ok[i] = sensor_theta_m(ax[i]->motor->sensor) >= 0.0f;  // Do not energize an axis without a sensor

  log("cal: aligning, field ramps up\r\n");
  for (uint32_t t = CAL_STEP_MS; t <= CAL_RAMP_MS; t += CAL_STEP_MS) {
    float amp = CAL_AMP * (float) t / (float) CAL_RAMP_MS;
    for (int i = 0; i < 3; i++)
      if (ok[i]) FIT1034_set_voltage(ax[i]->motor, 0.0f, amp);
    delay_ms(CAL_STEP_MS);
  }
  log("cal: holding\r\n");
  delay_ms(CAL_HOLD_MS);

  int n = 0;
  for (int i = 0; i < 3; i++) {
    if (!ok[i]) continue;
    float theta_m = sensor_theta_m(ax[i]->motor->sensor);
    if (theta_m < 0.0f) {  // Failed after the probe: release it
      FIT1034_set_voltage(ax[i]->motor, 0.0f, 0.0f);
      continue;
    }
    ax[i]->theta_offset = angle_wrap(-theta_e_from_m(theta_m, 0.0f));
    ax[i]->theta_e = 0.0f;  // The field is already at 0, continue from there
    ax[i]->ramp_ms = 0;
    ax[i]->spin = true;     // Last: the ISR reads the fields above
    n++;
  }
  snprintf(msg, sizeof(msg), "cal: offsets yaw %.3f, pitch %.3f, roll %.3f rad\r\n",
           (double) c->yaw.theta_offset, (double) c->pitch.theta_offset, (double) c->roll.theta_offset);
  log(msg);
  log("spin: ramping up\r\n");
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
// Speed and amplitude ramp linearly from 0 / CAL_AMP to SPIN_STEP / SPIN_AMP over SPIN_RAMP_MS.
static inline void open_loop_spin(struct Control *c) {
  struct Axis *ax[3] = {&c->yaw, &c->pitch, &c->roll};
  for (int i = 0; i < 3; i++) {
    if (!ax[i]->spin) continue;
    if (ax[i]->ramp_ms < SPIN_RAMP_MS) ax[i]->ramp_ms++;
    float k = (float) ax[i]->ramp_ms / (float) SPIN_RAMP_MS;  // 0..1
    ax[i]->theta_e = angle_advance(ax[i]->theta_e, SPIN_STEP * k);
    FIT1034_set_voltage(ax[i]->motor, ax[i]->theta_e, CAL_AMP + (SPIN_AMP - CAL_AMP) * k);
  }
}
