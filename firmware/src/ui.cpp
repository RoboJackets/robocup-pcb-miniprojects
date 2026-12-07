/**
 * @file ui.cpp
 * @brief Button interrupts, debounce and the device-number LEDs.
 */
#include "ui.hpp"

#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "pico/time.h"

namespace ui {

namespace {

Debouncer g_buttons[board::kButtonCount];

uint32_t nowMs() { return to_ms_since_boot(get_absolute_time()); }

// Shared IO_IRQ_BANK0 handler. It also runs for core 0's SPI chip-select IRQ when
// that core is interrupted, so only look at our own pins' events.
void onButtonEdge() {
    constexpr uint32_t kEdges = GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE;
    for (uint8_t i = 0; i < board::kButtonCount; ++i) {
        const uint pin = board::kButtonPins[i];
        const uint32_t events = gpio_get_irq_event_mask(pin) & kEdges;
        if (!events) continue;
        gpio_acknowledge_irq(pin, events);
        g_buttons[i].onEdge(nowMs());
    }
    __sev();
}

}  // namespace

void init() {
    for (uint8_t i = 0; i < board::kUserLedCount; ++i) {
        const uint pin = board::kUserLedPins[i];
        gpio_init(pin);
        gpio_put(pin, false);
        gpio_set_dir(pin, GPIO_OUT);
    }

    for (uint8_t i = 0; i < board::kButtonCount; ++i) {
        const uint pin = board::kButtonPins[i];
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_pull_up(pin);  // board has 10k externally, this only matters on a bare Pico
    }

    // registered from core 1, so the button IRQs land on core 1
    gpio_add_raw_irq_handler_masked((1u << board::kButtonPins[0]) | (1u << board::kButtonPins[1]), onButtonEdge);
    for (uint8_t i = 0; i < board::kButtonCount; ++i) {
        gpio_set_irq_enabled(board::kButtonPins[i], GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE, true);
    }
    irq_set_enabled(IO_IRQ_BANK0, true);
}

Event poll(uint32_t &wait_ms) {
    wait_ms = 0;
    Event result = Event::None;

    for (uint8_t i = 0; i < board::kButtonCount; ++i) {
        uint32_t wait = 0;
        // IRQs off so an edge can't land between reading and clearing the pending flag
        const uint32_t saved = save_and_disable_interrupts();
        const bool pressed = g_buttons[i].service(gpio_get(board::kButtonPins[i]), nowMs(), wait);
        restore_interrupts(saved);
        if (pressed && result == Event::None) result = (i == 0) ? Event::Next : Event::Previous;
        if (wait && (wait_ms == 0 || wait < wait_ms)) wait_ms = wait;
    }
    return result;
}

void show(board::Device device) {
    const uint8_t number = static_cast<uint8_t>(static_cast<uint8_t>(device) + 1);
    for (uint8_t i = 0; i < board::kUserLedCount; ++i) {
        gpio_put(board::kUserLedPins[i], (number >> i) & 1u);
    }
}

}  // namespace ui
