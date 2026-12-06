#include "core0.hpp"

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "pins.hpp"
#include "shared.hpp"
#include <string.h> // memcpy


// ---- internal helpers (only used in this file) ----

// Wait for one full packet from the previous board.
static bool spi_in_receive(uint8_t packet[PACKET_LEN]) {
    while (!gpio_get(PIN_SPI_IN_CSN)) {
        tight_loop_contents();
    }

    while (spi_is_readable(spi0)) {
        (void) spi_get_hw(spi0)->dr;
    }

    spi_read_blocking(spi0, 0, packet, PACKET_LEN);

    if (packet[PACKET_ID_BYTE] == 0) {
        return false;
    }
    return true;
}

static void packet_fill(uint8_t packet[PACKET_LEN], Device dev) {
    uint8_t data[MAX_SECTION_LEN];
    shared_get_sample(dev, data); // most recent reading
    memcpy(packet + device_info(dev)->pkt_offset, data, device_info(dev)->pkt_len);
    packet[PACKET_ID_BYTE] |= device_info(dev)->id_bit;
}

// Send the packet to the next board.
static void spi_out_send(const uint8_t packet[PACKET_LEN]) {
    gpio_put(PIN_SPI_OUT_CSN, 0); // CS low
    spi_write_blocking(spi1, packet, PACKET_LEN); // send 56 bytes
    gpio_put(PIN_SPI_OUT_CSN, 1); // CS high
}

// ---- public ----
void core0_init(void) {
    // TODO: spi_init / spi_set_format / spi_set_slave / gpio_set_function for both ports

    // SP0 (Slave)
    spi_init(spi0, SPI_BAUD_HZ); // turn on spi0 at 1 MHz
    spi_set_format(spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST); // Settings, Mode 3
    spi_set_slave(spi0, true); // slave

    gpio_set_function(PIN_SPI_IN_SCK, GPIO_FUNC_SPI); // clock
    gpio_set_function(PIN_SPI_IN_MOSI, GPIO_FUNC_SPI); // data come in
    gpio_set_function(PIN_SPI_IN_MISO, GPIO_FUNC_SPI); // data come out
    gpio_set_function(PIN_SPI_IN_CSN, GPIO_FUNC_SPI); // chip select

    // SP1 (Master)
    spi_init(spi1, SPI_BAUD_HZ); // turn on spi1 at 1 MHz
    spi_set_format(spi1, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST); // Settings, Mode 3
    spi_set_slave(spi1, false); // master

    gpio_set_function(PIN_SPI_OUT_SCK, GPIO_FUNC_SPI); // clock
    gpio_set_function(PIN_SPI_OUT_MOSI, GPIO_FUNC_SPI); // data come out
    gpio_set_function(PIN_SPI_OUT_MISO, GPIO_FUNC_SPI); // data come in

    gpio_init(PIN_SPI_OUT_CSN);
    gpio_set_dir(PIN_SPI_OUT_CSN, GPIO_OUT);
    gpio_put(PIN_SPI_OUT_CSN, 1);
}

void core0_main(void) {
    uint8_t packet[PACKET_LEN];
    while (true) {
        if (!spi_in_receive(packet)) {
            continue;
        }
        Device dev = shared_get_selected();
        if (dev == DEV_LED) {
            // LED board: the LED bytes are commands for us, not sensor data.
            // Hand them to core 1, which writes them to the LED driver.
            // packet_fill() then copies the same bytes back (pass-through).
            shared_publish(DEV_LED, packet + device_info(DEV_LED)->pkt_offset);
        }
        packet_fill(packet, dev);
        spi_out_send(packet);
    }
}
