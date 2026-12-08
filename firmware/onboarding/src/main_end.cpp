#include <stdio.h>
#include "pico/multicore.h" 
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "spi/spi.hpp"
#include "sensors/sensors.hpp"
#include "std/board.hpp"

uint8_t output[CLUB_BUF_LEN]; 

// SPI Core
void core_1_setup() {
    use_as_end_init(); 
}

// Sensor Core
void core_0_setup() {
    initSensors(); 
    // Set up debug buttons
    init_buttons(); 
    // Set up interrupts for buttons
    set_interrupts();
}

/**
 * @brief Core 1 loop -- Will be used for SPI 
 * 
 */
void core_1_main() {
    while (1) {
        // Do nothing, just wait for interrupts
    }
}

/**
 * @brief Core 0 loop -- Will be used for Sensors and Swapping 
 * 
 */
void core_0_main() {
  // Read sensor values
  while (1) {
    mutex_enter_blocking(&output_mutex);
    switch(getSensor(current_sensor)) {
      case SENSORS::HALL: {
        readHallSensor();
        for (int i = 0; i < HALL_LEN; i++) {
          data_buf[i] = hallSensorValue[i];
        }
        break;
      }
      case SENSORS::COLOR: {
        readColorSensor(); 
        for (int i = 0; i < COLOR_LEN; i++) {
          data_buf[i] = colorSensorValue[i];
        }     
        break;
      }
      case SENSORS::TEMP: {
        readTemperatureSensor(); 
        for (int i = 0; i < TEMP_LEN; i++) {
          data_buf[i] = temperatureSensorValue[i];
        }
        break;
      }
      case SENSORS::IMU: {
        readIMU(); 
        for (int i = 0; i < IMU_LEN; i++) {
          data_buf[i] = imuSensorValues[i];
        }
        break;
      }
      default:
        break;
    }    
    mutex_exit(&output_mutex);
  }
}

int main() {
  stdio_init_all();
  sleep_ms(10); 

  core_1_setup();
  core_0_setup(); 

  multicore_launch_core1(&core_1_main); 

  while (1) {
    core_0_main(); 
  }
}