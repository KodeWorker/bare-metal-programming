// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "hal/hal.h"

#define DEBOUNCE_MS 20U

static volatile uint32_t s_ticks;  // Milliseconds since systick_init()

// Called by the CPU every 1 ms, see the vector table below
static void systick_handler(void) {
  s_ticks++;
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

  uint16_t i2c_scl = PIN('B', 8);
  uint16_t i2c_sda = PIN('B', 9);
  i2c_init(I2C1, i2c_scl, i2c_sda, 4);

  uint32_t delay_ms = 500;
  uint32_t elapsed_ms = 0;

  systick_init(CPU_FREQ / 1000U);  // Interrupt every 1 ms
  uint32_t last_tick = 0;          // Last millisecond we have handled

  for (;;) {
    
    if (s_ticks == last_tick) {  // The rest runs once per ms
      asm("wfi");                // Nothing to do: sleep until an interrupt
      continue;
    }
    last_tick++;

    if (++elapsed_ms >= delay_ms) {
      elapsed_ms = 0;
      char message[32];
      uint8_t raw[2];
      if (i2c_read_reg(I2C1, 0x36, 0x0C, raw, 2)) {  // AS5600 RAW ANGLE
        uint32_t angle = ((raw[0] & 15U) << 8) | raw[1];  // 12 bits: 0..4095
        double degree = angle * 360.0 / 4096.0;
        snprintf(message, sizeof(message), "sensor: %.2f\r\n", degree);
      } else {
        // Both lines should idle high (1), pulled up by resistors
        snprintf(message, sizeof(message), "i2c error scl=%d sda=%d\r\n",
                 gpio_read(i2c_scl), gpio_read(i2c_sda));
      }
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
    [15] = systick_handler,                // See PM0214 2.3.4 & RM0440 14.3: 0x3C /4 = 15
    [16 + LPUART_IRQ] = lpuart_handler};  // See RM0440 14.3: 0x1AC / 4 = 107
