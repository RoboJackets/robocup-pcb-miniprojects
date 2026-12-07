#include "IMU.hpp"

#include "pico/stdlib.h"   // sleep_ms

// ---- registers (user bank 0) ----
#define REG_DEVICE_CONFIG      0x11
#define REG_TEMP_DATA1         0x1D
#define REG_ACCEL_DATA_X1      0x1F
#define REG_GYRO_DATA_X1       0x25
#define REG_PWR_MGMT0          0x4E
#define REG_GYRO_CONFIG0       0x4F
#define REG_ACCEL_CONFIG0      0x50
#define REG_GYRO_ACCEL_CONFIG0 0x52
#define REG_WHO_AM_I           0x75

#define WHO_AM_I_VALUE         0x42
#define SOFT_RESET             0x01
#define PWR_ACCEL_GYRO_LN      0x0F
#define CONFIG0_RANGE_RATE     0xEF
#define I2C_TIMEOUT_US         2000

// LSB per unit for each range, in enum order.
static const float GYRO_LSB_PER_DPS[] = {16.4f, 32.8f, 65.5f, 131.0f, 262.0f, 524.3f, 1048.6f, 2097.2f};
static const float ACCEL_LSB_PER_G[]  = {2048.0f, 4096.0f, 8192.0f, 16384.0f};
#define TEMP_LSB_PER_C   132.48f
#define TEMP_OFFSET_C    25.0f

// ---- driver state ----
static i2c_inst_t *imu_i2c     = nullptr;
static uint8_t     imu_addr    = IMU_ADDR_DEFAULT;
static bool        initialized = false;
static ImuGyroFs   gyro_fs     = IMU_GYRO_2000DPS;
static ImuAccelFs  accel_fs    = IMU_ACCEL_16G;
static ImuError    last_error  = IMU_OK;

// ---- internal helpers ----

static bool fail(ImuError err) {
    last_error = err;
    return false;
}

static bool ok(void) {
    last_error = IMU_OK;
    return true;
}

// Send the register number, then read len bytes starting there.
static bool read_regs(uint8_t reg, uint8_t *buf, size_t len) {
    int w = i2c_write_timeout_us(imu_i2c, imu_addr, &reg, 1, true,  I2C_TIMEOUT_US);
    int r = i2c_read_timeout_us(imu_i2c, imu_addr, buf,  len, false, I2C_TIMEOUT_US);
    return (w == 1) && (r == (int)len);
}

// Write one value into one register: send {reg, value}.
static bool write_reg(uint8_t reg, uint8_t value) {
    uint8_t data[2] = {reg, value};
    int w = i2c_write_timeout_us(imu_i2c, imu_addr, data, 2, false, I2C_TIMEOUT_US);
    return w == 2;
}

// Change only the bits in mask, keep the rest (read, modify, write).
static bool update_bits(uint8_t reg, uint8_t mask, uint8_t value) {
    uint8_t old;
    if (!read_regs(reg, &old, 1)) {
        return false;
    }
    return write_reg(reg, (uint8_t)((old & ~mask) | (value & mask)));
}

// Two bytes, high byte first -> signed 16-bit value.
static int16_t be16(const uint8_t *p) {
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static bool odr_valid(ImuOdr odr) {
    return (odr >= IMU_ODR_8KHZ && odr <= IMU_ODR_12_5HZ) || odr == IMU_ODR_500HZ;
}

static bool bw_valid(ImuFilterBw bw) {
    return bw <= IMU_BW_ODR_DIV40 || bw == IMU_BW_LOW_LATENCY || bw == IMU_BW_LOW_LATENCY_8X;
}

// Read 3 axes (6 bytes) starting at `reg` and divide by `lsb_per_unit`.
static bool read_vec3(uint8_t reg, float lsb_per_unit, ImuVec3 *out) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (out == nullptr) {
        return fail(IMU_ERR_ARG);
    }
    uint8_t buf[6];
    if (!read_regs(reg, buf, sizeof(buf))) {
        return fail(IMU_ERR_I2C);
    }
    out->x = be16(&buf[0]) / lsb_per_unit;
    out->y = be16(&buf[2]) / lsb_per_unit;
    out->z = be16(&buf[4]) / lsb_per_unit;
    return ok();
}

