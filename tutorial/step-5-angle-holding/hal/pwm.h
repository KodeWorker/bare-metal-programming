#pragma once
#include "hal/common.h"

// TIM1 (advanced), TIM2 and TIM3 (general purpose) share this layout up to
// CCR4, see the timer chapters in RM0440. BDTR exists on TIM1 only
struct tim {
  volatile uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT,
      PSC, ARR, RCR, CCR1, CCR2, CCR3, CCR4, BDTR;
};
#define TIM1 ((struct tim *) 0x40012C00)
#define TIM2 ((struct tim *) 0x40000000)
#define TIM3 ((struct tim *) 0x40000400)

static inline void pwm_init_pin(uint16_t pin, uint8_t af) {
  gpio_set_mode(pin, GPIO_MODE_AF);  // Also enables the bank's clock
  gpio_set_af(pin, af);              // Connects the timer channel to the pin
}

// Start edge-aligned PWM on CH1, CH2, CH3 of tim (TIM1, TIM2 or TIM3), all with
// the same frequency. Duty starts at 0.
// Returns the period in timer ticks: duty values go 0..period
static inline uint32_t pwm_init(struct tim *tim, uint32_t freq_hz,
                                uint16_t pin1, uint16_t pin2, uint16_t pin3,
                                uint8_t af) {
  if (tim == TIM1) {
    RCC->APB2ENR |= BIT(11);  // Enable TIM1 clock
    (void) RCC->APB2ENR;      // Wait for the clock to become active
  } else {
    RCC->APB1ENR1 |= tim == TIM2 ? BIT(0) : BIT(1);  // TIM2EN or TIM3EN
    (void) RCC->APB1ENR1;
  }

  uint32_t period = CPU_FREQ / freq_hz;  // Timer runs at CPU_FREQ, PSC = 0
  tim->CR1 = 0;                          // Stopped, edge-aligned, counts up
  tim->PSC = 0;
  tim->ARR = period - 1U;  // Counter runs 0..ARR, so period ticks long
  tim->CCR1 = tim->CCR2 = tim->CCR3 = 0;

  // OCxM = 110: PWM mode 1, pin is high while CNT < CCRx. OCxPE: CCRx preload,
  // a new duty takes effect at the next period, so a pulse is never cut short
  // see p.1253, RM0440 -> TIM1 for example: Bits 16, 6:4 OC1M[3:0]
  tim->CCMR1 = (6U << 4) | BIT(3) | (6U << 12) | BIT(11);  // CH1, CH2
  tim->CCMR2 = (6U << 4) | BIT(3);                         // CH3
  tim->CCER = BIT(0) | BIT(4) | BIT(8);  // CC1E, CC2E, CC3E: outputs on
  if (tim == TIM1) tim->BDTR = BIT(15);  // MOE: main output enable, TIM1 only

  tim->EGR = BIT(0);  // UG: load PSC, ARR and the preloads now
  tim->CR1 = BIT(7) | BIT(0);  // ARPE (ARR preload) and CEN: start counting

  pwm_init_pin(pin1, af);
  pwm_init_pin(pin2, af);
  pwm_init_pin(pin3, af);
  return period;
}

// Set the three duties in timer ticks, 0 (always low) to period (always high)
// see p.1318 RM0440
static inline void pwm_set(struct tim *tim, uint32_t d1, uint32_t d2,
                           uint32_t d3) {
  tim->CCR1 = d1;
  tim->CCR2 = d2;
  tim->CCR3 = d3;
}
