#pragma once

#include "pico/types.h"
#include "hardware/i2c.h"

/*
 * VEML3328 RGBCIR color sensor (datasheet: https://www.vishay.com/docs/84968/veml3328.pdf)
 *
 * The chip has fixed 16-bit registers ("command codes"):
 *
 *   | Code | Register | Meaning                                  |
 *   |------|----------|------------------------------------------|
 *   | 0x00 | CONF     | configuration (see below), R/W           |
 *   | 0x04 | C        | clear channel data, read-only            |
 *   | 0x05 | R        | red channel data, read-only              |
 *   | 0x06 | G        | green channel data, read-only            |
 *   | 0x07 | B        | blue channel data, read-only             |
 *   | 0x08 | IR       | infrared channel data, read-only         |
 *   | 0x0C | ID       | low byte = device ID 0x28, read-only     |
 *
 * Every register is sent LOW byte first:
 *   Write: [addr+W] [code] [low byte] [high byte]
 *   Read:  [addr+W] [code] [repeated start] [addr+R] [low byte] [high byte]
 *
 * CONF bits: 15 SD1, 14 SD_ALS, 13:12 DG, 11:10 GAIN, 6 SENS, 5:4 IT, 3 AF,
 * 2 TRIG, 0 SD0. At power-on SD1 = SD0 = 1 (shutdown); both must be 0 to measure.
 *
 * Basic use:
 *   (set up the I2C controller and pins first)
 *   Color_Sensor color(i2c0, COLOR_SENSOR_ADDRESS);
 *   if (color.init()) {
 *       ColorRaw c;
 *       color.read_all(&c);   // new values every integration time (50 ms by default)
 *   }
 */

#define COLOR_SENSOR_ADDRESS 0x10   // 7-bit address, fixed in the chip
#define COLOR_SENSOR_ID      0x28   // low byte of register 0x0C

// Command codes
#define COLOR_REG_CONF 0x00
#define COLOR_REG_C    0x04
#define COLOR_REG_R    0x05
#define COLOR_REG_G    0x06
#define COLOR_REG_B    0x07
#define COLOR_REG_IR   0x08
#define COLOR_REG_ID   0x0C

/**
 * @brief Integration time (CONF bits 5:4). Longer = more sensitive, slower updates.
 */
enum class ColorIntegrationTime : uint8_t {
    IT_50MS  = 0,   // default
    IT_100MS = 1,
    IT_200MS = 2,
    IT_400MS = 3,
};

/**
 * @brief One raw reading of all five channels (0-65535 counts each).
 */
struct ColorRaw {
    uint16_t r;
    uint16_t g;
    uint16_t b;
    uint16_t c;    // clear (no filter)
    uint16_t ir;   // infrared
};

/**
 * @brief Driver for VEML3328
 * @author Topher Fontana
 * @date Fall 2026
 */
class Color_Sensor {
public:
    /**
     * @brief Store the bus and address. Does not touch the bus.
     *
     * @param i2c The I2C controller (i2c0 or i2c1); set up its pins first
     * @param addr The 7-bit I2C address (always 0x10 for this chip)
     */
    Color_Sensor(i2c_inst_t *i2c, uint8_t addr = COLOR_SENSOR_ADDRESS);

    /**
     * @brief Check the device ID and power the sensor on with all channels
     * enabled (50 ms integration, gain x1, auto mode).
     *
     * The first valid data is ready one integration time later.
     *
     * @return True if the chip answered with ID 0x28 and accepted the config
     */
    bool init();

    /**
     * @brief Read R, G, B, C and IR raw counts.
     *
     * @param out Where to store the reading
     * @return True if the operation was successful
     */
    bool read_all(ColorRaw *out);

    /**
     * @brief Read one channel.
     *
     * @param command One of COLOR_REG_C / _R / _G / _B / _IR
     * @param value Where to store the raw count
     * @return True if the operation was successful
     */
    bool read_channel(uint8_t command, uint16_t *value);

    /**
     * @brief Change the integration time (keeps the other CONF bits).
     *
     * @param it The new integration time
     * @return True if the operation was successful
     */
    bool set_integration_time(ColorIntegrationTime it);

    /**
     * @brief Put the sensor in shutdown (SD1 = SD0 = 1) to save power.
     *        Call init() to power it on again.
     *
     * @return True if the operation was successful
     */
    bool shutdown();

private:
    i2c_inst_t *_i2c;
    uint8_t _address;

    /**
     * @brief Read one 16-bit register (low byte first on the bus)
     *
     * @param command The command code to read
     * @param value The output value
     * @return True if the operation was successful
     */
    bool read_word(uint8_t command, uint16_t *value);

    /**
     * @brief Write one 16-bit register (low byte first on the bus)
     *
     * @param command The command code to write
     * @param value The value to write
     * @return True if the operation was successful
     */
    bool write_word(uint8_t command, uint16_t value);

    /**
     * @brief Change only the bits in mask, keep the rest (read, modify, write)
     *
     * @param command The command code to change
     * @param mask The bits to change
     * @param value The new value of those bits (already shifted into place)
     * @return True if the operation was successful
     */
    bool write_field(uint8_t command, uint16_t mask, uint16_t value);
};
