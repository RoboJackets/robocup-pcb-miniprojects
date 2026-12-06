#pragma once
// Data shared between core 0 and core 1. Every function locks one mutex
// internally, so callers never touch the mutex directly.
// Owner: Yueqi Mars

#include <stdint.h>
#include "devices.hpp"   // enum Device moved there

#define IMU_DATA_LEN 12   // AccX, AccY, AccZ, GyroX, GyroY, GyroZ (int16, high byte first)
#define TEMP_DATA_LEN 2   // Temp (int16, high byte first)
#define HALL_DATA_LEN 6   // HallX, HallY, HallZ (int16, high byte first)
#define GPIO_DATA_LEN 1   // DIP switch (8 bits)
#define COLOR_DATA_LEN 10 // ColorR, ColorG, ColorB, ColorC, ColorIR (uint16, high byte first)
#define LED_DATA_LEN 24  // 24 bytes of LED driver data

// Call once in main(), BEFORE multicore_launch_core1().
void shared_init(void);

// Device currently selected with the buttons.
void   shared_set_selected(Device dev);
Device shared_get_selected(void);

// NEW: core 1 stores the newest reading of `dev`.
void shared_publish(Device dev, const uint8_t *data);

// NEW: core 0 copies the newest sample of `dev` into *data.
void shared_get_sample(Device dev, uint8_t *data);
