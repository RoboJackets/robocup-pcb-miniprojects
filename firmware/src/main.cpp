#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"
#include "pico/multicore.h"
#include "LEDController.hpp"
#include "SPIBus.hpp"

#define DEBUG
#define DEBUG_SPI
//#define DEBUG_I2C
//#define DEBUG_LED
//#define DEBUG_RW
//#define DEBUG_CORE1

// I2C defines, needs to be in main for all i2c devices to be supported on
//TODO: need to check ports on RP2040
#define I2C_PORT i2c0
#define I2C_SDA 8
#define I2C_SCL 9

//Interface defines, buttons and LEDs
//TODO: check pin numbers
#define BUTTON_1 10
#define BUTTON_2 11
#define LED_1 12
#define LED_2 13
#define LED_3 14

enum Devices : uint8_t {
    NONE, 
    IMU,
    TEMPERATURE,
    HALLEFFECT,
    GPIOEXPANDER,
    COLOR,
    LEDCONTROLLER
};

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

//TODO: packet and buffer and mutex stuff
//placeholder buffer for devices
uint8_t buffer[56] = {};

#if defined(DEBUG_SPI) 
uint8_t testbuf[4] = {5, 8, 10, 4};
uint8_t testpack[4] = {1, 3, 2, 4};
mutex_t testmux;
SPIBus spibus(testpack, testbuf, 4, testmux);
bool sent = false;
#endif

//core 1 stuff, contains i2c and interface functions
void core1_entry() {
    #if defined(DEBUG_I2C) | !defined(DEBUG)

    // I2C Initialisation. Using it at 1MHz
    i2c_init(I2C_PORT, 1000*1000);
    
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);

    //Device initalization
    init_led(I2C_PORT, 0x00);
    init_imu(I2C_PORT, 0x00);
    init_color(I2C_PORT, 0x00);
    init_gpiox(I2C_PORT, 0x00);
    init_hall(I2C_PORT, 0x00);
    init_temp(I2C_PORT, 0x00);

    #endif

    #if defined(DEBUG_LED) | !defined(DEBUG)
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

    #endif

    #if !defined(DEBUG)

    //Device usage, TODO: see where mutex is needed
    while (true) {
        switch (curDevice) {
            case IMU: 
                read_imu(*reinterpret_cast<uint8_t(*)[12]>(&buffer[0]));
                break;
            case TEMPERATURE: 
                read_temp(*reinterpret_cast<uint8_t(*)[2]>(&buffer[12]));
                break; 
            case HALLEFFECT: 
                read_hall(*reinterpret_cast<uint8_t(*)[6]>(&buffer[14]));
                break; 
            case GPIOEXPANDER: 
                read_gpiox(*reinterpret_cast<uint8_t(*)[1]>(&buffer[20]));
                break; 
            case COLOR: 
                read_color(*reinterpret_cast<uint8_t(*)[10]>(&buffer[21]));
                break; 
            case LEDCONTROLLER: 
                write_led(*reinterpret_cast<uint8_t(*)[24]>(&buffer[31]));
                break; 
        }
    }
    #endif



    //debug starts here
    #ifdef DEBUG
    printf("core1 is active \n");

    //poll interval for debugging
    const uint64_t POLL_INTERVAL_US = 1000000; // 1000 ms (in microseconds)
    uint64_t last_poll_time = time_us_64();

    #ifdef DEBUG_SPI    
    spibus.read_blocking();

    printf("buffer: ");
    for (uint8_t i : testbuf) {
        printf(" %d", i);
    }
    printf("\n");

    printf("packet: ");
    for (uint8_t i : testpack) {
        printf(" %d", i);
    }
    printf("\n");
    #endif

    //initial code
    while (true) {
        uint64_t now = time_us_64();

        if (now - last_poll_time >= POLL_INTERVAL_US) {
            last_poll_time = now;

            //interval code
            printf("%llu ms: core1 is still active\n", now / 1000);

        }

        //non interval code
    }
    #endif
}

//TODO: Run SPI on core 0
int main()
{
    stdio_init_all();

    #ifdef DEBUG_SPI
    spibus.init();
    #endif

    #if defined(DEBUG_CORE1) | !defined(DEBUG)
    // Launch Core 1
    multicore_launch_core1(core1_entry);
    #endif

    //TODO: main code, possible while loop (polling)

    //SPI needs to recieve packet from previous board
    //Based on I2C device selected, needs to do operations to or from the packet
    //SPI needs to send packet to next board

    //debug starts here
    #ifdef DEBUG

    printf("core0 is active \n");

    //poll interval for debugging
    const uint64_t POLL_INTERVAL_US = 1000000; // 1000 ms (in microseconds)
    uint64_t last_poll_time = time_us_64();

    //initial code

    while (true) {        
        uint64_t now = time_us_64();

        #ifdef DEBUG_SPI
        if (now >= 20000000 && !sent) {
            printf("buffer: ");
            for (uint8_t i : testbuf) {
                printf(" %d", i);
            }
            printf("\n");

            printf("packet: ");
            for (uint8_t i : testpack) {
                printf(" %d", i);
            }
            printf("\n");

            spibus.write_blocking();
            sent = true;

        }
        #endif

        if (now - last_poll_time >= POLL_INTERVAL_US) {
            last_poll_time = now;

            //interval code
            printf("%llu ms: core0 is still active\n", now / 1000);
        }

        //non interval code
    }
    #endif
}