// ---- public ----

bool imu_init(i2c_inst_t *i2c, uint8_t addr) {
    if (i2c == nullptr) {
        return fail(IMU_ERR_ARG);
    }
    imu_i2c = i2c;
    imu_addr = addr;
    initialized = false;

    uint8_t id;
    if (!read_regs(REG_WHO_AM_I, &id, 1)) {
        return fail(IMU_ERR_I2C);
    }
    if (id != WHO_AM_I_VALUE) {
        return fail(IMU_ERR_WHOAMI);
    }

    // Soft reset, so the chip settings match the defaults cached below even if
    // only the RP2040 rebooted and the IMU kept its old settings.
    if (!write_reg(REG_DEVICE_CONFIG, SOFT_RESET)) {
        return fail(IMU_ERR_I2C);
    }
    sleep_ms(1);

    if (!write_reg(REG_PWR_MGMT0, PWR_ACCEL_GYRO_LN)) {
        return fail(IMU_ERR_I2C);
    }
    sleep_ms(50);   // gyro start-up time

    gyro_fs = IMU_GYRO_2000DPS;
    accel_fs = IMU_ACCEL_16G;
    initialized = true;
    return ok();
}

bool imu_read_raw(uint8_t out[IMU_RAW_LEN]) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (!read_regs(REG_ACCEL_DATA_X1, out, IMU_RAW_LEN)) {
        return fail(IMU_ERR_I2C);
    }
    return ok();
}

bool imu_set_gyro_config(ImuGyroFs fs, ImuOdr odr) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (fs > IMU_GYRO_15_625DPS || !odr_valid(odr)) {
        return fail(IMU_ERR_ARG);
    }
    if (!update_bits(REG_GYRO_CONFIG0, CONFIG0_RANGE_RATE, (uint8_t)((fs << 5) | odr))) {
        return fail(IMU_ERR_I2C);
    }
    gyro_fs = fs;
    return ok();
}

bool imu_set_accel_config(ImuAccelFs fs, ImuOdr odr) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (fs > IMU_ACCEL_2G || !odr_valid(odr)) {
        return fail(IMU_ERR_ARG);
    }
    if (!update_bits(REG_ACCEL_CONFIG0, CONFIG0_RANGE_RATE, (uint8_t)((fs << 5) | odr))) {
        return fail(IMU_ERR_I2C);
    }
    accel_fs = fs;
    return ok();
}

bool imu_set_filter(ImuFilterBw gyro_bw, ImuFilterBw accel_bw) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (!bw_valid(gyro_bw) || !bw_valid(accel_bw)) {
        return fail(IMU_ERR_ARG);
    }
    if (!write_reg(REG_GYRO_ACCEL_CONFIG0, (uint8_t)((accel_bw << 4) | gyro_bw))) {
        return fail(IMU_ERR_I2C);
    }
    return ok();
}

bool imu_read_accel_g(ImuVec3 *out) {
    return read_vec3(REG_ACCEL_DATA_X1, ACCEL_LSB_PER_G[accel_fs], out);
}

bool imu_read_gyro_dps(ImuVec3 *out) {
    return read_vec3(REG_GYRO_DATA_X1, GYRO_LSB_PER_DPS[gyro_fs], out);
}

bool imu_read_temp_c(float *out) {
    if (!initialized) {
        return fail(IMU_ERR_NOT_INIT);
    }
    if (out == nullptr) {
        return fail(IMU_ERR_ARG);
    }
    uint8_t buf[2];
    if (!read_regs(REG_TEMP_DATA1, buf, sizeof(buf))) {
        return fail(IMU_ERR_I2C);
    }
    *out = be16(buf) / TEMP_LSB_PER_C + TEMP_OFFSET_C;
    return ok();
}

ImuError imu_last_error(void) {
    return last_error;
}
