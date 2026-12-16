// Copyright (c) 2022 Cesanta Software Limited
// All rights reserved

#include <string.h>
#include <stdlib.h>

#include "hal.h"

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

// Takes the oldest received byte. Returns false if there is none
static bool rx_pop(char *c) {
  if (s_rx_tail == s_rx_head) return false;
  *c = s_rx_buf[s_rx_tail % RX_SIZE];
  s_rx_tail++;
  return true;
}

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

// Call often. Collects received characters into buf, returns true on Enter
static bool read_line(char *buf, size_t size) {
  static size_t len;  // Characters received so far
  char c;
  while (rx_pop(&c)) {  // Read everything that has arrived
    if (c == '\r' || c == '\n') {  // Enter: screen sends \r, monitor.py sends \n
      if (len == 0) continue;      // Ignore empty lines, and the \n in \r\n
      buf[len] = '\0';
      len = 0;
      lpuart_write_buf(LPUART, "\r\n", 2);
      return true;
    }
    if (len < size - 1) {
      buf[len++] = c;
      lpuart_write_byte(LPUART, (uint8_t) c);  // Echo, so you can see your typing
    }
  }
  return false;
}

// Splits "<op>:<operand>" at the first ':' by changing it to \0, so op and
// operand both point into cmd. Returns false if either part is missing
static bool parse_cmd(char *cmd, char **op, char **operand) {
  char *sep = strchr(cmd, ':');
  if (sep == NULL || sep == cmd || sep[1] == '\0') return false;
  *sep = '\0';
  *op = cmd;
  *operand = sep + 1;
  return true;
}

int main(void) {
  uint16_t led = PIN('A', 5);            // Green LED (LD2)
  gpio_set_mode(led, GPIO_MODE_OUTPUT);  // Set LED to output mode

  uint16_t btn = PIN('C', 13);           // Blue user button (B1)
  gpio_set_mode(btn, GPIO_MODE_INPUT);

  lpuart_init(LPUART, 115200);
  nvic_enable_irq(LPUART_IRQ);

  uint16_t delay_config = 0;
  uint32_t delay_ms = 500;
  uint32_t elapsed_ms = 0;  // Time since the LED last switched
  bool led_on = true;
  gpio_write(led, led_on);

  systick_init(CPU_FREQ / 1000U);  // Interrupt every 1 ms
  uint32_t last_tick = 0;          // Last millisecond we have handled

  for (;;) {
    static char cmd[16];
    if (read_line(cmd, sizeof(cmd))) {
      char *op, *operand;
      bool ok = parse_cmd(cmd, &op, &operand);
      if (ok && strcmp(op, "speed") == 0) {
        if (strcmp(operand, "slow") == 0) {
          delay_config = 0;
          delay_ms = 500;
        } else if (strcmp(operand, "fast") == 0) {
          delay_config = 3;
          delay_ms = 63;
        } else {
          ok = false;  // Unknown operand
        }
      } else if (ok && strcmp(op, "delay") == 0) {
        int ms = atoi(operand);  // 0 if operand is not a number
        if (ms > 0) {
          delay_ms = (uint32_t) ms;
        } else {
          ok = false;
        }
      } else {
        ok = false;  // Wrong format or unknown op
      }
      if (!ok) {
        static const char err[] = "Unknown command\r\n";
        lpuart_write_buf(LPUART, err, sizeof(err) - 1);
      }
    }

    if (s_ticks == last_tick) {  // The rest runs once per ms
      asm("wfi");                // Nothing to do: sleep until an interrupt
      continue;
    }
    last_tick++;

    if (button_released(btn)) {
      static const char msg[] = "Button clicked\r\n";
      lpuart_write_buf(LPUART, msg, sizeof(msg) - 1);  // -1: skip the final \0
      delay_config += 1;
      delay_config %= 4;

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
    _estack, _reset,
    [15] = systick_handler,                // See PM0214 2.3.4 & RM0440 14.3: 0x3C /4 = 15
    [16 + LPUART_IRQ] = lpuart_handler};  // See RM0440 14.3: 0x1AC / 4 = 107
