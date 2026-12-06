#include "DaisyBus.hpp"

DaisyBus::DaisyBus(uint8_t *shared_buffer, uint8_t transfer_length, mutex_t &b_mutex_) 
 : b_mutex_(b_mutex_), shared_buffer(shared_buffer), t_length(transfer_length)
{}

int8_t DaisyBus::initializeSPI()
{
    spi_init(SPI_MASTER, SPI_BAUDRATE);

    gpio_set_function(SPI0_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI0_TX, GPIO_FUNC_SPI);
    gpio_set_function(SPI0_RX, GPIO_FUNC_SPI);
    gpio_set_function(SPI0_CS, GPIO_FUNC_SPI);

    spi_set_format(
        SPI_MASTER,
        M_BIT_TRANSFER,
        M_CPOL,
        M_CPHA,
        SPI_MSB_FIRST
    );

    spi_init(SPI_SLAVE, SPI_BAUDRATE);

    spi_set_slave(spi1, true);

    gpio_set_function(SPI1_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI1_TX, GPIO_FUNC_SPI);
    gpio_set_function(SPI1_RX, GPIO_FUNC_SPI);
    gpio_set_function(SPI1_CS, GPIO_FUNC_SPI);

    spi_set_format(
        SPI_SLAVE,
        S_BIT_TRANSFER,
        S_CPOL,
        S_CPHA,
        SPI_MSB_FIRST
    );
    return 0;
}

int8_t DaisyBus::recieve_packet()
{
    mutex_enter_blocking(&b_mutex_);
    spi_read_blocking(SPI_SLAVE, 0x00, shared_buffer, t_length);
    mutex_exit(&b_mutex_);
    return 0;
}

int8_t DaisyBus::transmit_packet()
{
    mutex_enter_blocking(&b_mutex_);
    spi_write_blocking(SPI_MASTER, shared_buffer, t_length);
    mutex_exit(&b_mutex_);
    return 0;
}
