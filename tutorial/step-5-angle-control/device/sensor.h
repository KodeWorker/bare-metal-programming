#pragma once

#include "hal/i2c.h"

struct AS5600 {
    struct i2c* I2C;
    uint16_t SCL, SDA;
    uint8_t AF;
};

void AS5600_init(struct AS5600* sensor) {
    i2c_init(sensor->I2C, sensor->SCL, sensor->SDA, sensor->AF);
}

double AS5600_read(struct AS5600* sensor) {
    uint8_t raw[2];
    double degree = -1.0;
    if (i2c_read_reg(sensor->I2C, 0x36, 0x0C, raw, 2)) {  // AS5600 RAW ANGLE , see Figure 21 in datasheet
        uint32_t angle = ((raw[0] & 15U) << 8) | raw[1];  // 12 bits: 0..4095
        degree = angle * 360.0 / 4096.0;
    }
    return degree;
}