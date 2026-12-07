/**
 * @file ui.hpp
 * @brief Two buttons + three LEDs for picking which device the board acts as.
 *
 *   BTN1 (GPIO6): next device      BTN2 (GPIO7): previous device
 *   LEDs show the selected device number (1-6) in binary, LED1 = bit 0:
 *
 *     1 IMU          001        4 GPIO expander   100   <- default
 *     2 Temperature  010        5 Color sensor    101
 *     3 Hall effect  011        6 LED controller  110
 *
 * Buttons are interrupt driven (no polling). The board has no RC debounce,
 * so each edge just restarts a quiet-time timer, and the level is only
 * trusted once the line has been stable for kDebounceMs.
 *
 * Everything here runs on core 1 (the button IRQ is registered there).
 */
#pragma once

#include <cstdint>

#include "board_config.hpp"

namespace ui {

constexpr uint32_t kDebounceMs = 20;

/// Debounce for one active-low button. Pure logic so it can be unit tested.
class Debouncer {
public:
    /// Called from the IRQ on any edge.
    void onEdge(uint32_t now_ms) {
        pending_ = true;
        last_edge_ms_ = now_ms;
    }

    /// Called from the main loop. `level` is the raw pin (true = high = released).
    /// Returns true once per confirmed press. If still settling, sets wait_ms to
    /// how long until it's worth checking again.
    bool service(bool level, uint32_t now_ms, uint32_t &wait_ms) {
        wait_ms = 0;
        if (!pending_) return false;

        const uint32_t quiet = now_ms - last_edge_ms_;
        if (quiet < kDebounceMs) {
            wait_ms = kDebounceMs - quiet;
            return false;
        }

        pending_ = false;
        const bool pressed = !level;
        const bool new_press = pressed && !held_;
        held_ = pressed;
        return new_press;
    }

    bool pending() const { return pending_; }

private:
    volatile bool pending_ = false;
    volatile uint32_t last_edge_ms_ = 0;
    bool held_ = false;
};

enum class Event : uint8_t { None, Next, Previous };

/// Set up button IRQs and LED pins. Call on core 1.
void init();

/// Handle any debounced button presses. Returns at most one event per call.
/// wait_ms is set when a button is still settling (0 = nothing pending).
Event poll(uint32_t &wait_ms);

/// Show the selected device on the 3 LEDs.
void show(board::Device device);

/// Step through the 6 devices with wrap-around.
constexpr board::Device step(board::Device d, Event e) {
    const uint8_t n = board::kDeviceCount;
    uint8_t i = static_cast<uint8_t>(d);
    if (e == Event::Next) i = static_cast<uint8_t>((i + 1) % n);
    if (e == Event::Previous) i = static_cast<uint8_t>((i + n - 1) % n);
    return static_cast<board::Device>(i);
}

static_assert(step(board::Device::LedController, Event::Next) == board::Device::Imu);
static_assert(step(board::Device::Imu, Event::Previous) == board::Device::LedController);

}  // namespace ui
