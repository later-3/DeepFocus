/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_pm.h"

static const char *TAG = "DRIVER_HUNT";
static uint32_t loop_count = 0;

static void heartbeat_task(void *arg) {
    while (1) {
        ESP_LOGI(TAG, "Heartbeat tick %lu", (unsigned long)xTaskGetTickCount());
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// PINS (Updated for your connections)
#define PIN_MOSI 41
#define PIN_CLK  12
#define PIN_DC   8
#define PIN_RST  9
#define PIN_CS   10   // CS pin connected to GPIO 10
#define PIN_BCKL 7    // Backlight pin connected to GPIO 7

void send_cmd(spi_device_handle_t spi, uint8_t cmd) {
    gpio_set_level(PIN_DC, 0);
    spi_transaction_t t = { .length = 8, .tx_buffer = &cmd };
    spi_device_polling_transmit(spi, &t);
}

void send_data(spi_device_handle_t spi, uint8_t *data, size_t len) {
    gpio_set_level(PIN_DC, 1);
    spi_transaction_t t = { .length = 8 * len, .tx_buffer = data };
    spi_device_polling_transmit(spi, &t);
}

// Full Magic Initialization for ILI9341
void init_ili9341_magic(spi_device_handle_t spi) {
    // Soft Reset
    send_cmd(spi, 0x01); vTaskDelay(pdMS_TO_TICKS(120));

    // Sleep Out first
    send_cmd(spi, 0x11); vTaskDelay(pdMS_TO_TICKS(120));

    // Power Control A
    send_cmd(spi, 0xCB); send_data(spi, (uint8_t[]){0x39, 0x2C, 0x00, 0x34, 0x02}, 5);
    // Power Control B
    send_cmd(spi, 0xCF); send_data(spi, (uint8_t[]){0x00, 0xC1, 0x30}, 3);
    // Driver timing control A
    send_cmd(spi, 0xE8); send_data(spi, (uint8_t[]){0x85, 0x00, 0x78}, 3);
    // Driver timing control B
    send_cmd(spi, 0xEA); send_data(spi, (uint8_t[]){0x00, 0x00}, 2);
    // Power on sequence control
    send_cmd(spi, 0xED); send_data(spi, (uint8_t[]){0x64, 0x03, 0x12, 0x81}, 4);
    // Pump ratio control
    send_cmd(spi, 0xF7); send_data(spi, (uint8_t[]){0x20}, 1);
    // Power Control 1
    send_cmd(spi, 0xC0); send_data(spi, (uint8_t[]){0x23}, 1);
    // Power Control 2
    send_cmd(spi, 0xC1); send_data(spi, (uint8_t[]){0x10}, 1);
    // VCOM Control 1
    send_cmd(spi, 0xC5); send_data(spi, (uint8_t[]){0x3E, 0x28}, 2);
    // VCOM Control 2
    send_cmd(spi, 0xC7); send_data(spi, (uint8_t[]){0x86}, 1);
    // MADCTL
    send_cmd(spi, 0x36); send_data(spi, (uint8_t[]){0x48}, 1);
    // COLMOD
    send_cmd(spi, 0x3A); send_data(spi, (uint8_t[]){0x55}, 1);
    // Frame Rate
    send_cmd(spi, 0xB1); send_data(spi, (uint8_t[]){0x00, 0x18}, 2);
    // Display Function
    send_cmd(spi, 0xB6); send_data(spi, (uint8_t[]){0x08, 0x82, 0x27}, 3);

    // Display ON
    send_cmd(spi, 0x29); vTaskDelay(pdMS_TO_TICKS(100));
}

void drive_tft(void) {
    ESP_LOGI(TAG, "--------------------------------");
    ESP_LOGI(TAG, "Configuring SPI and initializing TFT");

    // Re-Init SPI Bus
    spi_bus_free(SPI2_HOST);

    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_MOSI,
        .sclk_io_num = PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000  // Further limit to be safe
    };
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);

    spi_device_handle_t spi;
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 10 * 1000 * 1000,
        .mode = 3,
        .spics_io_num = PIN_CS,            // Use actual CS pin (GPIO 10)
        .queue_size = 4,
    };
    spi_bus_add_device(SPI2_HOST, &devcfg, &spi);

    // --- HARDWARE RESET ---
    ESP_LOGI(TAG, "Hardware Reset...");
    gpio_set_level(PIN_RST, 0); vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_level(PIN_RST, 1); vTaskDelay(pdMS_TO_TICKS(500)); // LONG WAIT

    // --- INIT ---
    init_ili9341_magic(spi);
    send_cmd(spi, 0x13); vTaskDelay(pdMS_TO_TICKS(10));

    ESP_LOGI(TAG, "Drawing Colors...");
    uint16_t *row_buf = heap_caps_malloc(240 * 2, MALLOC_CAP_DMA);
    for(int i = 0; i < 240; i++) row_buf[i] = 0x0000;

    // Directly fill full screen with BLUE to verify interaction
    {
        uint16_t color = 0x001F;
        uint16_t swapped_color = (color >> 8) | (color << 8);
        for(int i = 0; i < 240; i++) row_buf[i] = swapped_color;

        send_cmd(spi, 0x2A); send_data(spi, (uint8_t[]){0, 0, 0, 239}, 4);
        send_cmd(spi, 0x2B); send_data(spi, (uint8_t[]){0, 0, 1, 0x3F}, 4);
        vTaskDelay(pdMS_TO_TICKS(10));
        send_cmd(spi, 0x2C);

        for (int y = 0; y < 320; y++) {
            send_data(spi, (uint8_t*)row_buf, 240 * 2);
            if ((y % 80) == 0) ESP_LOGI(TAG, "Blue fill progress: %d/320", y);
        }
        ESP_LOGI(TAG, "Blue fill done");
    }

    while (1) {
        uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000};
        for (int c = 0; c < 5; c++) {
            loop_count++;
            ESP_LOGI(TAG, "Loop %lu color 0x%04X", (unsigned long)loop_count, colors[c]);
            uint16_t swapped = (colors[c] >> 8) | (colors[c] << 8);
            for(int i = 0; i < 240; i++) row_buf[i] = swapped;
            send_cmd(spi, 0x29);
            send_cmd(spi, 0x13);
            send_cmd(spi, 0x2A); send_data(spi, (uint8_t[]){0, 0, 0, 239}, 4);
            send_cmd(spi, 0x2B); send_data(spi, (uint8_t[]){0, 0, 1, 0x3F}, 4);
            send_cmd(spi, 0x2C);
            for (int y = 0; y < 320; y++) {
                send_data(spi, (uint8_t*)row_buf, 240 * 2);
                if ((y % 80) == 0) ESP_LOGI(TAG, "Progress %d/320", y);
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

}

void app_main(void)
{
    // Initialize all GPIO pins
    gpio_set_direction(PIN_DC, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_RST, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_CS, GPIO_MODE_OUTPUT);   // Initialize CS pin
    gpio_set_direction(PIN_BCKL, GPIO_MODE_OUTPUT); // Initialize backlight pin
    gpio_set_pull_mode(PIN_CS, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_DC, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_RST, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_BCKL, GPIO_PULLUP_ONLY);

    // Set initial states
    gpio_set_level(PIN_CS, 1);   // Deselect device initially
    gpio_set_level(PIN_BCKL, 1); // Turn on backlight
    esp_pm_lock_handle_t lock = NULL;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "lcd", &lock) == ESP_OK) {
        esp_pm_lock_acquire(lock);
    }

    xTaskCreate(heartbeat_task, "hb", 2048, NULL, 1, NULL);
    drive_tft();
}
