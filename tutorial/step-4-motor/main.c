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

#define PWM_FREQ 20000

static volatile uint32_t s_ticks; // Milliseconds since systick_init()
static struct AS5600 sensor_yaw = {I2C1, PIN('B', 8), PIN('B', 9), 4};
static struct AS5600 sensor_pitch = {I2C2, PIN('A', 9), PIN('A', 8), 4};
static struct AS5600 sensor_roll = {I2C3, PIN('C', 8), PIN('C', 9), 8};
static struct FIT1034 motor_yaw = {&sensor_yaw, TIM2, PWM_FREQ, PIN('A', 0), PIN('A', 1), PIN('B', 10), PIN('A', 10), 1, 0};
static struct FIT1034 motor_pitch = {&sensor_pitch, TIM3, PWM_FREQ, PIN('A', 6), PIN('A', 7), PIN('B', 0), PIN('B', 5), 2, 0};
static struct FIT1034 motor_roll = {&sensor_roll, TIM1, PWM_FREQ, PIN('C', 0), PIN('C', 1), PIN('C', 2), PIN('C', 7), 2, 0};
static struct Control s_control = {.yaw.motor = &motor_yaw, .pitch.motor = &motor_pitch, .roll.motor = &motor_roll};

// Called by the CPU every 1 ms, see the vector table below
static void systick_handler(void) {
  s_ticks++;
  open_loop_spin(&s_control);  // Spins only the axes with spin set
}

// Sleep for ms milliseconds. Needs systick_init() to have run.
static void wait_ms(uint32_t ms) {
  uint32_t start = s_ticks;
  while ((uint32_t) (s_ticks - start) < ms) asm("wfi");
}

static void log_msg(const char *s) {
  lpuart_write_buf(LPUART, s, strlen(s));
}

// Ring buffer: the LPUART interrupt adds bytes at head, main takes from tail
#define RX_SIZE 64U  // Must be a power of 2
static volatile char s_rx_buf[RX_SIZE];
static volatile uint32_t s_rx_head;  // Bytes added, only the interrupt writes it
static volatile uint32_t s_rx_tail;  // Bytes taken, only main writes it

// Called by the CPU when bytes arrive, see the vector table below
static void lpuart_handler(void) {
  while (lpuart_read_ready(LPUART)) {
    char c = (char) lpuart_read_byte(LPUART);
    if (s_rx_head - s_rx_tail < RX_SIZE) {  // Drop the byte if the buffer is full
      s_rx_buf[s_rx_head % RX_SIZE] = c;
      s_rx_head++;
    }
  }
  LPUART->ICR = BIT(3);  // Clear overrun error, or it would interrupt forever
}


int main(void) {
  lpuart_init(LPUART, 115200);
  nvic_enable_irq(LPUART_IRQ);

  FIT1034_init(&motor_yaw);
  FIT1034_init(&motor_pitch);
  FIT1034_init(&motor_roll);

  uint32_t delay_ms = 500;
  uint32_t elapsed_ms = 0;

  systick_init(CPU_FREQ / 1000U);  // Interrupt every 1 ms

  // Align the rotors (field ramps up) to learn theta_offset, then ramp the spin up from there.
  // An axis with no readable sensor is not driven and does not spin.
  if (control_init(&s_control, wait_ms, log_msg) < 3) {
    char msg[80];
    snprintf(msg, sizeof(msg), "spin: yaw %d, pitch %d, roll %d (0 = sensor read failed)\r\n",
             s_control.yaw.spin, s_control.pitch.spin, s_control.roll.spin);
    lpuart_write_buf(LPUART, msg, strlen(msg));
  }

  uint32_t last_tick = s_ticks;    // Last millisecond we have handled
  
  for (;;) {    
    if (s_ticks == last_tick) {  // The rest runs once per ms
      asm("wfi");                // Nothing to do: sleep until an interrupt
      continue;
    }
    last_tick++;

    if (++elapsed_ms >= delay_ms) {
      elapsed_ms = 0;
      char message[64];

      double degree_yaw = AS5600_read(&sensor_yaw);
      double degree_pitch = AS5600_read(&sensor_pitch);
      double degree_roll = AS5600_read(&sensor_roll);

      snprintf(message, sizeof(message), "yaw: %.2f, pitch: %.2f, roll: %.2f\r\n", degree_yaw, degree_pitch, degree_roll);
      lpuart_write_buf(LPUART, message, strlen(message));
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
    [16 + LPUART_IRQ] = lpuart_handler    // See RM0440 14.3: 0x1AC / 4 = 107
  };  
