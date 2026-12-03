#include "shared.hpp"
#include "devices.hpp"
#include <string.h>
#include "pico/sync.h"

// static: only this file can see these, so every access goes through the
// functions below (which always take the lock).
static mutex_t lock;
static uint8_t imu_data[IMU_DATA_LEN];
static uint8_t temp_data[TEMP_DATA_LEN];
static uint8_t hall_data[HALL_DATA_LEN];
static uint8_t gpio_data[GPIO_DATA_LEN];
static uint8_t color_data[COLOR_DATA_LEN];
static uint8_t led_data[LED_DATA_LEN];
static Device selected = DEV_IMU;

void shared_init(void) {
    mutex_init(&lock);
}

void shared_set_selected(Device dev) {
    mutex_enter_blocking(&lock);
    selected = dev;
    mutex_exit(&lock);
}

Device shared_get_selected(void) {
    mutex_enter_blocking(&lock);
    Device dev = selected;
    mutex_exit(&lock);
    return dev;
}

// NEW
void shared_publish(Device dev, const uint8_t *data) {
    mutex_enter_blocking(&lock);
    switch (dev) {
    case DEV_IMU:
        memcpy(imu_data, data, IMU_DATA_LEN);
        break;
    case DEV_TEMP:
        memcpy(temp_data, data, TEMP_DATA_LEN);
        break;
    case DEV_HALL:
        memcpy(hall_data, data, HALL_DATA_LEN);
        break;
    case DEV_GPIO:
        memcpy(gpio_data, data, GPIO_DATA_LEN);
        break;
    case DEV_COLOR:
        memcpy(color_data, data, COLOR_DATA_LEN);
        break;
    case DEV_LED:
        memcpy(led_data, data, LED_DATA_LEN);
        break;
    }
    mutex_exit(&lock);
}

// NEW
void shared_get_sample(Device dev, uint8_t *data) {
    mutex_enter_blocking(&lock);
    switch (dev) {
    case DEV_IMU:
        memcpy(data, imu_data, IMU_DATA_LEN);
        break;
    case DEV_TEMP:
        memcpy(data, temp_data, TEMP_DATA_LEN);
        break;
    case DEV_HALL:
        memcpy(data, hall_data, HALL_DATA_LEN);
        break;
    case DEV_GPIO:
        memcpy(data, gpio_data, GPIO_DATA_LEN);
        break;
    case DEV_COLOR:
        memcpy(data, color_data, COLOR_DATA_LEN);
        break;
    case DEV_LED:
        memcpy(data, led_data, LED_DATA_LEN);
        break;
    }
    mutex_exit(&lock);
}