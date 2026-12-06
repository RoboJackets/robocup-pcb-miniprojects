#include "color_sensor.hpp"

// CONF register fields (datasheet Table 1)
#define CONF_SD1        (1u << 15)
#define CONF_SD0        (1u << 0)
#define CONF_IT_SHIFT   4
#define CONF_IT_MASK    (0x3u << CONF_IT_SHIFT)

// All defaults (50 ms, gain x1, high sensitivity, auto mode, all channels on)
// with SD1 = SD0 = 0 -> powered on.
#define CONF_POWER_ON   0x0000

Color_Sensor::Color_Sensor(i2c_inst_t *i2c, uint8_t addr)
    : _i2c(i2c), _address(addr) {}

bool Color_Sensor::init() {
    uint16_t id;
    if (!this->read_word(COLOR_REG_ID, &id)) {
        return false;
    }
    if ((id & 0xFF) != COLOR_SENSOR_ID) {
        return false;   // something else answered at this address
    }
    return this->write_word(COLOR_REG_CONF, CONF_POWER_ON);
}

bool Color_Sensor::read_all(ColorRaw *out) {
    if (out == nullptr) {
        return false;
    }
    return this->read_word(COLOR_REG_R, &out->r) &&
           this->read_word(COLOR_REG_G, &out->g) &&
           this->read_word(COLOR_REG_B, &out->b) &&
           this->read_word(COLOR_REG_C, &out->c) &&
           this->read_word(COLOR_REG_IR, &out->ir);
}

bool Color_Sensor::read_channel(uint8_t command, uint16_t *value) {
    if (value == nullptr || command < COLOR_REG_C || command > COLOR_REG_IR) {
        return false;
    }
    return this->read_word(command, value);
}

bool Color_Sensor::set_integration_time(ColorIntegrationTime it) {
    uint16_t bits = static_cast<uint16_t>(static_cast<uint16_t>(it) << CONF_IT_SHIFT);
    return this->write_field(COLOR_REG_CONF, CONF_IT_MASK, bits);
}

bool Color_Sensor::shutdown() {
    // Datasheet: SD1 and SD0 must both be 1 for shutdown
    return this->write_field(COLOR_REG_CONF, CONF_SD1 | CONF_SD0, CONF_SD1 | CONF_SD0);
}

bool Color_Sensor::read_word(uint8_t command, uint16_t *value) {
    // Send the command code, keep the bus (repeated start), then read 2 bytes
    if (i2c_write_blocking(_i2c, _address, &command, 1, true) != 1) {
        return false;
    }
    uint8_t buf[2];
    if (i2c_read_blocking(_i2c, _address, buf, 2, false) != 2) {
        return false;
    }
    *value = static_cast<uint16_t>(buf[0] | (buf[1] << 8));   // low byte first
    return true;
}

bool Color_Sensor::write_word(uint8_t command, uint16_t value) {
    uint8_t buf[3] = {
        command,
        static_cast<uint8_t>(value & 0xFF),   // low byte first
        static_cast<uint8_t>(value >> 8),
    };
    return i2c_write_blocking(_i2c, _address, buf, 3, false) == 3;
}

bool Color_Sensor::write_field(uint8_t command, uint16_t mask, uint16_t value) {
    uint16_t old;
    if (!this->read_word(command, &old)) {
        return false;
    }
    return this->write_word(command, static_cast<uint16_t>((old & ~mask) | (value & mask)));
}
