# Documents

Reference documents for bare-metal programming on the **NUCLEO-G491RE** board
(STM32G491RE chip, Arm Cortex-M4 core). Page numbers are PDF pages and apply to
the revisions listed here.

## Essential

| Document | Covers | Use it to find |
|---|---|---|
| [RM0440](rm0440-stm32g4-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf), reference manual (Rev 9) | Chip peripherals | Base addresses, register offsets and bits, interrupt numbers |
| [DS13122](DS_stm32g491re.pdf), STM32G491xC/xE datasheet (Rev 4) | This exact chip | Memory sizes, pinout, alternate functions, electrical limits |
| [UM2505](um2505-stm32g4-nucleo64-boards-mb1367-stmicroelectronics.pdf), Nucleo-64 board manual (Rev 7) | The board | Which pin the LED and button use, connectors, solder bridges |
| [PM0214](pm0214-stm32-cortexm4-mcus-and-mpus-programming-manual-stmicroelectronics.pdf), Cortex-M4 programming manual (Rev 10) | The CPU core | SysTick, interrupt controller (NVIC), exceptions, instructions |
| [AS5600 datasheet](https://www.infineon.com/assets/row/public/documents/30/49/infineon-as5600-datasheet-en.pdf) (Infineon, online) | The AS5600 magnetic angle sensor | I2C address (0x36), register map (RAW ANGLE at 0x0C), angle format |
| [MPU-6500 product specification](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6500-datasheet2.pdf) (the datasheet, TDK InvenSense, online) | The MPU-6500 accelerometer and gyroscope | Pinout, electrical limits, I2C address, sensor specifications |
| MPU-6500 Register Map and Descriptions (RM-MPU-6500A-00, Rev 2.1) | MPU-6500 registers | Register addresses and bits, full-scale ranges, data format |

**MPU-6500 copies:** [berknylm/MPU6500](https://github.com/berknylm/MPU6500/tree/main/docs), a GitHub repository (not an official TDK site), has both the datasheet (Rev 1.3) and the register map. The official TDK datasheet link above provides Rev 1.1.

## Where to look

| I need... | Document | Page |
|---|---|---|
| Peripheral base addresses | RM0440, 2.2.2 | 83 |
| SRAM layout | RM0440, 2.4 | 88 |
| RCC registers | RM0440, 7.4 | 287 |
| GPIO clock enable (`RCC_AHB2ENR`) | RM0440, 7.4.15 | 306 |
| Full RCC register map (`struct rcc`) | RM0440, Table 51 | 330 |
| GPIO registers (`struct gpio`) | RM0440, 9.4 | 355 |
| Interrupt vector table | RM0440, 14.3 | 437 |
| Pin definitions | DS13122, Table 12 | 52 |
| Alternate functions (UART, SPI, ...) | DS13122, Table 13 | 63 |
| User LED LD2 (PA5) | UM2505, 7.6.1 | 23 |
| User button B1 (PC13) | UM2505, 7.6.2 | 23 |
| Virtual COM port (serial over USB) | UM2505, 7.6.5 | 24 |
| Solder bridges | UM2505, 7.7 | 25 |
| How the CPU handles exceptions | PM0214, 2.3 | 37 |
| NVIC (enabling interrupts) | PM0214, 4.3 | 208 |
| SysTick (`struct systick`) | PM0214, 4.5 | 246 |
| MPU-6500 register list | MPU-6500 Register Map, 3 | 6 |
| MPU-6500 gyroscope and accelerometer ranges | MPU-6500 Register Map, 4.6 and 4.7 | 14 |
| MPU-6500 sensor readings (from `ACCEL_XOUT_H`, 0x3B) | MPU-6500 Register Map, 4.22 to 4.24 | 31 |
| MPU-6500 wake-up and clock source (`PWR_MGMT_1`) | MPU-6500 Register Map, 4.34 | 41 |
| MPU-6500 identity check (`WHO_AM_I`) | MPU-6500 Register Map, 4.38 | 44 |

## Optional

| Document | When it's useful |
|---|---|
| [AN5093](an5093-getting-started-with-stm32g4-series--hardware-development-boards-stmicroelectronics.pdf), hardware development guide (Rev 2) | Designing your own STM32G4 board. Also covers boot configuration (page 22) |
| [UM3167](um3167-stm32g4-series-ulcsaiec-607301603351-selftest-library-user-guide-stmicroelectronics.pdf), self-test library guide (Rev 2) | Only for products that need UL/CSA/IEC safety certification |

## Worth adding

Both are available from [st.com](https://www.st.com):

- **STM32G491 errata sheet**: known chip bugs and their workarounds
- **MB1367 schematic**: the exact board wiring
