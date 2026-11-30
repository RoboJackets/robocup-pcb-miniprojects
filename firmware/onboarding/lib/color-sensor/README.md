# Color Sensor Driver Library for VEML3328

## Initialization
```c++
Color_Sensor sensor = Color_Sensor(uint8_t address, uint8_t i2c_number); 
sensor.init_color_sensor(); 
```

This creates a `Color_Sensor` sensor object with the input parameters:
- Address: The I2C address you think it's on (VEML3328 uses 0x10 as the slave addres)
- i2c_number: The I2C bus (0 or 1) you want to use

## Usage
In your main.cpp use it like so
```c++
if(!sensor.read_sensor_stream()); // ERROR 
```
To actually make I2C calls to the sensor

```c++
uint16_t values[5];
sensor.read_all_values(values); 
```
The above is an example of getting all values of the sensor

All units will be in whatever it gives you. This is meant to be the bare minimum for the miniproject.

## Errors
If anything returns false, check the doxygen comments for what tf went wrong 