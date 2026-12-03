#pragma once

#include "hall_effect.hpp"
#include "../../lib/TempSensor/TempSensor.hpp"
#include "../../lib/color-sensor/include/color_sensor.hpp" 
#include "../../lib/imu/imu.hpp"
#include "../../lib/LEDController/LEDController.hpp"
#include "../../lib/tca9534/tca9534.hpp" // GPIO XPAND

uint8_t colorSensorValue[10];
uint8_t hallSensorValue[6];
uint8_t temperatureSensorValue[2]; 
uint8_t imuSensorValues[12]; // 6 for accel, 6 for gyro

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
uint8_t* splitSB(uint16_t value);