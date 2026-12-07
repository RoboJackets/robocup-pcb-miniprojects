/**
 * @file sensors.cpp
 * @brief Device ownership, wake/sleep and reads for the six I2C devices.
 *
 * Uses each team's driver (lib/): IMU (gleba), TempSensor (aquilo),
 * hall-effect-sensor (nauvis), tca9534 (us), color-sensor (Topher), LEDController (vulcanus).
 * Workarounds for things that would break on our board are marked "workaround".
 */
#include "sensors.hpp"

#include "IMU.hpp"
#include "LEDController.hpp"
#include "TempSensor.hpp"
#include "color_sensor.hpp"
#include "hall_effect.hpp"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "i2c_bus.hpp"
#include "pico/time.h"
#include "tca9534.hpp"

namespace sensors {

namespace {

using board::Device;

const board::I2cDevicePins &pins(Device d) { return board::device(d); }
i2c_inst_t *busOf(Device d) { return board::i2cInstance(pins(d)); }

// workaround: the hall driver's init and the TempSensor constructor call
// i2c_init(.., 100 kHz), which resets the controller to 100k for every device
// on it. Put our speed back afterwards.
void restoreBaud(Device d) { i2c_set_baudrate(busOf(d), board::kI2cBaudHz); }

// ---- drivers that are safe to construct at startup ----

tca9534::Tca9534 g_gpio(busOf(Device::GpioExpander), pins(Device::GpioExpander).address);

Color_Sensor g_color(pins(Device::ColorSensor).address, pins(Device::ColorSensor).instance);

Hall_Effect g_hall(pins(Device::HallEffect).address, TMAG_TYPE::A2, pins(Device::HallEffect).instance,
                   pins(Device::HallEffect).sda, pins(Device::HallEffect).scl);

// workaround: LEDControllerAddress::AD_GND is 0x60, the 8-bit (shifted) form.
// The Pico SDK wants the 7-bit address, which is 0x30 with AD tied low.
LEDController g_leds(busOf(Device::LedController),
                     static_cast<LEDControllerAddress>(pins(Device::LedController).address));

// TempSensor calls i2c_init() in its constructor, so build it lazily under the bus lock
TempSensor &temp() {
    static TempSensor sensor(busOf(Device::Temperature), pins(Device::Temperature).address);
    return sensor;
}

constexpr uint8_t kLedGlobalCurrent = 0x80;  // ~half of Imax, plenty for indicators
constexpr int16_t kImuInvalid = -32768;     // IMU's "no data yet" value

int16_t be16(const uint8_t *p) { return static_cast<int16_t>((p[0] << 8) | p[1]); }

void setLedDriverEnabled(bool on) { gpio_put(board::kLedDriverShutdownPin, on); }

// LEDController return values are the SDK's byte count (>0) or a negative error
bool ok(int8_t r) { return r >= 0; }

bool initLeds() {
    // workaround: setFMS() reads into an uninitialized pointer and write_led() is off by
    // one channel, so neither is used. Default FMS (HFP+LFP) is fine: HFP is set to full
    // on every channel and the color goes in LFP via setLFP() (channels 1-24).
    if (!ok(g_leds.reset())) return false;
    const PowerControl run(SSDMode::DISABLE, PMSResolution::R_8BIT, B14Mode::DISABLE, HFPS::F_32kHZ,
                           RGBMode::M_24CH);
    if (!ok(g_leds.setConfigs(run, PhaseDelay(), SpreadSpectrum()))) return false;
    if (!ok(g_leds.setGCC(GCC::RED, kLedGlobalCurrent)) || !ok(g_leds.setGCC(GCC::GREEN, kLedGlobalCurrent)) ||
        !ok(g_leds.setGCC(GCC::BLUE, kLedGlobalCurrent))) {
        return false;
    }
    for (uint8_t ch = 1; ch <= 24; ++ch) {
        if (!ok(g_leds.setHFP(ch, 0xFF)) || !ok(g_leds.setLFP(ch, 0x00))) return false;
    }
    return ok(g_leds.update());
}

}  // namespace

void init() {
    // SDB has a pull-down on the board, keep it driven low until the LED role is picked
    gpio_init(board::kLedDriverShutdownPin);
    gpio_put(board::kLedDriverShutdownPin, false);
    gpio_set_dir(board::kLedDriverShutdownPin, GPIO_OUT);
}

bool wake(Device device) {
    if (device == Device::LedController) {
        setLedDriverEnabled(true);
        sleep_us(100);
    }

    i2c_bus::BusLock lock(device);
    bool ok_ = false;
    switch (device) {
        case Device::Imu: ok_ = imu_init(lock.i2c(), pins(device).address); break;
        case Device::Temperature:
            temp();  // constructs on first use
            restoreBaud(device);
            ok_ = true;  // the driver has no init, the first read tells us if it's there
            break;
        case Device::HallEffect:
            ok_ = g_hall.init_hall_effect();
            restoreBaud(device);
            break;
        case Device::GpioExpander: ok_ = g_gpio.init() == tca9534::Status::Ok; break;
        case Device::ColorSensor: ok_ = g_color.init_color_sensor(); break;
        case Device::LedController: ok_ = initLeds(); break;
        case Device::Count: break;
    }
    return ok_;
}

void sleep(Device device) {
    {
        i2c_bus::BusLock lock(device);
        switch (device) {
            case Device::HallEffect: g_hall.disableSensor(); break;
            case Device::ColorSensor: g_color.shutdown_color_sensor(); break;
            case Device::LedController: g_leds.reset(); break;  // reset = software shutdown
            // IMU, TempSensor: their drivers have no low-power call
            // TCA9534: no low-power mode, it barely draws anything
            default: break;
        }
    }
    if (device == Device::LedController) setLedDriverEnabled(false);
}

bool read(Device device, Sample &out) {
    i2c_bus::BusLock lock(device);
    switch (device) {
        case Device::Imu: {
            uint8_t raw[IMU_RAW_LEN];
            if (!imu_read_raw(raw)) return false;
            for (int i = 0; i < 3; ++i) {
                const int16_t a = be16(&raw[2 * i]);
                const int16_t g = be16(&raw[6 + 2 * i]);
                if (a == kImuInvalid || g == kImuInvalid) return false;
                out.imu.accel[i] = a;
                out.imu.gyro[i] = g;
            }
            return true;
        }
        case Device::Temperature: {
            uint8_t raw[2];
            if (!temp().readTemp(raw)) return false;
            out.temperature = be16(raw);  // LM75 register, = degC * 256
            return true;
        }
        case Device::HallEffect:
            if (!g_hall.read_sensor_stream()) return false;
            out.hall.mag[0] = g_hall.current_results.x;
            out.hall.mag[1] = g_hall.current_results.y;
            out.hall.mag[2] = g_hall.current_results.z;
            return true;
        case Device::GpioExpander: return g_gpio.readInputs(out.gpio) == tca9534::Status::Ok;
        case Device::ColorSensor: {
            uint16_t v[5];  // driver order: C, R, G, B, IR
            if (!g_color.read_sensor_stream() || !g_color.read_all_values(v)) return false;
            out.color = {v[1], v[2], v[3], v[0], v[4]};
            return true;
        }
        case Device::LedController: return true;  // nothing to read, out.leds is what we last showed
        case Device::Count: break;
    }
    return false;
}

bool showLeds(const packet::Rgb (&colors)[packet::kLedCount], Sample &out) {
    i2c_bus::BusLock lock(Device::LedController);
    for (uint8_t i = 0; i < packet::kLedCount; ++i) {
        const uint8_t ch = static_cast<uint8_t>(3 * i + 1);  // LED i = OUT 3i+1..3i+3 (R, G, B)
        if (!ok(g_leds.setLFP(ch, colors[i].r)) || !ok(g_leds.setLFP(static_cast<uint8_t>(ch + 1), colors[i].g)) ||
            !ok(g_leds.setLFP(static_cast<uint8_t>(ch + 2), colors[i].b))) {
            return false;
        }
    }
    if (!ok(g_leds.update())) return false;
    for (uint8_t i = 0; i < packet::kLedCount; ++i) out.leds[i] = colors[i];
    return true;
}

uint32_t readPeriodMs(Device device) {
    switch (device) {
        case Device::Imu: return 20;
        case Device::Temperature: return 250;
        case Device::HallEffect: return 20;
        case Device::GpioExpander: return 50;
        case Device::ColorSensor: return 100;
        case Device::LedController: return 0;
        case Device::Count: break;
    }
    return 100;
}

}  // namespace sensors
