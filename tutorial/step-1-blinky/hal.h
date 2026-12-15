// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#pragma once

#include <inttypes.h>
#include <stdbool.h>

#define BIT(x) (1UL << (x))
#define PIN(bank, num) ((((bank) - 'A') << 8) | (num))
#define PINNO(pin) (pin & 255)
#define PINBANK(pin) (pin >> 8)

// Register allocation in Table 51 ,see RM0440
struct rcc {
  volatile uint32_t CR, ICSCR, CFGR, PLLCFGR, RESERVED0[2], CIER, CIFR, CICR,
      RESERVED1, AHB1RSTR, AHB2RSTR, AHB3RSTR, RESERVED2, APB1RSTR1, APB1RSTR2,
      APB2RSTR, RESERVED3, AHB1ENR, AHB2ENR, AHB3ENR, RESERVED4, APB1ENR1,
      APB1ENR2, APB2ENR, RESERVED5, AHB1SMENR, AHB2SMENR, AHB3SMENR, RESERVED6,
      APB1SMENR1, APB1SMENR2, APB2SMENR, RESERVED7, CCIPR, RESERVED8, BDCR, CSR,
      CRRCR, CCIPR2;
};
#define RCC ((struct rcc *) 0x40021000) // base address on RCC

struct gpio {
  volatile uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2];
};
#define GPIO(bank) ((struct gpio *) (0x48000000 + 0x400 * (bank)))  // base address on GPIO

// Enum values are per datasheet: 0, 1, 2, 3
enum { GPIO_MODE_INPUT, GPIO_MODE_OUTPUT, GPIO_MODE_AF, GPIO_MODE_ANALOG };

static inline void gpio_set_mode(uint16_t pin, uint8_t mode) {
  struct gpio *gpio = GPIO(PINBANK(pin));  // GPIO bank
  int n = PINNO(pin);                      // Pin number
  RCC->AHB2ENR |= BIT(PINBANK(pin));       // Enable this bank's clock
  (void) RCC->AHB2ENR;                     // Wait for the clock to become active
  gpio->MODER &= ~(3U << (n * 2));         // Clear existing setting
  gpio->MODER |= (mode & 3U) << (n * 2);   // Set new mode
}

static inline void gpio_write(uint16_t pin, bool val) {
  struct gpio *gpio = GPIO(PINBANK(pin));
  gpio->BSRR = (1U << PINNO(pin)) << (val ? 0 : 16);
}

static inline bool gpio_read(uint16_t pin) {
  struct gpio *gpio = GPIO(PINBANK(pin));
  return (gpio->IDR & (1U << PINNO(pin))) != 0;  // true if the pin is high
}

// SysTick: 24-bit down-counter built into the Cortex-M4 core, see PM0214
struct systick {
  volatile uint32_t CTRL, LOAD, VAL, CALIB;
};
#define SYSTICK ((struct systick *) 0xE000E010)

#define CPU_FREQ 16000000U  // HSI16, the default clock after reset

// Busy-wait for the given number of milliseconds
static inline void delay(uint32_t ms) {
  SYSTICK->LOAD = CPU_FREQ / 1000U - 1U;  // Count 1 ms worth of CPU cycles
  SYSTICK->VAL = 0;                       // Restart count, clear COUNTFLAG
  SYSTICK->CTRL = BIT(0) | BIT(2);        // Enable, use CPU clock, no interrupt
  while (ms > 0) {
    if (SYSTICK->CTRL & BIT(16)) ms--;    // COUNTFLAG: 1 ms passed, read clears
  }
  SYSTICK->CTRL = 0;                      // Stop the timer
}
