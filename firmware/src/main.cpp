#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"
#include "pico/multicore.h"

//I2C Device headers
#include "LEDController.hpp"
#include "TempSensor.hpp"
#include "tca9534.hpp"
#include "imu.hpp"
#include "hall_effect.hpp"
#include "color_sensor.hpp"

//SPI Bus header
#include "DaisyBus.hpp"

//SPI communication buffer and mutex
uint8_t buffer[56] = {};
mutex_t b_mutex;
semaphore_t packet_recieved;
semaphore_t packet_sent;
DaisyBus daisyBus(buffer, 56, b_mutex);

// I2C defines, needs to be in main for all i2c devices to be supported on
//TODO: need to check ports on RP2040
#define I2C_PORT i2c0
#define I2C_SDA 8
#define I2C_SCL 9

//I2C Device instantiations
LEDController led_controller(I2C_PORT, LEDControllerAddress::AD_GND);
TempSensor temp_sensor(I2C_PORT);
tca9534::Tca9534 gpio_expander(I2C_PORT);
//no class for imu
Hall_Effect hall_effect = Hall_Effect();
Color_Sensor color_sensor = Color_Sensor();

//Interface defines, buttons and LEDs
//TODO: check pin numbers
#define BUTTON_1 16
#define BUTTON_2 17
#define LED_1 18
#define LED_2 19
#define LED_3 20

//Device enumeration for interface
enum Devices : uint8_t {
    NONE, 
    IMU,
    TEMPERATURE,
    HALLEFFECT,
    GPIOEXPANDER,
    COLOR,
    LEDCONTROLLER
};

//Current device selection, default to NONE
static Devices curDevice = Devices::NONE;

//device scroll function for interface
void device_scroll(uint gpio, uint32_t events) {
    //scroll up in devices
    if (gpio == BUTTON_1 && events & GPIO_IRQ_EDGE_RISE) {
        curDevice = static_cast<Devices>((((uint8_t) curDevice) + 1) % 7);
    }

    //scroll down in devices
    if (gpio == BUTTON_2 && events & GPIO_IRQ_EDGE_RISE) {
        curDevice = static_cast<Devices>((((uint8_t) curDevice) - 1) % 7);
    }

    //update the LEDs to current device selection
    if (gpio == BUTTON_1 || gpio == BUTTON_2) {
        gpio_put(LED_1, ((uint8_t) curDevice) & 0x01);
        gpio_put(LED_2, (((uint8_t) curDevice) >> 1) & 0x01);
        gpio_put(LED_3, (((uint8_t) curDevice) >> 2) & 0x01);
    }
}

//core 1 stuff, contains i2c and interface functions
void core1_entry() {
    // I2C Initialisation. Using it at 1MHz
    i2c_init(I2C_PORT, 1000*1000);
    
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);

    //Device initalization
    led_controller.setConfigs(PowerControl(), PhaseDelay(), SpreadSpectrum());
    imu_init(I2C_PORT, IMU_ADDR_DEFAULT);
    //temp sensor does not have an init
    gpio_expander.init();
    hall_effect.init_hall_effect();
    color_sensor.init_color_sensor();

    //Interface button and LEDs intializations
    gpio_init(LED_1);
    gpio_set_dir(LED_1, GPIO_OUT);
    gpio_init(LED_2);
    gpio_set_dir(LED_2, GPIO_OUT);
    gpio_init(LED_3);
    gpio_set_dir(LED_3, GPIO_OUT);

    gpio_init(BUTTON_1);
    gpio_set_dir(BUTTON_1, GPIO_IN);
    gpio_pull_up(BUTTON_1);

    gpio_init(BUTTON_2);
    gpio_set_dir(BUTTON_2, GPIO_IN);
    gpio_pull_up(BUTTON_2);
    
    //set callback for interface
    gpio_set_irq_enabled_with_callback(BUTTON_1, GPIO_IRQ_EDGE_FALL, true, &device_scroll);
    gpio_set_irq_enabled(BUTTON_2, GPIO_IRQ_EDGE_RISE, true);

    //Device usage
    while (true) {
        //wait for packet to be recieved
        sem_acquire_blocking(&packet_recieved);

        //enter mutex to prevent race conditions with SPI bus
        mutex_enter_blocking(&b_mutex);

        //read the current device and write to the buffer
        switch (curDevice) {
            case IMU: 
                imu_read_raw(buffer);
                break;
            case TEMPERATURE: 
                temp_sensor.readTemp(&buffer[12]);
                break; 
            case HALLEFFECT: 
                hall_effect.read_sensor_stream();
                memcpy(&buffer[14], &hall_effect.current_results, sizeof(hall_effect.current_results));
                break; 
            case GPIOEXPANDER: 
                gpio_expander.readInputs(buffer[20]);
                break; 
            case COLOR: {
                uint16_t color_sensor_result[5] = {};
                color_sensor.read_all_values(color_sensor_result);
                memcpy(&buffer[21], color_sensor_result, sizeof(color_sensor_result));
                break; 
            }
            case LEDCONTROLLER: 
                led_controller.write_led(*reinterpret_cast<uint8_t(*)[24]>(&buffer[31]));
                break;
            case NONE:
            default: 
                //do nothing
                break;
        }

        //exit mutex and release the packet sent semaphore
        mutex_exit(&b_mutex);
        sem_release(&packet_sent);
    }    
}

int main()
{
    // Initialize chosen serial port
    stdio_init_all();

    // Initialize mutex and semaphores
    daisyBus.initializeSPI();
    mutex_init(&b_mutex);
    sem_init(&packet_recieved, 0, 1);
    sem_init(&packet_sent, 0, 1);

    // Launch Core 1, contains i2c and interface functions, to handle device communication
    multicore_launch_core1(core1_entry);

    while (true) {
        //recieve packet (blocking)
        daisyBus.recieve_packet();

        //tell core1 that a packet has been recieved and it can process it
        sem_release(&packet_recieved);

        //wait for core1 to finish processing the packet
        sem_acquire_blocking(&packet_sent);

        //send the processed packet to the next device (blocking)
        daisyBus.transmit_packet();        
    }
}
