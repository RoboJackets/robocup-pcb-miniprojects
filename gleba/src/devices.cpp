#include "devices.hpp"

#include "pins.hpp"



// NEW: one row per device, in the same order as `enum Device`.
static const DeviceInfo table[DEV_COUNT] = {
    {i2c0, PIN_SDA_IMU, PIN_SCL_IMU, 0x68, 0, 12, 1u << 1},
    {i2c1, PIN_SDA_TEMP, PIN_SCL_TEMP, 0x48, 12, 2, 1u << 2},
    {i2c0, PIN_SDA_HALL, PIN_SCL_HALL, 0x35, 14, 6, 1u << 3},
    {i2c1, PIN_SDA_GPIO, PIN_SCL_GPIO, 0x21, 20, 1, 1u << 4},
    {i2c0, PIN_SDA_COLOR, PIN_SCL_COLOR, 0x10, 21, 10, 1u << 5},
    {i2c1, PIN_SDA_LED, PIN_SCL_LED, 0x30, 31, 24, 1u << 6}
};

const DeviceInfo *device_info(Device dev) {
    return &table[dev];
}