#pragma once

#include "hall_effect.hpp"
#include "../../lib/TempSensor/TempSensor.hpp"
#include "../../lib/color-sensor/include/color_sensor.hpp" 
#include "../../lib/IMU/IMU.hpp"
#include "../../lib/LEDController/LEDController.hpp"
#include "../../lib/tca9534/tca9534.hpp" // GPIO XPAND

uint8_t colorSensorValue[10];
uint8_t hallSensorValue[6];
uint8_t temperatureSensorValue[2]; 
uint8_t imuSensorValues[12]; // 6 for accel, 6 for gyro
uint8_t gpioExpanderValue[1]; // 1 byte for 8 GPIO pins
uint8_t ledControllerValue[24]; // 24 bytes for 24 LEDs

// CHECK I2C BUSES
TempSensor tempSensor(i2c0, 0x48);
Color_Sensor colorSensor(0x29, 0);
Hall_Effect hallSensor(0x35, TMAG_TYPE::A2, 0, 16, 17);
LEDController ledController(i2c0, LEDControllerAddress::AD_GND); 
tca9534::Tca9534 gpioExpander(i2c0, 0x20); // Use default timeout of 1000us

bool initSensors();
bool readColorSensor(); 
bool readHallSensor();
bool readTemperatureSensor();
bool readIMU();
bool readGPIO();
bool readLED();
uint8_t* splitSB(uint16_t value);

// LED Weirdness
// Let's do green -> blue -> red pattern 
uint8_t leds[24] = {
    0, 255, 0, // LED 1
    0, 0, 255, // LED 2
    255, 0, 0, // LED 3
    0, 255, 0, // LED 4
    0, 0, 255, // LED 5
    255, 0, 0, // LED 6
    0, 255, 0, // LED 7
    0, 0, 255, // LED 8
};
bool hasWrittenLEDs = false;