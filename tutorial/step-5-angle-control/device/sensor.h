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

// MPU-6500 accelerometer and gyroscope. Register numbers are from the InvenSense register map
struct MPU6500 {
    struct i2c* I2C;
    uint16_t SCL, SDA;
    uint8_t AF;
    uint8_t addr;  // 0x68 with pin AD0 low, 0x69 with AD0 high
    float gyro_bias[3];  // x, y, z in degrees per second, set by MPU6500_calibrate()
};

struct MPU6500_data {
    float ax, ay, az;  // Acceleration in g
    float gx, gy, gz;  // Angular rate in degrees per second
    float temp;        // Die temperature in degrees Celsius
};

// Set up the bus and the sensor. Allow 100 ms after power-up before calling.
// False if the sensor does not answer, or is not an MPU-6500
bool MPU6500_init(struct MPU6500* sensor) {
    i2c_init(sensor->I2C, sensor->SCL, sensor->SDA, sensor->AF);
    uint8_t id;
    if (!i2c_read_reg(sensor->I2C, sensor->addr, 0x75, &id, 1) || id != 0x70) return false;  // WHO_AM_I
    return i2c_write_reg(sensor->I2C, sensor->addr, 0x6B, 0x01)     // PWR_MGMT_1: wake up, use the gyro clock
        && i2c_write_reg(sensor->I2C, sensor->addr, 0x1A, 0x03)     // CONFIG: gyro low-pass 41 Hz
        && i2c_write_reg(sensor->I2C, sensor->addr, 0x1B, 0x08)     // GYRO_CONFIG: +-500 deg/s
        && i2c_write_reg(sensor->I2C, sensor->addr, 0x1C, 0x00)     // ACCEL_CONFIG: +-2 g
        && i2c_write_reg(sensor->I2C, sensor->addr, 0x1D, 0x03);    // ACCEL_CONFIG2: accel low-pass 41 Hz
}

// Big-endian two's complement, as the sensor sends it
static inline float MPU6500_word(const uint8_t* p) {
    return (float) (int16_t) (uint16_t) ((p[0] << 8) | p[1]);
}

// Read all axes in one transfer, so they belong to the same sample.
// False if the I2C read failed, and then *data is not changed
bool MPU6500_read(struct MPU6500* sensor, struct MPU6500_data* data) {
    uint8_t raw[14];  // ACCEL_XOUT_H..GYRO_ZOUT_L: accel, temperature, gyro
    if (!i2c_read_reg(sensor->I2C, sensor->addr, 0x3B, raw, sizeof(raw))) return false;
    data->ax = MPU6500_word(&raw[0]) / 16384.0f;  // LSB per g at +-2 g
    data->ay = MPU6500_word(&raw[2]) / 16384.0f;
    data->az = MPU6500_word(&raw[4]) / 16384.0f;
    data->temp = MPU6500_word(&raw[6]) / 333.87f + 21.0f;
    data->gx = MPU6500_word(&raw[8]) / 65.5f - sensor->gyro_bias[0];  // LSB per deg/s at +-500 deg/s
    data->gy = MPU6500_word(&raw[10]) / 65.5f - sensor->gyro_bias[1];
    data->gz = MPU6500_word(&raw[12]) / 65.5f - sensor->gyro_bias[2];
    return true;
}

#define MPU6500_CAL_SAMPLES 500   // Number of readings to average
#define MPU6500_CAL_STEP_MS 2U    // Time between readings
#define MPU6500_CAL_MAX_SPREAD 5.0f  // Largest max - min on an axis that still counts as still, deg/s

// Measure the gyro bias, which MPU6500_read() then subtracts. Takes about 1 s, and
// the sensor must be still. False if a read failed or the sensor moved, and then
// the bias is left at zero. delay_ms() must not rely on this code.
bool MPU6500_calibrate(struct MPU6500* sensor, void (*delay_ms)(uint32_t)) {
    float sum[3] = {0}, min[3] = {0}, max[3] = {0};
    for (int i = 0; i < 3; i++) sensor->gyro_bias[i] = 0.0f;  // So we read raw rates

    for (int n = 0; n < MPU6500_CAL_SAMPLES; n++) {
        struct MPU6500_data d;
        if (!MPU6500_read(sensor, &d)) return false;
        const float g[3] = {d.gx, d.gy, d.gz};
        for (int i = 0; i < 3; i++) {
            if (n == 0 || g[i] < min[i]) min[i] = g[i];
            if (n == 0 || g[i] > max[i]) max[i] = g[i];
            if (max[i] - min[i] > MPU6500_CAL_MAX_SPREAD) return false;  // Moving
            sum[i] += g[i];
        }
        delay_ms(MPU6500_CAL_STEP_MS);
    }
    for (int i = 0; i < 3; i++) sensor->gyro_bias[i] = sum[i] / (float) MPU6500_CAL_SAMPLES;
    return true;
}
