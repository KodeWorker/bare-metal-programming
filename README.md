# Bare-Metal Programming

A Study project for motor control on STM32G491RE with SimpleFOC mini v1.0 and FIT1034 motor.

## Tools setup
### Ubuntu
```shell
sudo apt -y update
sudo apt -y install gcc-arm-none-eabi make stlink-tools git
```
### Windows
- Download and install [gcc-arm-none-eabi-10.3-2021.10-win32.exe](https://developer.arm.com/-/media/Files/downloads/gnu-rm/10.3-2021.10/gcc-arm-none-eabi-10.3-2021.10-win32.exe?rev=29bb46cfa0434fbda93abb33c1d480e6&hash=3C58D05EA5D32EF127B9E4D13B3244D26188713C). Enable "Add path to environment variable" during the installation
- Create `c:\tools` folder
- Download [stlink-1.7.0-x86_64-w64-mingw32.zip](https://github.com/stlink-org/stlink/releases/download/v1.7.0/stlink-1.7.0-x86_64-w64-mingw32.zip) and unpack `bin/st-flash.exe` into `c:\tools`
- Download [make-4.4-without-guile-w32-bin.zip](https://sourceforge.net/projects/ezwinports/files/make-4.4-without-guile-w32-bin.zip/download) and unpack `bin/make.exe` into `c:\tools`
- Add `c:\tools` to the `Path` environment variable
- Enable "Developer Mode" in Windows 10/11, for symbolic link support.
- Install Git from https://git-scm.com/download/win. Check "Enable symlink" during installation

## STM32 wiring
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

### Power

| Device | Connect to |
|---|---|
| Encoder 3.3V, GND | Nucleo 3V3, GND |
| Driver motor supply | Separate supply, within the driver and motor ratings |
| Driver GND | Nucleo GND and motor supply GND (all shared) |
| Driver 3.3V pin, if present | Leave unconnected, it is an output |
| 100 µF electrolytic capacitor, one per driver | Across the driver's motor supply (V+ to GND), as close to the driver as possible. Observe polarity (stripe is negative). Voltage rating at least 2x the supply. |

### Already in use

| Pins | Used by |
|---|---|
| PA2, PA3 | LPUART1, serial over ST-LINK USB |
| PA13, PA14 | SWD, flashing and debugging |
| PC13 | User button |

### Notes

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
- The MPU-6500 shares I2C1 (PB8/PB9) with encoder 1. Their addresses differ (0x68 and 0x36). If you move encoder 1 SCL to PA15, move the MPU-6500 SCL too, and update both in `main.c`.

## MPU-6500 wiring
| MPU-6500 pin | Connect to |
|---|---|
| VCC | Nucleo 3V3 (check that your breakout accepts 3.3 V) |
| GND | Nucleo GND |
| SCL / SDA | PB8 / PB9 |
| AD0 | GND, which sets address 0x68 (3V3 gives 0x69) |
| NCS | 3V3, which selects I2C instead of SPI |
| FSYNC | GND, if it's broken out |
| INT | Unconnected for now |
| ECL / EDA | Unconnected |

## Reference
- https://github.com/cpq/bare-metal-programming-guide