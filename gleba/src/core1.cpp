#include "core1.hpp"

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include <string.h>          // memcmp, memcpy
#include "IMU.hpp"
#include "TempSensor.hpp"
#include "tca9534.hpp"
#include "hall_effect.hpp"
#include "LEDController.hpp"
#include "color_sensor.hpp"
#include "pins.hpp"
#include "shared.hpp"
#include "ui.hpp"


// ---- internal helpers ----

// NEW: device whose pins are connected to an I2C controller right now
// (DEV_COUNT = none yet).
static Device active = DEV_COUNT;

// Temperature sensor object (other team's driver is a C++ class).
// Bus and address come from the device table, so they live in one place.
// Created once at boot. Its constructor also calls i2c_init(); that is fine,
// device_init() calls i2c_init() again whenever TEMP is selected.
static TempSensor temp(device_info(DEV_TEMP)->i2c, device_info(DEV_TEMP)->addr);

// GPIO expander (TCA9534, DIP switch on its inputs). The class is inside
// namespace tca9534, so its full name is tca9534::Tca9534.
static tca9534::Tca9534 tca(device_info(DEV_GPIO)->i2c, device_info(DEV_GPIO)->addr);

// Hall effect sensor. The board has a TMAG5273A2 (+-133 mT range).
// Its init function sets up the I2C pins itself, so it also needs the
// controller number (0/1) and the pins.
static Hall_Effect hall(device_info(DEV_HALL)->addr, TMAG_TYPE::A2,
                        i2c_get_index(device_info(DEV_HALL)->i2c),
                        device_info(DEV_HALL)->sda_pin, device_info(DEV_HALL)->scl_pin);

// LED driver (IS31FL3254). The constructor takes its own address enum type,
// so convert our table value (0x30 = LEDControllerAddress::AD_GND).
static LEDController led(device_info(DEV_LED)->i2c,
                         static_cast<LEDControllerAddress>(device_info(DEV_LED)->addr));

// Color sensor (VEML3328, address 0x10).
static Color_Sensor color(device_info(DEV_COLOR)->i2c, device_info(DEV_COLOR)->addr);

// Route the right I2C controller (i2c0 or i2c1) to the pin pair of `dev`
// and switch the other pairs on that controller back to plain GPIO.
// Returns the controller to use with that device.
static i2c_inst_t *i2c_bus_select(Device dev) {
    return device_info(dev)->i2c;
}

// ---- LED driver helpers ----
// The LED board does not read a sensor. Its 24 packet bytes are commands that
// arrive from the previous board; core 0 stores them with
// shared_publish(DEV_LED, ...), and core 1 writes them to the chip here.

#define LED_GLOBAL_CURRENT 255   // 0-255 for each color; the resistor sets the real max

static uint8_t led_shown[LED_DATA_LEN];   // what the chip shows right now
static bool    led_shown_valid = false;

static bool led_init(void) {
    // SDB enables the chip. A 100k pull-down keeps it off until we drive it high.
    gpio_init(PIN_LED_SDB);
    gpio_set_dir(PIN_LED_SDB, GPIO_OUT);
    gpio_put(PIN_LED_SDB, 1);
    sleep_us(100);

    // Normal operation (software shutdown off), 8-bit PWM, 24 separate channels.
    // Every driver call returns 0 on success, -1 on an I2C error.
    PowerControl power(SSDMode::DISABLE, PMSResolution::R_8BIT, B14Mode::DISABLE,
                       HFPS::F_32kHZ, RGBMode::M_24CH);
    if (led.setConfigs(power, PhaseDelay(), SpreadSpectrum()) != 0) {
        return false;
    }

    // Global current resets to 0 (no current at all).
    if (led.setGCC(GCC::RED, LED_GLOBAL_CURRENT) != 0 ||
        led.setGCC(GCC::GREEN, LED_GLOBAL_CURRENT) != 0 ||
        led.setGCC(GCC::BLUE, LED_GLOBAL_CURRENT) != 0) {
        return false;
    }

    // Packet bytes go to the low-frequency PWM (LFP). The high-frequency PWM
    // (HFP) resets to 0, which keeps the output off, so set it to full.
    for (uint8_t ch = 1; ch <= LED_DATA_LEN; ch++) {
        if (led.setHFP(ch, 255) != 0) {
            return false;
        }
    }
    led_shown_valid = false;   // force a full write next time
    return true;
}

// Write the newest LED bytes to the chip, only if they changed.
static bool led_write(void) {
    uint8_t want[LED_DATA_LEN];
    shared_get_sample(DEV_LED, want);
    if (led_shown_valid && memcmp(want, led_shown, LED_DATA_LEN) == 0) {
        return true;   // nothing new
    }
    // Packet byte i -> channel (OUT) i + 1, then update so the chip uses them.
    if (led.write_led(want) != 0) {
        return false;
    }
    memcpy(led_shown, want, LED_DATA_LEN);
    led_shown_valid = true;
    return true;
}

