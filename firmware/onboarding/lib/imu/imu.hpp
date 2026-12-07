#pragma once
// ICM-42605 6-axis IMU driver (I2C).
//
// Two ways to use it:
//   1. Raw bytes for the SPI packet: imu_init() + imu_read_raw().
//   2. Configured readings in real units: imu_init(), then the imu_set_*()
//      functions, then imu_read_accel_g() / imu_read_gyro_dps() / imu_read_temp_c().
//
// The caller sets up the I2C pins and calls i2c_init() before imu_init().
// Every function returns true on success. On failure, imu_last_error() says why.
// One IMU at a time: the driver keeps the bus, address and ranges in static state.
//
// Filter, full-scale and error definitions ported from Meghna's original Imu class.

#include <stdint.h>
#include <stdbool.h>
#include "hardware/i2c.h"

#define IMU_ADDR_DEFAULT 0x68   // AD0 pin tied to GND (our board)
#define IMU_ADDR_ALT     0x69   // AD0 pin tied to VDD
#define IMU_RAW_LEN      12     // AccX, AccY, AccZ, GyroX, GyroY, GyroZ (int16, high byte first)

// Why the last call failed.
enum ImuError : uint8_t {
    IMU_OK = 0,           // no error
    IMU_ERR_I2C,          // I2C transfer failed (unplugged, wrong address, bus stuck)
    IMU_ERR_WHOAMI,       // chip answered but WHO_AM_I was not 0x42 (not an ICM-42605)
    IMU_ERR_ARG,          // argument out of range
    IMU_ERR_NOT_INIT,     // imu_init() has not succeeded yet
};

// Gyro full-scale range (GYRO_CONFIG0 bits 7:5). Smaller range = finer resolution.
enum ImuGyroFs : uint8_t {
    IMU_GYRO_2000DPS   = 0,   // default
    IMU_GYRO_1000DPS   = 1,
    IMU_GYRO_500DPS    = 2,
    IMU_GYRO_250DPS    = 3,
    IMU_GYRO_125DPS    = 4,
    IMU_GYRO_62_5DPS   = 5,
    IMU_GYRO_31_25DPS  = 6,
    IMU_GYRO_15_625DPS = 7,
};

// Accel full-scale range (ACCEL_CONFIG0 bits 7:5).
enum ImuAccelFs : uint8_t {
    IMU_ACCEL_16G = 0,        // default
    IMU_ACCEL_8G  = 1,
    IMU_ACCEL_4G  = 2,
    IMU_ACCEL_2G  = 3,
};

// Output data rate (GYRO_CONFIG0 / ACCEL_CONFIG0 bits 3:0).
enum ImuOdr : uint8_t {
    IMU_ODR_8KHZ   = 3,
    IMU_ODR_4KHZ   = 4,
    IMU_ODR_2KHZ   = 5,
    IMU_ODR_1KHZ   = 6,       // default
    IMU_ODR_200HZ  = 7,
    IMU_ODR_100HZ  = 8,
    IMU_ODR_50HZ   = 9,
    IMU_ODR_25HZ   = 10,
    IMU_ODR_12_5HZ = 11,
    IMU_ODR_500HZ  = 15,
};

// Low-pass filter bandwidth (GYRO_ACCEL_CONFIG0: gyro bits 3:0, accel bits 7:4).
// "ODR" is the output data rate chosen above. Lower bandwidth = smoother, more delay.
enum ImuFilterBw : uint8_t {
    IMU_BW_ODR_DIV2        = 0,
    IMU_BW_ODR_DIV4        = 1,   // default; max(400 Hz, ODR) / 4
    IMU_BW_ODR_DIV5        = 2,   // max(400 Hz, ODR) / 5
    IMU_BW_ODR_DIV8        = 3,
    IMU_BW_ODR_DIV10       = 4,
    IMU_BW_ODR_DIV16       = 5,
    IMU_BW_ODR_DIV20       = 6,
    IMU_BW_ODR_DIV40       = 7,
    IMU_BW_LOW_LATENCY     = 14,  // low-latency mode, filter runs at max(400 Hz, ODR)
    IMU_BW_LOW_LATENCY_8X  = 15,  // low-latency mode, filter runs at 8 * ODR
};

// One 3-axis reading in real units.
struct ImuVec3 {
    float x;
    float y;
    float z;
};

// Check the chip answers (WHO_AM_I), reset it to defaults, and turn accel + gyro
// on in low-noise mode. Defaults: +-2000 dps, +-16 g, 1 kHz, filter ODR/4.
// Blocks about 50 ms. Calling it again resets every setting to the defaults.
bool imu_init(i2c_inst_t *i2c, uint8_t addr);

// Read the 12 raw data bytes in packet order (high byte first).
// A value of -32768 (0x8000) means the sensor has no data yet.
bool imu_read_raw(uint8_t out[IMU_RAW_LEN]);

// Set gyro range and data rate. Also changes the scale used by imu_read_gyro_dps().
bool imu_set_gyro_config(ImuGyroFs fs, ImuOdr odr);

// Set accel range and data rate. Also changes the scale used by imu_read_accel_g().
bool imu_set_accel_config(ImuAccelFs fs, ImuOdr odr);

// Set the low-pass filter bandwidth for gyro and accel.
bool imu_set_filter(ImuFilterBw gyro_bw, ImuFilterBw accel_bw);

// Acceleration in g (1 g = 9.81 m/s^2), using the current accel range.
bool imu_read_accel_g(ImuVec3 *out);

// Angular rate in degrees per second, using the current gyro range.
bool imu_read_gyro_dps(ImuVec3 *out);

// Die temperature in degrees C.
bool imu_read_temp_c(float *out);

// Error code of the last call that returned false.
ImuError imu_last_error(void);
