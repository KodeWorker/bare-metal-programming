# Pin plan: 3 motors with encoders

Board: NUCLEO-G491RE. Per motor: one SimpleFOC Mini driver and one AS5600 encoder.

| Signal | Motor 1 | Motor 2 | Motor 3 |
|---|---|---|---|
| **IN1** | PA0 (A0) | PA6 (D12) | PC0 (A5) |
| **IN2** | PA1 (A1) | PA7 (D11) | PC1 (A4) |
| **IN3** | PB10 (D6) | PB0 (A3) | PC2 (CN7 pin 35) |
| **EN** | PA10 (D2) | PB5 (D4) | PC7 (D9) |
| **Encoder SCL** | PB8 (D15) | PA9 (D8) | PC8 (CN10 pin 2) |
| **Encoder SDA** | PB9 (D14) | PA8 (D7) | PC9 (CN10 pin 1) |
| PWM timer (CH1, CH2, CH3) | TIM2, AF1 | TIM3, AF2 | TIM1, AF2 |
| I2C bus | I2C1, AF4 | I2C2, AF4 | I2C3, AF8 |

## Power

| Device | Connect to |
|---|---|
| Encoder 3.3V, GND | Nucleo 3V3, GND |
| Driver motor supply | Separate supply, within the driver and motor ratings |
| Driver GND | Nucleo GND and motor supply GND (all shared) |
| Driver 3.3V pin, if present | Leave unconnected, it is an output |
| 100 µF electrolytic capacitor, one per driver | Across the driver's motor supply (V+ to GND), as close to the driver as possible. Observe polarity (stripe is negative). Voltage rating at least 2x the supply. |

## Already in use

| Pins | Used by |
|---|---|
| PA2, PA3 | LPUART1, serial over ST-LINK USB |
| PA13, PA14 | SWD, flashing and debugging |
| PC13 | User button |

## Notes

- All AS5600 encoders have the same address (0x36), so each needs its own I2C bus.
- Each I2C bus needs pull-ups to 3.3V (about 4.7k). Many breakouts include them.
- PB8 is also BOOT0. If the program does not start after a power cycle, move
  encoder 1 SCL to PA15 (CN7 pin 17, also I2C1 AF4).
- A 10k resistor from each EN to GND keeps the motors off during reset.
  Wire it as a branch off the EN line (STM32 pin, driver EN and resistor
  meet at one node, the resistor's other end goes to GND). Without it, EN
  floats until firmware configures the pin and the motor may twitch.
- A 100 µF capacitor across each driver's motor supply absorbs PWM current
  spikes and back-EMF from the motor, and keeps supply dips from reaching
  the MCU through the shared ground.

## Sources

- Pin functions: STM32G491 datasheet (DS13122), Table 13
- Header positions: UM2505, Tables 15 and 16
