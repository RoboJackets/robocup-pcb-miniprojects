#include "core1.hpp"

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "driver.hpp"
#include "pins.hpp"
#include "shared.hpp"
#include "ui.hpp"


// ---- internal helpers ----

// NEW: device whose pins are connected to an I2C controller right now
// (DEV_COUNT = none yet).
static Device active = DEV_COUNT;

// Route the right I2C controller (i2c0 or i2c1) to the pin pair of `dev`
// and switch the other pairs on that controller back to plain GPIO.
// Returns the controller to use with that device.
static i2c_inst_t *i2c_bus_select(Device dev) {
    return device_info(dev)->i2c;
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
    case DEV_TEMP:
        // temp_init();
        return false;
    case DEV_HALL:
        // hall_init();
        return false;
    case DEV_GPIO:
        // gpio_expander_init();
        return false;
    case DEV_COLOR:
        // color_init();
        return false;
    case DEV_LED:
        // led_init();
        return false;
    }
    return false;
}

static bool read_imu(uint8_t out[IMU_DATA_LEN]) {
    return imu_read_raw(out);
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
        // ...
        return false;
    case DEV_HALL:
        // ...
        return false;
    case DEV_GPIO:
        // ...
        return false;
    case DEV_COLOR:
        // ...
        return false;
    case DEV_LED:
        // ...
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
