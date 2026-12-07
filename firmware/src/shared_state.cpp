/**
 * @file shared_state.cpp
 * @brief Mutex-protected data shared between core 0 and core 1.
 */
#include "shared_state.hpp"

#include "pico/mutex.h"

namespace shared {

namespace {

mutex_t g_lock;

board::Device g_role = board::Device::GpioExpander;  // our team's device by default
sensors::Sample g_sample{};
bool g_valid = false;

packet::Rgb g_led_request[packet::kLedCount]{};
bool g_led_request_new = false;

// small RAII helper so every early return still unlocks
struct Lock {
    Lock() { mutex_enter_blocking(&g_lock); }
    ~Lock() { mutex_exit(&g_lock); }
};

}  // namespace

void init() { mutex_init(&g_lock); }

void setRole(board::Device role) {
    Lock l;
    g_role = role;
    g_valid = false;
}

board::Device role() {
    Lock l;
    return g_role;
}

void publish(board::Device role, const sensors::Sample &sample) {
    Lock l;
    if (role != g_role) return;  // stale read from before a role switch
    g_sample = sample;
    g_valid = true;
}

bool snapshot(board::Device &role, sensors::Sample &sample) {
    Lock l;
    role = g_role;
    sample = g_sample;
    return g_valid;
}

void requestLeds(const packet::Rgb (&colors)[packet::kLedCount]) {
    Lock l;
    for (uint8_t i = 0; i < packet::kLedCount; ++i) g_led_request[i] = colors[i];
    g_led_request_new = true;
}

bool takeLedRequest(packet::Rgb (&colors)[packet::kLedCount]) {
    Lock l;
    if (!g_led_request_new) return false;
    for (uint8_t i = 0; i < packet::kLedCount; ++i) colors[i] = g_led_request[i];
    g_led_request_new = false;
    return true;
}

bool fillPacket(packet::Packet &pkt) {
    board::Device role;
    sensors::Sample s;
    if (!snapshot(role, s)) return false;

    switch (role) {
        case board::Device::Imu: pkt.setImu(s.imu); break;
        case board::Device::Temperature: pkt.setTemperature(s.temperature); break;
        case board::Device::HallEffect: pkt.setHallEffect(s.hall); break;
        // TODO: ask mentor if this should be raw (ON = 0) or inverted
        case board::Device::GpioExpander: pkt.setGpioInputs(s.gpio); break;
        case board::Device::ColorSensor: pkt.setColor(s.color); break;
        case board::Device::LedController:
            for (uint8_t i = 0; i < packet::kLedCount; ++i) pkt.setLed(i, s.leds[i]);
            break;
        case board::Device::Count: return false;
    }
    pkt.setBoardId(boardIdFor(role));
    return true;
}

}  // namespace shared
