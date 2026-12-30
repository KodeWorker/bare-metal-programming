#pragma once
#include "hal/common.h"

// I2C, see the I2C chapter in RM0440
struct i2c {
  volatile uint32_t CR1, CR2, OAR1, OAR2, TIMINGR, TIMEOUTR, ISR, ICR, PECR,
      RXDR, TXDR;
};
#define I2C1 ((struct i2c *) 0x40005400)
#define I2C2 ((struct i2c *) 0x40005800)
#define I2C3 ((struct i2c *) 0x40007800)

static inline void i2c_init_pin(uint16_t pin, uint8_t af) {
  struct gpio *gpio = GPIO(PINBANK(pin));
  gpio_set_mode(pin, GPIO_MODE_AF);  // Also enables the bank's clock
  gpio_set_af(pin, af);
  gpio->OTYPER |= BIT(PINNO(pin));   // Open drain, required by I2C
}

static inline void i2c_init(struct i2c *i2c, uint16_t scl, uint16_t sda, uint8_t af) {
  uint32_t en = i2c == I2C1 ? BIT(21) : i2c == I2C2 ? BIT(22) : BIT(30);
  RCC->APB1ENR1 |= en;        // Enable this peripheral's clock
  (void) RCC->APB1ENR1;       // Wait for the clock to become active
  i2c_init_pin(scl, af);
  i2c_init_pin(sda, af);
  i2c->CR1 = 0;               // Disable while configuring
  i2c->TIMINGR = 0x10320309;  // 400 kHz from a 16 MHz clock, see RM0440 timing examples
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

// Write one byte to register reg of the device at 7-bit address addr
static inline bool i2c_write_reg(struct i2c *i2c, uint8_t addr, uint8_t reg,
                                 uint8_t value) {
  uint32_t dev = (uint32_t) addr << 1;
  bool ok = false;

  // Write the register number and the value, then STOP automatically (AUTOEND)
  i2c->CR2 = dev | (2UL << 16) | BIT(25) | BIT(13);  // NBYTES = 2, START
  if (!i2c_wait(i2c, BIT(1))) goto done;              // TXIS: ready for a byte
  i2c->TXDR = reg;
  if (!i2c_wait(i2c, BIT(1))) goto done;
  i2c->TXDR = value;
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
