#pragma once
#include <inttypes.h>
#include <stdbool.h>

#define BIT(x) (1UL << (x))
#define PIN(bank, num) ((((bank) - 'A') << 8) | (num))
#define PINNO(pin) (pin & 255)
#define PINBANK(pin) (pin >> 8)

// Register allocation, see in Table 51, RM0440
struct rcc {
  volatile uint32_t CR, ICSCR, CFGR, PLLCFGR, RESERVED0[2], CIER, CIFR, CICR,
      RESERVED1, AHB1RSTR, AHB2RSTR, AHB3RSTR, RESERVED2, APB1RSTR1, APB1RSTR2,
      APB2RSTR, RESERVED3, AHB1ENR, AHB2ENR, AHB3ENR, RESERVED4, APB1ENR1,
      APB1ENR2, APB2ENR, RESERVED5, AHB1SMENR, AHB2SMENR, AHB3SMENR, RESERVED6,
      APB1SMENR1, APB1SMENR2, APB2SMENR, RESERVED7, CCIPR, RESERVED8, BDCR, CSR,
      CRRCR, CCIPR2;
};
#define RCC ((struct rcc *) 0x40021000) // base address on RCC, see Table 3, RM0440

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

// Select the pin's alternate function, see Table 13 in the datasheet (DS13122)
static inline void gpio_set_af(uint16_t pin, uint8_t af) {
  struct gpio *gpio = GPIO(PINBANK(pin));
  int n = PINNO(pin);
  gpio->AFR[n >> 3] &= ~(15U << ((n & 7) * 4));      // Clear existing function
  gpio->AFR[n >> 3] |= (af & 15U) << ((n & 7) * 4);  // Set new function
}

// Turn on the FPU, it is off after reset. See CPACR in PM0214
#define CPACR (*(volatile uint32_t *) 0xE000ED88)

static inline void fpu_enable(void) {
  CPACR |= 15U << 20;       // Full access to coprocessors 10 and 11 (the FPU)
  asm volatile("dsb; isb");  // Make sure it is on before the next instruction
}

// SysTick: 24-bit down-counter built into the Cortex-M4 core, see PM0214
struct systick {
  volatile uint32_t CTRL, LOAD, VAL, CALIB;
};
#define SYSTICK ((struct systick *) 0xE000E010)

#define CPU_FREQ 16000000U  // HSI16, the default clock after reset

// Raise the SysTick interrupt every given number of CPU cycles (max 2^24)
static inline void systick_init(uint32_t cycles) {
  SYSTICK->LOAD = cycles - 1U;                // Counts from LOAD down to 0
  SYSTICK->VAL = 0;                           // Restart count
  SYSTICK->CTRL = BIT(0) | BIT(1) | BIT(2);  // Enable, interrupt, CPU clock
}

// NVIC: interrupt controller in the Cortex-M4 core, see PM0214 4.3.11
#define NVIC_ISER ((volatile uint32_t *) 0xE000E100)

// Let a device interrupt through to the CPU. Numbers: RM0440, 14.3
static inline void nvic_enable_irq(uint32_t irq) {
  NVIC_ISER[irq / 32] = BIT(irq % 32);  // Writing 0 bits has no effect
}
