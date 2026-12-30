#pragma once

#include <math.h>
#include <stdio.h>

#include "device/motor.h"


// One gimbal axis: its motor and the state of its field
struct Axis {
  struct FIT1034 *motor;
  float theta_offset;  // Electrical angle at sensor zero, radians, set by control_init()
  bool ready;          // true: calibrated, theta_offset is valid and the axis may be driven
};

struct Control {
  struct Axis yaw, pitch, roll;
};

#define CAL_AMP 0.3f        // Field strength while aligning the rotor, 0..1
#define CAL_RAMP_MS 400U    // Field grows 0 -> CAL_AMP over this time, so the rotor eases into place
#define CAL_STEP_MS 10U     // Update period of the alignment ramp
#define CAL_HOLD_MS 1000U   // Time at full CAL_AMP for the rotor to settle
#define SENSOR_DIR 1.0f    // +1 if the sensor angle rises when theta_e rises, else -1

// Wrap an angle to 0..2*pi
static inline float angle_wrap(float theta) {
  theta = fmodf(theta, 2 * (float) M_PI);
  if (theta < 0.0f) theta += 2 * (float) M_PI;
  return theta;
}

// Signed shortest difference a - b, wrapped to -pi..pi. Use it for control errors,
// so crossing 0/2*pi does not make the error jump by a full turn.
static inline float angle_diff(float a, float b) {
  float d = angle_wrap(a - b);  // 0..2*pi
  if (d > (float) M_PI) d -= 2 * (float) M_PI;
  return d;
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

// Calibrate each axis: find theta_offset, the electrical angle at sensor zero.
// 1. Ramp a fixed field at theta_e = 0 up to CAL_AMP, hold it, and read each sensor:
//    theta_offset = -dir * pole_pairs * theta_m0.
// 2. Keep the field on, so the rotor does not sag, until the caller's control loop takes over.
// An axis with no motor or sensor is never driven (or is just released if it fails later)
// and is not ready. Returns the number of axes that are ready.
// delay_ms() and log() must not rely on this code.
static inline int control_init(struct Control *c, void (*delay_ms)(uint32_t),
                               void (*log)(const char *)) {
  struct Axis *ax[3] = {&c->yaw, &c->pitch, &c->roll};
  bool ok[3];
  char msg[96];
  log("cal: probing sensors\r\n");
  // Do not energize an axis without a motor or a readable sensor
  for (int i = 0; i < 3; i++)
    ok[i] = ax[i]->motor && ax[i]->motor->sensor && sensor_theta_m(ax[i]->motor->sensor) >= 0.0f;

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
    ax[i]->ready = true;
    n++;
  }
  snprintf(msg, sizeof(msg), "cal: offsets yaw %.3f, pitch %.3f, roll %.3f rad\r\n",
           (double) c->yaw.theta_offset, (double) c->pitch.theta_offset, (double) c->roll.theta_offset);
  log(msg);
  return n;
}
