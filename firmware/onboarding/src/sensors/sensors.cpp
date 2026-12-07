#include "sensors.hpp"

bool readTemperatureSensor() {
    uint8_t temp[2];
    if (!tempSensor.readTemp(temp)) {
        return false;
    }
    temperatureSensorValue[0] = temp[0];
    temperatureSensorValue[1] = temp[1];
    return true;
}

bool initSensors() {
    // Temp Sensor doesn't need to be read
    if (!colorSensor.init_color_sensor()) {
        return false;
    }
    if (!hallSensor.init_hall_effect()) {
        return false;
    }
    if (ledController.setConfigs(PowerControl(), PhaseDelay(), SpreadSpectrum()) == -1) {
        return false;
    }
    if (gpioExpander.init() != tca9534::Status::Ok) {
        return false;
    }
    if (!imu_init(i2c0, 0x68)) {
        return false;
    }
    return true;
}

bool readColorSensor() {
    if (!colorSensor.read_sensor_stream()) {
        return false;
    }
    // C, R, G, B, IR
    uint16_t data[5];
    colorSensor.read_all_values(data);

    for (int i = 0; i < 5; i++) {
        uint8_t* bytes = splitSB(data[i]);
        colorSensorValue[i * 2] = bytes[0];
        colorSensorValue[i * 2 + 1] = bytes[1];
    }
    
    return true;
}

bool readGPIO() {
    uint8_t gpio;
    if (gpioExpander.readInputs(gpio) != tca9534::Status::Ok) {
        return false;
    }
    gpioExpanderValue[0] = gpio;
    return true;
}

bool readHallSensor() {
    if (!hallSensor.read_sensor_stream()) {
        return false;
    }
    // X, Y, Z
    uint16_t data[3];
    data[0] = hallSensor.current_results.x;
    data[1] = hallSensor.current_results.y;
    data[2] = hallSensor.current_results.z;
    
    for (int i = 0; i < 3; i++) {
        uint8_t* bytes = splitSB(data[i]);
        hallSensorValue[i * 2] = bytes[0];
        hallSensorValue[i * 2 + 1] = bytes[1];
    }

    return true;
}

bool readIMU() {
    return imu_read_raw(imuSensorValues);
}
bool readLED() {
    if(!hasWrittenLEDs) {
        if (ledController.write_led(leds) == -1) {
            return false;
        }
        hasWrittenLEDs = true;
    }
    return true;
}
uint8_t* splitSB(uint16_t value) {
    static uint8_t bytes[2];
    bytes[0] = (value >> 8) & 0xFF; // MSB
    bytes[1] = value & 0xFF;        // LSB
    return bytes;
}