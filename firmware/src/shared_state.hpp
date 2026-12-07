/**
 * @file shared_state.hpp
 * @brief Everything the two cores share, behind one mutex.
 *
 *   core 1 writes: selected role, latest sensor sample
 *   core 0 writes: LED colors requested by the incoming packet (LED role only)
 *
 * The lock is only held long enough to copy a struct, never across I2C or SPI.
 */
#pragma once

#include "board_config.hpp"
#include "packet.hpp"
#include "sensors.hpp"

namespace shared {

void init();

/// Role change from the UI. Clears the sample until the new device has been read.
void setRole(board::Device role);
board::Device role();

/// New reading for `role`. Ignored if the role changed while the read was happening.
void publish(board::Device role, const sensors::Sample &sample);

/// Copy out the current role and sample. Returns false if there's no valid sample yet.
bool snapshot(board::Device &role, sensors::Sample &sample);

/// core 0 -> core 1: colors from the incoming packet for the LED role.
void requestLeds(const packet::Rgb (&colors)[packet::kLedCount]);
/// core 1: take the pending LED request, if any.
bool takeLedRequest(packet::Rgb (&colors)[packet::kLedCount]);

/// Put the selected role's data into the packet and set its Board ID bit.
/// Leaves the packet alone if there's no valid sample yet.
bool fillPacket(packet::Packet &pkt);

/// Board ID bit that goes with each device (bit 0 is the debug board).
constexpr packet::BoardId boardIdFor(board::Device d) {
    return static_cast<packet::BoardId>(static_cast<uint8_t>(d) + 1);
}

static_assert(boardIdFor(board::Device::Imu) == packet::BoardId::Imu);
static_assert(boardIdFor(board::Device::GpioExpander) == packet::BoardId::GpioExpander);
static_assert(boardIdFor(board::Device::LedController) == packet::BoardId::LedController);

}  // namespace shared
