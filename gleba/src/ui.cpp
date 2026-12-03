#include "ui.hpp"
#include "devices.hpp"
#include "shared.hpp"
#include "pico/stdlib.h"
#include "pins.hpp"
#include "core1.hpp"

// ---- internal helpers ----

// What each button looked like at the previous ui_update() call.
static bool prev_btn1 = false;
static bool prev_btn2 = false;

// True once per press (debounced). Buttons are active-low.
static bool button_pressed(uint pin) {
    bool pressed = !gpio_get(pin);
    bool result = pressed && !((pin == PIN_BUTTON_1) ? prev_btn1 : prev_btn2);

    if (pin == PIN_BUTTON_1) {
        prev_btn1 = pressed;
    } else {
        prev_btn2 = pressed;
    }

    return result;
}

// LEDs are active-low: on = drive 0.
static void led_write(uint pin, bool on) {
    gpio_put(pin, !on);
}

// ---- public ----

void ui_init(void) {
    gpio_init(PIN_BUTTON_1);
    gpio_init(PIN_BUTTON_2);
    gpio_init(PIN_LED_D39);
    gpio_init(PIN_LED_D40);
    gpio_init(PIN_LED_D41);

    gpio_put(PIN_LED_D39, 1);            
    gpio_put(PIN_LED_D40, 1);            
    gpio_put(PIN_LED_D41, 1);            

    gpio_set_dir(PIN_BUTTON_1, GPIO_IN);
    gpio_set_dir(PIN_BUTTON_2, GPIO_IN);
    gpio_set_dir(PIN_LED_D39, GPIO_OUT);
    gpio_set_dir(PIN_LED_D40, GPIO_OUT);
    gpio_set_dir(PIN_LED_D41, GPIO_OUT);
}

void ui_update(void) {
    if (button_pressed(PIN_BUTTON_1)) {
        shared_set_selected(static_cast<Device>((shared_get_selected() - 1 + DEV_COUNT) % DEV_COUNT));
    }

    if (button_pressed(PIN_BUTTON_2)) {
        shared_set_selected(static_cast<Device>((shared_get_selected() + 1) % DEV_COUNT));
    }

    ui_display();
}

void ui_display(void) {
    int num = static_cast<int>(shared_get_selected());
    led_write(PIN_LED_D39, (bool)((num + 1) / 4));
    led_write(PIN_LED_D40, (bool)((num + 1) % 4 / 2));
    led_write(PIN_LED_D41, (bool)((num + 1) % 2));
}
