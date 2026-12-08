#pragma once

#include "pico/types.h"
#include "pico/mutex.h" 
#include "spi.hpp"
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "../std/board.hpp"

// Pins for SPI ***FIX THESE***

// Reading
#define R_RX 16
#define R_TX 15
#define R_CLK 14 
#define R_SS 17

// Sending
#define S_TX 14
#define S_RX 2
#define S_CLK 0
#define S_SS 0  

// Frequency in MHz
#define FREQ 1 

// Frequency I send out signals (Hz)
#define SEND_FREQ 100

// Lengths of data
#define HALL_LEN 6
#define COLOR_LEN 10
#define TEMP_LEN 2
#define IMU_LEN 12
#define GPIO_LEN 1
#define LED_LEN 24

// MagX (high) on byte 14 (119..112)
// MagX (low) on byte 15 (127..120)
// MagY (h) on byte 16 (135..128)
// MagY (l) on byte 17 (143..136)
// MagZ (h) on byte 18 (151..144)
// MagZ (l) on byte 19 (159..152)

// Byte length of buffer that we have to read/write
#define CLUB_BUF_LEN 56 

/**
 * @brief Output buffer directly modified in main by calling the sensor using the mutex
 */
uint8_t out_buf[56];
uint8_t in_buf[56]; 

/** 
 * @brief Type of board
 * 0 - middle
 * 1 - start
 * 2 - end
 */
uint8_t type = 0;

/**
 * @brief Data buffer for data (MAX SIZE OF 24)
 */ 
uint8_t data_buf[24]; 
extern volatile uint8_t start;
extern volatile uint8_t end;
extern volatile uint8_t length;

// Make sure that a change from core 0 doesn't cook us

mutex_t output_mutex; 


/**
 * @brief Initalize the SPI protocol
 * */
void initalize_spi();

void use_as_end_init();
void use_as_start_init();
void use_as_start_loop();
void use_as_end_loop();