/**
 * @file core1.cpp
 * @brief Core 1 loop: UI events, reading the selected device, LED requests.
 */
#include "core1.hpp"

#include <cstdio>

#include "board_config.hpp"
#include "pico/time.h"
#include "sensors.hpp"
#include "shared_state.hpp"
#include "ui.hpp"

namespace core1 {

namespace {

using board::Device;

constexpr uint32_t kRetryMs = 1000;  // how often to retry a device that didn't answer

const char *nameOf(Device d) { return board::device(d).name; }

absolute_time_t earliest(absolute_time_t a, absolute_time_t b) {
    return absolute_time_diff_us(a, b) > 0 ? a : b;
}

bool due(absolute_time_t t) { return absolute_time_diff_us(get_absolute_time(), t) <= 0; }

}  // namespace

void main() {
    ui::init();

    Device role = shared::role();
    ui::show(role);

    sensors::Sample sample{};
    bool awake = sensors::wake(role);
    printf("[core1] acting as %s (%s)\n", nameOf(role), awake ? "ok" : "not responding");

    absolute_time_t next_read = get_absolute_time();

    while (true) {
        uint32_t settle_ms = 0;
        const ui::Event event = ui::poll(settle_ms);

        if (event != ui::Event::None) {
            sensors::sleep(role);
            role = ui::step(role, event);
            shared::setRole(role);
            ui::show(role);

            sample = sensors::Sample{};
            awake = sensors::wake(role);
            next_read = get_absolute_time();
            printf("[core1] acting as %s (%s)\n", nameOf(role), awake ? "ok" : "not responding");

            // LED role starts with everything off, publish that right away
            if (awake && role == Device::LedController) shared::publish(role, sample);
        }

        if (!awake && due(next_read)) {
            // keep retrying so a late-connected or hot-plugged sensor comes back
            awake = sensors::wake(role);
            if (awake && role == Device::LedController) shared::publish(role, sample);
            next_read = make_timeout_time_ms(awake ? 0 : kRetryMs);
        }

        if (awake) {
            if (role == Device::LedController) {
                packet::Rgb colors[packet::kLedCount];
                if (shared::takeLedRequest(colors) && sensors::showLeds(colors, sample)) {
                    shared::publish(role, sample);
                }
            } else if (due(next_read)) {
                if (sensors::read(role, sample)) shared::publish(role, sample);
                next_read = make_timeout_time_ms(sensors::readPeriodMs(role));
            }
        }

        // sleep until the next read, a button settling, a button edge (IRQ) or core 0's __sev()
        absolute_time_t wake_at = make_timeout_time_ms(kRetryMs);
        if (!awake || role != Device::LedController) wake_at = earliest(wake_at, next_read);
        if (settle_ms) wake_at = earliest(wake_at, make_timeout_time_ms(settle_ms));
        best_effort_wfe_or_timeout(wake_at);
    }
}

}  // namespace core1
