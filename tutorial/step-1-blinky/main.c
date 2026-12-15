// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#include "hal.h"

#define DEBOUNCE_MS 20U

// Call every 1 ms. Returns true once each time the button is released.
// State is kept in static variables, so this supports a single button only
static bool button_released(uint16_t pin) {
  static bool pressed;      // Debounced button state
  static uint32_t changed;  // For how many ms the pin has differed from it
  if (gpio_read(pin) == pressed) {
    changed = 0;            // No change, or just a bounce: start over
    return false;
  }
  if (++changed < DEBOUNCE_MS) return false;  // Not stable for long enough yet
  changed = 0;
  pressed = !pressed;       // Accept the new state
  return !pressed;          // true on release, false on press
}

int main(void) {
  uint16_t led = PIN('A', 5);            // Green LED (LD2)
  gpio_set_mode(led, GPIO_MODE_OUTPUT);  // Set LED to output mode

  uint16_t btn = PIN('C', 13);           // Blude user button (B1)
  gpio_set_mode(btn, GPIO_MODE_INPUT);

  uint16_t delay_config = 0;
  uint32_t elapsed_ms = 0;  // Time since the LED last switched
  bool led_on = true;
  gpio_write(led, led_on);

  for (;;) {
    delay(1);  // One loop pass per ms, so the button is checked often

    if (button_released(btn)) {
      delay_config += 1;
      delay_config %= 4;
    }

    uint32_t delay_ms = 500;
    switch (delay_config) {
      case 0:
        delay_ms = 500;
        break;
      case 1:
        delay_ms = 250;
        break;
      case 2:
        delay_ms = 125;
        break;
      case 3:
        delay_ms = 63;
        break;
      default:
        delay_ms = 500;
        break;
    }

    if (++elapsed_ms >= delay_ms) {
      elapsed_ms = 0;
      led_on = !led_on;
      gpio_write(led, led_on);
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

  main();             // Call main()
  for (;;) (void) 0;  // Infinite loop in the case if main() returns
}

extern void _estack(void);  // Defined in link.ld

// 16 standard and 102 STM32-specific handlers
__attribute__((section(".vectors"))) void (*const tab[16 + 102])(void) = { // defines the interrupt vector table and dumps it into .vectors via the linker script
    _estack, _reset};
