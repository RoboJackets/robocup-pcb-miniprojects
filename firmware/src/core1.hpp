/**
 * @file core1.hpp
 * @brief Core 1 entry point: reads the selected device and runs the button/LED UI.
 *
 * Core 0 only does SPI; everything on the I2C side happens here. The two
 * cores talk through shared_state (mutex) and wake each other with __sev().
 */
#pragma once

namespace core1 {

/// Pass to multicore_launch_core1(). Never returns.
void main();

}  // namespace core1
