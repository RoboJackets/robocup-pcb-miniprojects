/**
 * @file sensors.hpp
 * @brief Owns the six I2C devices and reads whichever one the board is acting as.
 *
 * Only the selected device is kept awake; the others are put in their
 * lowest-power mode so the board isn't burning current on sensors nobody reads.
 *
 * Runs on core 1. Every I2C access goes through i2c_bus::BusLock.
 */
#pragma once

#include <cstdint>

#include "board_config.hpp"
#include "packet.hpp"

namespace sensors {

/// Latest data from the selected device. Only the field for that device is meaningful.
struct Sample {
    packet::ImuData imu;
    int16_t temperature;       // LM75 raw, degC * 256
    packet::HallData hall;
    uint8_t gpio;              // TCA9534 inputs, raw (switch ON = 0)
    packet::ColorData color;
    packet::Rgb leds[packet::kLedCount];  // what the LED driver is showing
};

/// Probe every device and put them all to sleep. Call once before using the others.
void init();

/// Power up + configure a device so it can be read. Returns false if it didn't answer.
bool wake(board::Device device);

/// Put a device back into its low-power state.
void sleep(board::Device device);

/// Read the device's data into its field of `out`.
bool read(board::Device device, Sample &out);

/// LED controller role: show these colors. Updates out.leds on success.
bool showLeds(const packet::Rgb (&colors)[packet::kLedCount], Sample &out);

/// How often a device is worth reading (roughly its update rate).
uint32_t readPeriodMs(board::Device device);

}  // namespace sensors
