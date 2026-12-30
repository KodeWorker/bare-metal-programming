// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

#include "hal/hal.h"
#include "device/sensor.h"
#include "device/motor.h"
#include "device/control.h"
#include "device/pid.h"

#define PWM_FREQ 20000
#define CTRL_DT 0.001f    // Control period in seconds, one pass per SysTick
#define CTRL_MAX 0.3f     // Largest torque command, 0..1 of the supply voltage

static volatile uint32_t s_ticks; // Milliseconds since systick_init()
static struct AS5600 sensor_yaw = {I2C1, PIN('B', 8), PIN('B', 9), 4};
static struct FIT1034 motor_yaw = {&sensor_yaw, TIM2, PWM_FREQ, PIN('A', 0), PIN('A', 1), PIN('B', 10), PIN('A', 10), 1, 0};
static struct MPU6500 imu = {.I2C = I2C1, .SCL = PIN('B', 8), .SDA = PIN('B', 9), .AF = 4, .addr = 0x68};  // Shares the yaw sensor's bus
static __attribute__((unused)) struct Control s_control = {.yaw.motor = &motor_yaw};

// Yaw position loop. Gains are a starting guess, not tuned: PD, Ki = 0 until it behaves.
static __attribute__((unused)) struct PID_controller pid_yaw = {.Kp = 1.0f, .Ki = 0.0f, .Kd = 0.02f,
                                        .d_tau = 0.01f,  // 10 ms filter on the derivative
                                        .out_min = -CTRL_MAX, .out_max = CTRL_MAX};
static __attribute__((unused)) float target_yaw;     // Setpoint, mechanical radians

// One pass of the position loop for any axis, target in mechanical radians.
// Torque command = amplitude and sign of a voltage vector held 90 electrical degrees
// ahead of (or behind) the rotor.
static __attribute__((unused)) void angle_control_step(struct Axis *axis, struct PID_controller *controller, float target_rad) {
  if (!axis->ready) return;
  float theta_m = sensor_theta_m(axis->motor->sensor);
  if (theta_m < 0.0f) {  // I2C read failed: release the motor rather than drive blind
    FIT1034_set_voltage(axis->motor, 0.0f, 0.0f);
    return;
  }
  float cmd = PID_controller_update(controller, angle_diff(target_rad, theta_m), CTRL_DT);
  float theta_e = theta_e_from_m(theta_m, axis->theta_offset);
  theta_e += (cmd * SENSOR_DIR >= 0.0f) ? (float) M_PI_2 : -(float) M_PI_2;
  FIT1034_set_voltage(axis->motor, theta_e, fabsf(cmd));
}

// Called by the CPU every 1 ms, see the vector table below
static void systick_handler(void) {
  s_ticks++;
}

// Sleep for ms milliseconds. Needs systick_init() to have run.
static void wait_ms(uint32_t ms) {
  uint32_t start = s_ticks;
  while ((uint32_t) (s_ticks - start) < ms) asm("wfi");
}

static void log_msg(const char *s) {
  lpuart_write_buf(LPUART, s, strlen(s));
}

int main(void) {
  lpuart_init(LPUART, 115200);

  FIT1034_init(&motor_yaw);

  uint32_t delay_ms = 500;
  uint32_t elapsed_ms = 0;

  systick_init(CPU_FREQ / 1000U);  // Interrupt every 1 ms

  // Align the rotors (field ramps up) to learn theta_offset. An axis with no readable sensor is not driven.
  if (control_init(&s_control, wait_ms, log_msg) < 1) {  // Only yaw is wired up
    log_msg("yaw: sensor read failed, not driven\r\n");
  }

  // Before the motors are aligned, so nothing moves or vibrates the IMU
  wait_ms(100);  // IMU start-up time
  bool imu_ok = MPU6500_init(&imu);
  if (!imu_ok) {
    log_msg("imu: init failed\r\n");
  } else {
    log_msg("imu: calibrating gyro, keep still\r\n");
    if (!MPU6500_calibrate(&imu, wait_ms)) log_msg("imu: calibration failed, gyro bias not removed\r\n");
  }

  uint32_t last_tick = s_ticks;    // Last millisecond we have handled

  for (;;) {    
    if (s_ticks == last_tick) {  // The rest runs once per ms
      asm("wfi");                // Nothing to do: sleep until an interrupt
      continue;
    }
    last_tick++;

    if (s_control.yaw.ready) angle_control_step(&s_control.yaw, &pid_yaw, target_yaw);

    if (++elapsed_ms >= delay_ms) {
      elapsed_ms = 0;
      char message[64];

      double degree_yaw = AS5600_read(&sensor_yaw);

      snprintf(message, sizeof(message), "yaw: %.2f\r\n", degree_yaw);
      lpuart_write_buf(LPUART, message, strlen(message));

      struct MPU6500_data d;
      if (imu_ok && MPU6500_read(&imu, &d)) {
        char line[128];
        snprintf(line, sizeof(line), "imu: acc %.2f %.2f %.2f g, gyro %.1f %.1f %.1f dps, %.1f C\r\n",
                 (double) d.ax, (double) d.ay, (double) d.az,
                 (double) d.gx, (double) d.gy, (double) d.gz, (double) d.temp);
        log_msg(line);
      } else if (imu_ok) {
        log_msg("imu: read failed\r\n");
      }
    }
  }
  return 0;
}

// Startup code
__attribute__((naked, noreturn)) void _reset(void) {          //naked=don't generate prologue/epilogue  //noreturn=it will never exit
  // memset .bss to zero, and copy .data section to RAM region
  extern long _sbss, _ebss, _sdata, _edata, _sidata;          //linker symbols declared in the .ld file
  for (long *dst = &_sbss; dst < &_ebss; dst++) *dst = 0;
  for (long *dst = &_sdata, *src = &_sidata; dst < &_edata;) *dst++ = *src++;

  fpu_enable();       // Before main(): FPU instructions fault until this
  main();             // Call main()
  for (;;) (void) 0;  // Infinite loop in the case if main() returns
}

extern void _estack(void);  // Defined in link.ld

// 16 standard and 102 STM32-specific handlers
__attribute__((section(".vectors"))) void (*const tab[16 + 102])(void) = { // defines the interrupt vector table and dumps it into .vectors via the linker script
    _estack, _reset,
    [15] = systick_handler,               // See PM0214 2.3.4 & RM0440 14.3: 0x3C /4 = 15
  };  
