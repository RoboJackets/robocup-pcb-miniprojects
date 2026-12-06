#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"
#include "pico/mutex.h"
#include "pico/multicore.h"

#include <cstdint>
#include <cstring>

//Master SPI Pins
#define SPI_MASTER spi0
#define SPI0_SCK 2
#define SPI0_TX 3
#define SPI0_RX 4
#define SPI0_CS 5 

//Slave SPI Pins
#define SPI_SLAVE spi1
#define SPI1_SCK 10
#define SPI1_TX 11
#define SPI1_RX 12
#define SPI1_CS 13

//Baudrate
#define SPI_BAUDRATE 1'000'000

//Transfer length
#define M_BIT_TRANSFER 8
#define S_BIT_TRANSFER 8

//CPOL and CPHA
#define M_CPOL SPI_CPOL_1
#define M_CPHA SPI_CPHA_1
#define S_CPOL SPI_CPOL_1
#define S_CPHA SPI_CPHA_1

class DaisyBus {
    public:
    DaisyBus(uint8_t* shared_buffer, uint8_t transfer_length, mutex_t &b_mutex_);

    int8_t initializeSPI();
    int8_t recieve_packet();
    int8_t transmit_packet();

    private:
    mutex_t &b_mutex_;
    uint8_t* shared_buffer;
    uint8_t t_length;
};