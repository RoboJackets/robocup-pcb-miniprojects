#pragma once

#include "pico/types.h"
#include "hardware/i2c.h"

// Send R,G,B,C, IR (2 bytes each) = 10 bytes (21...30)

#define SLAVE_ADDR 0x10

/**
 * SENDS
 * 
 * SLAVE_ADDR | COMMAND CODE  (WRITE)
 * SLAVE_ADDR | DATA BYTE LOW | DATA BYTE HIGH (READ) 
 */

 /**
  * | Bits | Field | Values / Description |
  * |------|-------|-------------------------------|
  * | 15   | Power | Shutdown/Turn on Channel 1    |
  * | 14   | ALS   | Power on all channels         |
  * | 13:12| DG    | Digital Gain Set              |
  * | 11:10| Gain  | Gain Set                      |
  * | 9:7  | RES   |                               |
  * | 5:4  | IT    | Integration Time              |
  * | 3    | AF    | Auto Force Mode               |
  * | 2    | TRIG  | Measurement Completed?        |
  * | 1    | RES   |                               |
  * | 0    | SD0   | Shutdown Setting for Channel 2|
  */
#define DEVICE_CONFIG_CMD_CODE 0x00

#define C_CMD_CODE 0x04
#define R_CMD_CODE 0x05
#define G_CMD_CODE 0x06
#define B_CMD_CODE 0x07
#define IR_CMD_CODE 0x08

// Only low byte is used for these commands, high byte is ignored (low is 0x28)
#define ID_CMD_CODE 0x0C

class Color_Sensor_Result {
public:
    int16_t c = 0, r = 0, g = 0, b = 0, ir = 0;
    Color_Sensor_Result(
        int16_t c,
        int16_t r,
        int16_t g,
        int16_t b,
        int16_t ir
    ) : c(c), r(r), g(g), b(b), ir(ir) {}
    Color_Sensor_Result() = default;
};

/**
 * @brief Driver for VEML3328 Color Sensor
 * @author Topher Fontana
 * @date Fall 2026 
 */
class Color_Sensor {
public:
    Color_Sensor();
    Color_Sensor(uint8_t addr, uint8_t i2c_instance = 0); 

    /**
     * @brief Read all values from the color sensor and store them in the provided array
     * 
     * @param colors 0 = C, 1 = R, 2 = G, 3 = B, 4 = IR
     * @return true 
     * @return false 
     */
    bool read_all_values(uint16_t* colors);
    /**
     * @brief This function reads the clear value from the color sensor and stores it in the provided variable
     * 
     * @param c The clear value from the sensor
     * @return true 
     * @return false 
     */
    bool read_c(uint16_t* c);
    /**
     * @brief This function reads the red value from the color sensor and stores it in the provided variable
     * 
     * @param r The red value from the sensor
     * @return true 
     * @return false 
     */
    bool read_r(uint16_t* r);
    /**
     * @brief This function reads the green value from the color sensor and stores it in the provided variable
     * 
     * @param g The green value from the sensor
     * @return true 
     * @return false 
     */
    bool read_g(uint16_t* g);
    /**
     * @brief This function reads the blue value from the color sensor and stores it in the provided variable
     * 
     * @param b The blue value from the sensor
     * @return true 
     * @return false 
     */
    bool read_b(uint16_t* b);
    /**
     * @brief This function reads the infrared value from the color sensor and stores it in the provided variable
     * 
     * @param ir The infrared value from the sensor
     * @return true 
     * @return false 
     */
    bool read_ir(uint16_t* ir);

    /**
     * @brief Reads all values from the color sensor and stores them in the current_results object
     * 
     * @return true 
     * @return false 
     */
    bool read_sensor_stream(); 

