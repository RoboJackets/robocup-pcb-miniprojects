#include "color_sensor.hpp"


bool Color_Sensor::read_all_values(uint16_t* colors) {
    if (colors == nullptr) {
        return false; 
    }
    colors[0] = this->current_results.c;
    colors[1] = this->current_results.r;
    colors[2] = this->current_results.g;
    colors[3] = this->current_results.b;
    colors[4] = this->current_results.ir;
    return true; 
}
bool Color_Sensor::read_c(uint16_t* c) {
    if (c == nullptr) {
        return false; 
    }
    *c = this->current_results.c;
    return true; 
}
bool Color_Sensor::read_r(uint16_t* r) {
    if (r == nullptr) {
        return false;
    }
    *r = this->current_results.r;
    return true;
}
bool Color_Sensor::read_g(uint16_t* g) {
    if (g == nullptr) {
        return false;
    }
    *g = this->current_results.g;
    return true;
}
bool Color_Sensor::read_b(uint16_t* b) {
    if (b == nullptr) {
        return false;
    }
    *b = this->current_results.b;
    return true;
}
bool Color_Sensor::read_ir(uint16_t* ir) {
    if (ir == nullptr) {
        return false;
    }
    *ir = this->current_results.ir;
    return true;
}
Color_Sensor::Color_Sensor() : Color_Sensor(SLAVE_ADDR) {}
Color_Sensor::Color_Sensor(uint8_t addr, uint8_t i2c_instance) : _address(addr) {
    this->current_results = Color_Sensor_Result();
    this->i2c = (i2c_instance == 0) ? i2c0 : i2c1;
}
bool Color_Sensor::init_color_sensor() {
    if (_address != SLAVE_ADDR) {
        return false; 
    }
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0xFFFF, 0x0000);
}
bool Color_Sensor::shutdown_color_sensor() {
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x8001, 0x8001);
}
bool Color_Sensor::enable_color_sensor() {
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0xFFFF, 0x0000);
}
bool Color_Sensor::set_digital_gain(uint8_t gain) {
    uint16_t gain_set = 0;
    switch(gain) {
        case 0:
            gain_set = 0x0000; 
            break;
        case 1:
            gain_set = 0x1000; 
            break;
        case 2:
            gain_set = 0x2000; 
            break;
        default:
            return false; 
    }
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x3000, gain_set);
}
bool Color_Sensor::set_gain(uint8_t gain) {
    uint16_t gain_set = 0;
    switch(gain) {
        case 0:
            gain_set = 0x0000; 
            break;
        case 1:
            gain_set = 0x0400; 
            break;
        case 2:
            gain_set = 0x0800; 
            break;
        case 3:
            gain_set = 0x0C00; 
            break;
        default:
            return false; 
    }
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x0C00, gain_set);
}
bool Color_Sensor::set_integration_time(uint8_t time) {
    uint16_t time_set = 0;
    switch(time) {
        case 0:
            time_set = 0x0000; 
            break;
        case 1:
            time_set = 0x0010; 
            break;
        case 2:
            time_set = 0x0020; 
            break;
        case 3:
            time_set = 0x0030; 
            break;
        default:
            return false; 
    }
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x0030, time_set);
}
bool Color_Sensor::sensitivity_adjustment(uint8_t adjustment) {
    uint16_t adjustment_set = 0;
    switch(adjustment) {
        case 0:
            adjustment_set = 0x0000; 
            break;
        case 1:
            adjustment_set = 0x0040; 
            break;
        default:
            return false; 
    }
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x0040, adjustment_set);
}
bool Color_Sensor::set_force_mode(bool force) {
    uint16_t force_set = force ? 0x0008 : 0x0000; 
    return this->write_field(DEVICE_CONFIG_CMD_CODE, 0x0008, force_set);
}
bool Color_Sensor::read_byte(uint8_t address, uint8_t *data) {
    return this->read_bytes(address, 1, data); 
}
bool Color_Sensor::read_bytes(uint8_t address, uint8_t length, uint8_t *data) {
    // Check read protocol 
    if (i2c_write_blocking(i2c, _address, &address, 1, true) != 1) return false;
    return i2c_read_blocking(i2c, _address, data, length, false) == length;
}
bool Color_Sensor::write_byte(uint8_t address, uint8_t data) {
    return this->write_bytes(address, 1, &data);
}
bool Color_Sensor::write_bytes(uint8_t address, uint8_t length, uint8_t *data) {
    if(length > 8) {
        return false; 
    }

    uint8_t buf[length + 1];
    buf[0] = address;

    for (uint8_t i = 0; i < length; i++) {
        buf[i+1] = data[i];
    }

    return i2c_write_blocking(i2c, _address, buf, length + 1, false) == length + 1; 
}
bool Color_Sensor::write_bit(uint8_t address, uint8_t bit, uint8_t data) {
    uint8_t b;
    if (!this->read_byte(address, &b)) {
        return false; 
    }
    b = (b & ~(1 << bit)) | ((data & 1) << bit);
    return this->write_byte(address, b);
}
bool Color_Sensor::write_field(uint8_t address, uint16_t mask, uint16_t value) {
    uint8_t b[2];
    if (!this->read_bytes(address, 2, b)) {
        return false; 
    }
    b[0] = (b[0] & ~mask) | (value & mask);
    b[1] = (b[1] & ~(mask >> 8)) | ((value >> 8) & (mask >> 8));
    return this->write_bytes(address, 2, b);
}
int16_t Color_Sensor::merge_msb_lsb(uint8_t high, uint8_t low) {
    // Shift high 8 bits over and then add it to low
    return (int16_t)(high << 8 | low); 
}
bool Color_Sensor::read_cmd_code(uint8_t cmd_code, uint16_t* value) {
    if (value == nullptr) {
        return false; 
    }
    uint8_t b[2];
    if (!this->read_bytes(cmd_code, 2, b)) {
        return false; 
    }
    *value = this->merge_msb_lsb(b[1], b[0]);
    return true; 
}
bool Color_Sensor::read_sensor_stream() {
    uint16_t values[5];
    if (!this->read_cmd_code(C_CMD_CODE, &values[0])) {
        return false;
    }
    if (!this->read_cmd_code(R_CMD_CODE, &values[1])) {
        return false;
    }
    if (!this->read_cmd_code(G_CMD_CODE, &values[2])) {
        return false;
    }
    if (!this->read_cmd_code(B_CMD_CODE, &values[3])) {
        return false;
    }
    if (!this->read_cmd_code(IR_CMD_CODE, &values[4])) {
        return false;
    }
    this->current_results = Color_Sensor_Result(values[0], values[1], values[2], values[3], values[4]); 
    return true; 
}