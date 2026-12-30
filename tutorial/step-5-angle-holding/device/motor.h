#pragma once

#include <math.h>

#include "device/sensor.h"
#include "hal/pwm.h"

#define FIT1034_pole_pairs 7
#define FIT1034_winding_resistance 5.1f
#define FIT1034_winding_inductiance 0.0028f

struct FIT1034 {    
    struct AS5600* sensor;    
    struct tim* TIM;
    uint32_t PWM_FREQ;
    uint16_t CH1, CH2, CH3, EN;
    uint8_t AF;
    uint32_t period;  // PWM period in timer ticks, set by FIT1034_init()
};

// Drive the three phases with a voltage vector pointing at electrical angle
// theta_e (radians). amp is 0..1 of the supply voltage, clamped to that range
static inline void FIT1034_set_voltage(struct FIT1034* motor, float theta_e, float amp) {
    const float k = 2 * (float)M_PI / 3;  // 2*pi/3, the 120 degrees between phases
    if (amp < 0.0f) amp = 0.0f;
    if (amp > 1.0f) amp = 1.0f;
    float period = (float) motor->period;
    // duty cycles for 3 phases, centered at 50%
    float a = 0.5f + 0.5f * amp * sinf(theta_e);
    float b = 0.5f + 0.5f * amp * sinf(theta_e - k);
    float c = 0.5f + 0.5f * amp * sinf(theta_e + k);
    pwm_set(motor->TIM, (uint32_t) (a * period), (uint32_t) (b * period),
            (uint32_t) (c * period));
}

void FIT1034_init(struct FIT1034* motor) {
    uint32_t period = pwm_init(motor->TIM, motor->PWM_FREQ, motor->CH1, motor->CH2, motor->CH3, motor->AF);
    motor->period = period;
    FIT1034_set_voltage(motor, 0.0f, 0.0f);  // 50% duty on all phases means no torque, before the outputs are enabled
    gpio_set_mode(motor->EN, GPIO_MODE_OUTPUT);
    gpio_write(motor->EN, true);
    AS5600_init(motor->sensor);
}