static bool device_init(Device dev) {
    i2c_init(i2c_bus_select(dev), I2C_BAUD_HZ);
    gpio_set_function(device_info(dev)->sda_pin, GPIO_FUNC_I2C);
    gpio_set_function(device_info(dev)->scl_pin, GPIO_FUNC_I2C);
    gpio_pull_up(device_info(dev)->sda_pin); // Initialize SDA
    gpio_pull_up(device_info(dev)->scl_pin); // Initialize SCL
    switch (dev) {
    case DEV_IMU:
        return imu_init(i2c_bus_select(DEV_IMU), device_info(DEV_IMU)->addr);
    case DEV_TEMP: {
        // The driver has no init function, so do one test read:
        // if the sensor answers, it is connected.
        uint8_t check[TEMP_DATA_LEN];
        return temp.readTemp(check);
    }
    case DEV_HALL:
        // Checks the manufacturer ID (0x5449), then starts continuous
        // X/Y/Z measurement. It calls i2c_init() at 100 kHz itself.
        return hall.init_hall_effect();
    case DEV_GPIO:
        // init() returns a Status, not a bool.
        return tca.init() == tca9534::Status::Ok;
    case DEV_COLOR:
        // Checks the device ID (0x28), then powers the sensor on.
        return color.init();
    case DEV_LED:
        return led_init();
    }
    return false;
}

static bool read_imu(uint8_t out[IMU_DATA_LEN]) {
    return imu_read_raw(out);
}

// readTemp gives [MSB, LSB], the same order as packet bytes 12-13,
// so it can be written straight into `out`.
static bool read_temp(uint8_t out[TEMP_DATA_LEN]) {
    return temp.readTemp(out);
}

// Store a 16-bit value high byte first (packet byte order).
static void put_be16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

// MagX, MagY, MagZ raw values -> packet bytes 14-19.
// The values are signed; casting to uint16_t keeps the same 16 bits.
static bool read_hall(uint8_t out[HALL_DATA_LEN]) {
    if (!hall.read_sensor_stream()) {
        return false;
    }
    put_be16(&out[0], (uint16_t)hall.current_results.x);
    put_be16(&out[2], (uint16_t)hall.current_results.y);
    put_be16(&out[4], (uint16_t)hall.current_results.z);
    return true;
}

// R, G, B, C, IR raw counts -> packet bytes 21-30.
// The sensor sends low byte first, the packet wants high byte first.
static bool read_color(uint8_t out[COLOR_DATA_LEN]) {
    ColorRaw c;
    if (!color.read_all(&c)) {
        return false;
    }
    put_be16(&out[0], c.r);
    put_be16(&out[2], c.g);
    put_be16(&out[4], c.b);
    put_be16(&out[6], c.c);
    put_be16(&out[8], c.ir);
    return true;
}

// All 8 input pins (DIP switch) -> packet byte 20.
static bool read_gpio(uint8_t out[GPIO_DATA_LEN]) {
    uint8_t inputs;
    if (tca.readInputs(inputs) != tca9534::Status::Ok) {   // `inputs` is passed by reference
        return false;
    }
    out[0] = inputs;
    return true;
}

// NEW: read the packet section of `dev` into `out`. Returns true if `out`
// holds fresh data.
static bool read_device(Device dev, uint8_t out[MAX_SECTION_LEN]) {

    if (dev != active) {
        if (active != DEV_COUNT) {
            gpio_set_function(device_info(active)->sda_pin, GPIO_FUNC_NULL);
            gpio_set_function(device_info(active)->scl_pin, GPIO_FUNC_NULL);
            gpio_disable_pulls(device_info(active)->sda_pin);
            gpio_disable_pulls(device_info(active)->scl_pin);
        }
        if (!device_init(dev)) {
            gpio_set_function(device_info(dev)->sda_pin, GPIO_FUNC_NULL);
            gpio_set_function(device_info(dev)->scl_pin, GPIO_FUNC_NULL);
            gpio_disable_pulls(device_info(dev)->sda_pin);
            gpio_disable_pulls(device_info(dev)->scl_pin);
            active = DEV_COUNT;
            return false;
        }
        active = dev;
    }

    switch (dev) {
    case DEV_IMU:
        return read_imu(out);
    case DEV_TEMP:
        return read_temp(out);
    case DEV_HALL:
        return read_hall(out);
    case DEV_GPIO:
        return read_gpio(out);
    case DEV_COLOR:
        return read_color(out);
    case DEV_LED:
        // Output device: write the received LED bytes to the chip.
        // Return false: nothing new to publish (core 0 already has these bytes).
        led_write();
        return false;
    }
    return false;
}

// Called by the repeating timer every IMU_SAMPLE_PERIOD_MS.
// Keep it short: just set a flag; do the I2C read in the main loop.
static volatile bool sample_due = false;
static bool sample_timer_cb(repeating_timer_t *t) {
    sample_due = true;
    return true;   // keep repeating
}

// ---- public ----

void core1_main(void) {
    ui_init();
    // The SDK's default alarm pool fires its interrupt on core 0, so core 1
    // creates its own pool here; its interrupt then runs on core 1 and can
    // wake core 1 from __wfi().
    static repeating_timer_t timer;
    alarm_pool_t *pool = alarm_pool_create_with_unused_hardware_alarm(4);
    alarm_pool_add_repeating_timer_ms(pool, -IMU_SAMPLE_PERIOD_MS, sample_timer_cb, NULL, &timer);

    uint8_t sample[MAX_SECTION_LEN];
    while (true) {
        if (sample_due) {
            Device dev = shared_get_selected();
            sample_due = false;
            if (read_device(dev, sample)) {
                shared_publish(dev, sample);
            }
        }
        ui_update();
        __wfi();   // sleep until the next interrupt (timer or button)
    }
}