    /**
     * @brief Initialize the color sensor (turn on all channels, set gain to 1x, set digital gain to 1x, set integration time to 100ms)
     * 
     * @return true 
     * @return false 
     */
    bool init_color_sensor();
    /**
     * @brief Shutdown the color sensor (turn off all channels)
     * 
     * @return true 
     * @return false 
     */
    bool shutdown_color_sensor();
    /**
     * @brief Enable the color sensor (turn on all channels)
     * 
     * @return true 
     * @return false 
     */
    bool enable_color_sensor();

    /**
     * @brief Set the gain object
     * 
     * @param gain Options are 1/2x (0), 1x (1), 2x (2), 4x (3)
     * @return true 
     * @return false 
     */
    bool set_gain(uint8_t gain);
    
    /**
     * @brief Set the digital gain object
     * 
     * @param gain Options are 1x (0), 2x (1), 4x (2)
     * @return true 
     * @return false 
     */
    bool set_digital_gain(uint8_t gain);

    /**
     * @brief Adjust the sensitivity of the color sensor
     * 
     * @param adjustment The sensitivity adjustment value 0 (highest) OR 1 (lowest)
     * @return true 
     * @return false 
     */
    bool sensitivity_adjustment(uint8_t adjustment);
    /**
     * @brief Set the integration time object
     * 
     * @param time The time adjustment value 50ms (0), 100ms (1), 200ms (2), 400ms (3)
     * @return true 
     * @return false 
     */
    bool set_integration_time(uint8_t time);
    /**
     * @brief Set the auto force mode 
     * 
     * @param force On or off
     * @return true 
     * @return false 
     */
    bool set_force_mode(bool force);

    Color_Sensor_Result current_results;
private:
    uint8_t _address = SLAVE_ADDR; 
    i2c_inst_t* i2c = i2c0;
    /**
     * @brief Convert MSB and LSB to actual values
     * 
     * @param high MSB Data
     * @param low LSB Data
     * @return The value 
     */
    int16_t merge_msb_lsb(uint8_t high, uint8_t low);
    /**
     * @brief Read from a given address
     * 
     * @param address The address to read from
     * @param data The output data 
     * @return True if the operation was successful
     */
    bool read_byte(uint8_t address, uint8_t *data);

    /**
     * @brief Read a number of bytes starting from an address
     * 
     * @param address The start address
     * @param length The number of bytes to read
     * @param data The buffer to store the output into
     * @return True if the operation was successful
     */
    bool read_bytes(uint8_t address, uint8_t length, uint8_t *data);

    /**
     * @brief write a byte to a given address 
     * 
     * @param address The address on the IMU to write to
     * @param data The data to write to the address
     * @return True if the operation was successful
     */
    bool write_byte(uint8_t address, uint8_t data);

    /**
     * @brief Write a number of bytes starting at a given address
     * 
     * @param address The address on the IMU to start writing to
     * @param length The number of bytes to write
     * @param data The data to write to the IMU
     * @return True if the operation was successful
     */
    bool write_bytes(uint8_t address, uint8_t length, uint8_t *data);

    /**
     * @brief Write to a given bit of an address provided
     * 
     * @param address The address to write to
     * @param bit The bit number to write to
     * @param data The data to write into the bit
     * @return True if the operation was successful
     */
    bool write_bit(uint8_t address, uint8_t bit, uint8_t data);
    /**
     * @brief Write to given bits of an address provided
     * 
     * @param address The address to write to
     * @param data The data to write into the bits MUST BE 8 IN LENGTH (Use -1 to not write to something+)
     * @return True if the operation was successful
     */
    bool write_bits(uint8_t address, uint8_t (&data)[8]);
    /**
     * @brief Write to a given field of an address provided
     * 
     * @param address The address to write to
     * @param mask The mask to write to (1's are written, 0's are not)
     * @param value The value to write into the field
     * @return true 
     * @return false 
     */
    bool write_field(uint8_t address, uint16_t mask, uint16_t value);
    /**
     * @brief Read a given channel from the color sensor and store it in the provided variable
     * 
     * @param channel 
     * @param value 
     * @return true 
     * @return false 
     */
    bool read_cmd_code(uint8_t channel, uint16_t* value);
};