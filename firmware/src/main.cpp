/**
 * @file main.cpp
 * @brief Fulgora sensor-suite firmware entry point (core 0).
 *
 * Core 0: SPI daisy chain. Waits for a packet from the previous board, adds the
 *         latest data from whichever device the board is acting as, sets that
 *         device's Board ID bit, and forwards the packet to the next board.
 *         Only writes after an input packet, but always uses the most recent data.
 * Core 1: reads the selected device and runs the button/LED UI (see core1.cpp).
 *
 * Test-source mode (CMake option FULGORA_SPI_TEST_SOURCE=ON):
 *   Sends a generated test packet out of SPI1 every 200 ms and prints packets received on SPI0.
 *   Used for testing without the PCB: one Pico in loopback, or two Picos in a ring.
 */
#include <cstdio>

#include "board_config.hpp"
#include "core1.hpp"
#include "daisy_chain.hpp"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "i2c_bus.hpp"
#include "packet.hpp"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "sensors.hpp"
#include "shared_state.hpp"

namespace {

constexpr uint32_t kStatusPeriodMs = 1000;
constexpr uint32_t kConfigPeriodMs = 10000;
#ifdef FULGORA_SPI_TEST_SOURCE
constexpr uint32_t kTestSendPeriodMs = 200;
#endif

#ifdef FULGORA_BOARD
constexpr const char *kTarget = "Fulgora PCB";
#else
constexpr const char *kTarget = "Raspberry Pi Pico (dev)";
// on the PCB the LEDs belong to the UI, so the heartbeat is Pico-only (GPIO25)
constexpr uint kHeartbeatPin = PICO_DEFAULT_LED_PIN;
#endif

void printConfig() {
    printf("\n=== %s%s ===\n", kTarget,
#ifdef FULGORA_SPI_TEST_SOURCE
           " [SPI TEST SOURCE]"
#else
           ""
#endif
    );
    printf("SPI IN : spi%u  RX=%u CSn=%u SCK=%u TX=%u (slave)\n", board::kSpiIn.instance, board::kSpiIn.rx,
           board::kSpiIn.csn, board::kSpiIn.sck, board::kSpiIn.tx);
    printf("SPI OUT: spi%u  RX=%u CSn=%u SCK=%u TX=%u (master)\n", board::kSpiOut.instance, board::kSpiOut.rx,
           board::kSpiOut.csn, board::kSpiOut.sck, board::kSpiOut.tx);
    printf("SPI    : %lu Hz, mode 3, %u-byte packets\n", static_cast<unsigned long>(board::kSpiBaudHz),
           static_cast<unsigned>(packet::kSize));
    printf("UI     : BTN1 = next device, BTN2 = previous, LEDs = device number in binary\n");
}

// once at boot, before core 1 starts using the bus
void scanDevices() {
    printf("I2C scan:\n");
    for (uint8_t i = 0; i < board::kDeviceCount; ++i) {
        const auto device = static_cast<board::Device>(i);
        const auto &d = board::device(device);
        printf("  %u. I2C%u SDA=%2u SCL=%2u 0x%02X %-18s %s\n", i + 1, d.instance, d.sda, d.scl, d.address,
               d.name, i2c_bus::probe(device) ? "OK" : "--");
    }
}

#ifdef FULGORA_SPI_TEST_SOURCE
void printPacket(const char *label, const packet::Packet &p) {
    printf("%s ids=0x%02X gpio=0x%02X temp=%d\n", label, p.boardIds(), p.gpioInputs(), p.temperature());
}
#else
// add our data to the incoming packet and pass it on
void handleIncoming(packet::Packet &pkt) {
    if (shared::role() == board::Device::LedController) {
        // TODO: confirm with mentor what the LED role should do. For now it shows the
        // colors from the incoming packet and reports back what it's actually showing.
        packet::Rgb colors[packet::kLedCount];
        for (uint8_t i = 0; i < packet::kLedCount; ++i) colors[i] = pkt.led(i);
        shared::requestLeds(colors);
        __sev();  // wake core 1 to apply them
    }

    // no valid reading yet -> forward unchanged (without our bit) so the chain keeps working
    shared::fillPacket(pkt);
    daisy_chain::send(pkt);
}
#endif

bool due(absolute_time_t &deadline, uint32_t period_ms) {
    if (absolute_time_diff_us(get_absolute_time(), deadline) > 0) return false;
    deadline = make_timeout_time_ms(period_ms);
    return true;
}

absolute_time_t earliest(absolute_time_t a, absolute_time_t b) {
    return absolute_time_diff_us(a, b) > 0 ? a : b;
}

}  // namespace

int main() {
    stdio_init_all();

#ifndef FULGORA_BOARD
    gpio_init(kHeartbeatPin);
    gpio_set_dir(kHeartbeatPin, GPIO_OUT);
    bool heartbeat = false;
#endif

    i2c_bus::init();
    shared::init();
    sensors::init();

    printConfig();
    scanDevices();

    daisy_chain::init();
    multicore_launch_core1(core1::main);

    absolute_time_t next_status = get_absolute_time();
    absolute_time_t next_config = make_timeout_time_ms(kConfigPeriodMs);
#ifdef FULGORA_SPI_TEST_SOURCE
    absolute_time_t next_test = get_absolute_time();
    uint16_t test_counter = 0;
#endif

    packet::Packet pkt;

    while (true) {
        if (due(next_config, kConfigPeriodMs)) printConfig();

#ifdef FULGORA_SPI_TEST_SOURCE
        // pretend to be the debug input board. counter goes in the temp field so packets are easy to tell apart
        if (due(next_test, kTestSendPeriodMs)) {
            packet::Packet test;
            test.setBoardId(packet::BoardId::DebugInput);
            test.setTemperature(static_cast<int16_t>(test_counter++));
            daisy_chain::send(test);
        }
        if (daisy_chain::receive(pkt)) printPacket("RX", pkt);
#else
        if (daisy_chain::receive(pkt)) handleIncoming(pkt);
#endif

        if (due(next_status, kStatusPeriodMs)) {
            const daisy_chain::Stats s = daisy_chain::stats();
            board::Device role;
            sensors::Sample sample;
            const bool valid = shared::snapshot(role, sample);
            printf("SPI rx=%lu bad=%lu overwritten=%lu tx=%lu | role %u %s %s\n",
                   static_cast<unsigned long>(s.received), static_cast<unsigned long>(s.bad_frames),
                   static_cast<unsigned long>(s.overwritten), static_cast<unsigned long>(s.sent),
                   static_cast<unsigned>(role) + 1, board::device(role).name, valid ? "" : "(no data)");
#ifndef FULGORA_BOARD
            heartbeat = !heartbeat;
            gpio_put(kHeartbeatPin, heartbeat);
#endif
        }

        // sleep until the next timer, the CS interrupt wakes us early when a packet comes in
        absolute_time_t wake_at = earliest(next_status, next_config);
#ifdef FULGORA_SPI_TEST_SOURCE
        wake_at = earliest(wake_at, next_test);
#endif
        best_effort_wfe_or_timeout(wake_at);
    }
}
