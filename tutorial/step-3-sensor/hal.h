// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#pragma once

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>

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

// Table 389, see p.1826 RM0440
struct lpuart {
  volatile uint32_t CR1, CR2, CR3, BRR, RESERVED[2], RQR, ISR, ICR, RDR, TDR, PRESC;
};

#define LPUART ((struct lpuart *) 0x40008000)
#define LPUART_IRQ 91  // LPUART1 interrupt number

static inline void lpuart_init(struct lpuart *uart, uint32_t baud) {
  uint16_t tx = PIN('A', 2);             // LPUART1_TX
  uint16_t rx = PIN('A', 3);             // LPUART1_RX

  RCC->APB1ENR2 |= BIT(0);               // Enable LPUART1 clock
  (void) RCC->APB1ENR2;                  // Wait for the clock to become active

  gpio_set_mode(tx, GPIO_MODE_AF);
  gpio_set_af(tx, 12);                   // AF12 = LPUART1, see p.63 Datasheet
  gpio_set_mode(rx, GPIO_MODE_AF);
  gpio_set_af(rx, 12);

  uart->CR1 = 0;                         // Disable this UART
  uart->BRR = (uint32_t) (256ULL * CPU_FREQ / baud);  // Bit length in 1/256 clock cycles
  uart->CR1 = BIT(29);                   // FIFOEN: buffer up to 8 bytes
  uart->CR1 |= BIT(0) | BIT(2) | BIT(3);  // Set UE, RE, TE
  uart->CR1 |= BIT(5);                    // RXNEIE: interrupt on received byte
}

static inline void lpuart_write_byte(struct lpuart *uart, uint8_t byte) {
  while ((uart->ISR & BIT(7)) == 0) (void) 0;  // Wait until TDR is empty (TXE)
  uart->TDR = byte;
}

static inline void lpuart_write_buf(struct lpuart *uart, const char *buf,
                                    size_t len) {
  while (len-- > 0) lpuart_write_byte(uart, (uint8_t) *buf++);
}

static inline bool lpuart_read_ready(struct lpuart *uart) {
  return (uart->ISR & BIT(5)) != 0;  // RXNE: a received byte is waiting
}

static inline uint8_t lpuart_read_byte(struct lpuart *uart) {
  return (uint8_t) (uart->RDR & 255);  // Reading RDR clears RXNE
}

// I2C, see the I2C chapter in RM0440
struct i2c {
  volatile uint32_t CR1, CR2, OAR1, OAR2, TIMINGR, TIMEOUTR, ISR, ICR, PECR,
      RXDR, TXDR;
};
#define I2C1 ((struct i2c *) 0x40005400)

static inline void i2c_init_pin(uint16_t pin) {
  struct gpio *gpio = GPIO(PINBANK(pin));
  gpio_set_mode(pin, GPIO_MODE_AF);  // Also enables the bank's clock
  gpio_set_af(pin, 4);               // AF4 = I2C1 on PA15 and PB9
  gpio->OTYPER |= BIT(PINNO(pin));   // Open drain, required by I2C
}

static inline void i2c_init(struct i2c *i2c, uint16_t scl, uint16_t sda) {
  RCC->APB1ENR1 |= BIT(21);   // Enable I2C1 clock
  (void) RCC->APB1ENR1;       // Wait for the clock to become active
  i2c_init_pin(scl);
  i2c_init_pin(sda);
  i2c->CR1 = 0;               // Disable while configuring
  i2c->TIMINGR = 0x30420F13;  // 100 kHz from a 16 MHz clock
  i2c->CR1 = BIT(0);          // PE: enable
}

// Wait for a flag. False if the device did not acknowledge, or on timeout
static inline bool i2c_wait(struct i2c *i2c, uint32_t flag) {
  for (uint32_t i = 0; i < 20000U; i++) {
    uint32_t isr = i2c->ISR;
    if (isr & BIT(4)) return false;  // NACKF: nobody answered
    if (isr & flag) return true;
  }
  return false;
}

// Read len bytes, starting at register reg of the device at 7-bit address addr
static inline bool i2c_read_reg(struct i2c *i2c, uint8_t addr, uint8_t reg,
                                uint8_t *buf, uint8_t len) {
  uint32_t dev = (uint32_t) addr << 1;
  bool ok = false;

  // Write 1 byte, the register number. No STOP: we continue with a read
  i2c->CR2 = dev | (1UL << 16) | BIT(13);  // NBYTES = 1, START
  if (!i2c_wait(i2c, BIT(1))) goto done;   // TXIS: ready for a byte
  i2c->TXDR = reg;
  if (!i2c_wait(i2c, BIT(6))) goto done;   // TC: byte is sent

  // Repeated START, read len bytes, then STOP automatically (AUTOEND)
  i2c->CR2 = dev | BIT(10) | ((uint32_t) len << 16) | BIT(25) | BIT(13);
  for (uint8_t i = 0; i < len; i++) {
    if (!i2c_wait(i2c, BIT(2))) goto done;  // RXNE: a byte arrived
    buf[i] = (uint8_t) i2c->RXDR;
  }
  ok = i2c_wait(i2c, BIT(5));  // STOPF: transfer finished

done:
  if (ok) {
    i2c->ICR = BIT(5);  // Clear STOPF
  } else {
    i2c->CR1 &= ~BIT(0);  // Reset the I2C state machine and its flags
    (void) i2c->CR1;      // PE must stay low for at least 3 bus clocks
    (void) i2c->CR1;
    (void) i2c->CR1;
    i2c->CR1 |= BIT(0);
  }
  return ok;
}
