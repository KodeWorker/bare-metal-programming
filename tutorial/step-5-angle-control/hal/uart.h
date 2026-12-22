#pragma once
#include "hal/common.h"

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
