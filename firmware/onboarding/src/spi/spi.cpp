#include "spi.hpp"

void receive() {
    spi_read_blocking(spi0, 0, in_buf, CLUB_BUF_LEN); 
}

void copy_over() {
    switch (getSensor(current_sensor)) {
        case SENSORS::HALL:
            start = 14;
            end = 19; 
            length = HALL_LEN;
            break;
        case SENSORS::COLOR:
            start = 21;
            end = 30;
            length = COLOR_LEN;
            break;
        case SENSORS::TEMP:
            start = 12;
            end = 13;
            length = TEMP_LEN;
            break;
        case SENSORS::IMU:
            start = 0;
            end = 11;
            length = IMU_LEN;
            break;
        case SENSORS::GPIO:
            start = 20;
            end = 20;
            length = GPIO_LEN;
            break;
        case SENSORS::LED:
            start = 31;
            end = 54; 
            length = LED_LEN;
            break;
    }

    for (int i = 0; i < CLUB_BUF_LEN; i++) {
        if (i < start || i > end) {
            out_buf[i] = in_buf[i]; 
        }
    } 
    // Let's lock down output buffer and read from the data
    if (mutex_try_enter(&output_mutex, NULL)) {
        for (int i = 0; i < length; i++) {
            out_buf[start + i] = data_buf[i];
        }
        mutex_exit(&output_mutex);
    }
}

void transmit() {
    spi_write_blocking(spi1, out_buf, CLUB_BUF_LEN); 
}

void spi_handle_interrupt(uint gpio, uint32_t events) {
    if (gpio == R_SS && type == 2 && (events & GPIO_IRQ_EDGE_FALL)) {
        receive(); 
        copy_over(); 
        // DO NOT TRANSMIT
    }
    else if (gpio == R_SS && type == 0 && (events & GPIO_IRQ_EDGE_FALL)) {
        receive(); 
        copy_over(); 
        transmit(); 
    }
    else {
        copy_over();
        transmit();
    }
}

void initalize_spi() {
    for(uint8_t i = 0; i < 24; i++) {
        data_buf[i] = 0; 
    }

    start = 0;
    end = 0;
    length = 0; 

    spi_init(spi1, 1000*1000*FREQ);
    spi_set_format(spi1, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(S_RX, GPIO_FUNC_SPI);
    gpio_set_function(S_TX, GPIO_FUNC_SPI);
    gpio_set_function(S_CLK, GPIO_FUNC_SPI);
    gpio_set_function(S_SS, GPIO_FUNC_SPI);

    // Receiving 
    spi_init(spi0, 1000*1000*FREQ);
    spi_set_format(spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(R_RX, GPIO_FUNC_SPI);
    gpio_set_function(R_TX, GPIO_FUNC_SPI);
    gpio_set_function(R_CLK, GPIO_FUNC_SPI);
    gpio_set_function(R_SS, GPIO_FUNC_SPI);
    spi_set_slave(spi0, true);

    for (uint8_t i = 0; i < CLUB_BUF_LEN; i++) {
        in_buf[i] = 0;
        out_buf[i] = 0; 
    }

    mutex_init(&output_mutex);

    // Interrupt on R_SS pin pulled low 
    // "GET FUCKING SET" 
    // -- Matt Ryan
    gpio_set_irq_enabled_with_callback(R_SS, GPIO_IRQ_EDGE_FALL, true, &spi_handle_interrupt); 
}

// For usage when my board is starting  
void use_as_start_loop() {
    absolute_time_t time = get_absolute_time();

    while(true) {
        sleep_until(time);
        time = delayed_by_ms(time, 1/SEND_FREQ);

        copy_over(); 
        transmit(); 
    }
}

// For usage when my board is starting  
void use_as_start_init() {
    mutex_init(&output_mutex);
    for (uint8_t i = 0; i < CLUB_BUF_LEN; i++) {
        in_buf[i] = 0;
        out_buf[i] = 0; 
    }   
    
    for (uint8_t i = 0; i < 24; i++) {
        data_buf[i] = 0; 
    }

    start = 0;
    end = 0;
    length = 0; 

    spi_init(spi1, 1000*1000*FREQ);
    spi_set_format(spi1, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(S_RX, GPIO_FUNC_SPI);
    gpio_set_function(S_TX, GPIO_FUNC_SPI);
    gpio_set_function(S_CLK, GPIO_FUNC_SPI);
    gpio_set_function(S_SS, GPIO_FUNC_SPI);
}

void use_as_end_init() {
    mutex_init(&output_mutex);
    for (uint8_t i = 0; i < CLUB_BUF_LEN; i++) {
        in_buf[i] = 0;
        out_buf[i] = 0; 
    }   

    for (uint8_t i = 0; i < 24; i++) {
        data_buf[i] = 0; 
    }

    start = 0;
    end = 0;
    length = 0; 

    spi_init(spi0, 1000*1000*FREQ);
    spi_set_format(spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(R_RX, GPIO_FUNC_SPI);
    gpio_set_function(R_TX, GPIO_FUNC_SPI);
    gpio_set_function(R_CLK, GPIO_FUNC_SPI);
    gpio_set_function(R_SS, GPIO_FUNC_SPI);
    spi_set_slave(spi0, true);

    gpio_set_irq_enabled_with_callback(R_SS, GPIO_IRQ_EDGE_FALL, true, &spi_handle_interrupt);
}