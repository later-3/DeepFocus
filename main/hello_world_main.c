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
#include "esp_timer.h"
#include "lvgl.h"

static spi_device_handle_t s_spi = NULL;

static const char *TAG = "YeQi_Car";

// --- TFT PINS & CONFIG (From backup & docs) ---
#define PIN_MOSI 41
#define PIN_CLK  12
#define PIN_DC   8
#define PIN_RST  9
#define PIN_CS   10
#define PIN_BCKL 7

#define LCD_W 320
#define LCD_H 240

// --- SPI UTILS ---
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

static inline uint16_t swap16(uint16_t v) {
    return (v >> 8) | (v << 8);
}

void set_addr_window(spi_device_handle_t spi, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t data[4];
    send_cmd(spi, 0x2A);
    data[0] = x0 >> 8; data[1] = x0 & 0xFF; data[2] = x1 >> 8; data[3] = x1 & 0xFF;
    send_data(spi, data, 4);
    send_cmd(spi, 0x2B);
    data[0] = y0 >> 8; data[1] = y0 & 0xFF; data[2] = y1 >> 8; data[3] = y1 & 0xFF;
    send_data(spi, data, 4);
}

void fill_rect(spi_device_handle_t spi, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    uint16_t sc = swap16(color);
    set_addr_window(spi, x, y, x + w - 1, y + h - 1);
    send_cmd(spi, 0x2C);
    
    // Allocate a line buffer on heap to save stack
    uint16_t *line = heap_caps_malloc(w * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!line) {
        ESP_LOGE(TAG, "Line buffer alloc failed");
        return;
    }
    for (int i = 0; i < w; i++) line[i] = sc;
    
    for (int yy = 0; yy < h; yy++) {
        send_data(spi, (uint8_t*)line, w * 2);
    }
    free(line);
}

// --- INIT SEQUENCE (From troubleshooting docs) ---
void init_ili9341_magic(spi_device_handle_t spi) {
    // Soft Reset
    send_cmd(spi, 0x01); vTaskDelay(pdMS_TO_TICKS(120));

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
    // MADCTL - 0x28 (MV=1, BGR=1) for Landscape 320x240
    // Previous 0x48 was Portrait (240x320)
    send_cmd(spi, 0x36); send_data(spi, (uint8_t[]){0x28}, 1);
    // COLMOD
    send_cmd(spi, 0x3A); send_data(spi, (uint8_t[]){0x55}, 1);
    // Frame Rate
    send_cmd(spi, 0xB1); send_data(spi, (uint8_t[]){0x00, 0x18}, 2);
    // Display Function
    send_cmd(spi, 0xB6); send_data(spi, (uint8_t[]){0x08, 0x82, 0x27}, 3);

    // Sleep Out
    send_cmd(spi, 0x11); vTaskDelay(pdMS_TO_TICKS(150)); // Extended delay per docs

    // Display ON
    send_cmd(spi, 0x29); vTaskDelay(pdMS_TO_TICKS(150)); // Extended delay per docs
}

// --- LVGL FLUSH (Real display output) ---
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    if (!s_spi) {
        lv_disp_flush_ready(drv);
        return;
    }

    uint16_t w = area->x2 - area->x1 + 1;
    uint16_t h = area->y2 - area->y1 + 1;
    size_t len = w * h;

    // Set address window for the update area
    set_addr_window(s_spi, area->x1, area->y1, area->x2, area->y2);

    // Send Cmd 0x2C (Memory Write) - handled in set_addr_window? 
    // No, set_addr_window does 2A and 2B. We need 2C before data.
    send_cmd(s_spi, 0x2C);

    // Swap bytes if LVGL is Little Endian but Display needs Big Endian
    // Since CONFIG_LV_COLOR_16_SWAP is NOT set in sdkconfig, we must swap manually.
    // To avoid modifying the const buffer, we might need a temp buffer or just modify it (if allowed)
    // Actually color_p is NOT const in flush_cb signature (lv_color_t *color_p), 
    // but the callback signature in recent LVGL might define it as const or not.
    // In v8 it is usually `lv_color_t * color_p`.
    
    // We modify in place for speed.
    uint16_t *buf16 = (uint16_t *)color_p;
    for (size_t i = 0; i < len; i++) {
        buf16[i] = (buf16[i] >> 8) | (buf16[i] << 8);
    }

    // Send data
    // max_transfer_sz is large enough now (approx 25KB), and typical partial buffer is 12KB.
    send_data(s_spi, (uint8_t*)color_p, len * 2);

    lv_disp_flush_ready(drv);
}

static void lvgl_tick_task(void *arg) {
    while(1) {
        lv_tick_inc(10);
        vTaskDelay(pdMS_TO_TICKS(10)); // Ensure non-zero delay (min 1 tick if 100Hz)
    }
}

void init_lvgl_headless_test(void) {
    ESP_LOGI("LVGL_TEST", "Initializing LVGL core...");
    lv_init();

    // Alloc draw buffer (20 lines)
    // 320 * 20 * 2 bytes = 12,800 bytes
    // Note: We need to handle color swapping in flush_cb if CONFIG_LV_COLOR_16_SWAP is not set.
    static lv_color_t *buf1 = NULL;
    buf1 = (lv_color_t *)heap_caps_malloc(LCD_W * 20 * sizeof(lv_color_t), MALLOC_CAP_DMA);
    static lv_disp_draw_buf_t draw_buf;
    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, LCD_W * 20);

    // Register Driver
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_W;
    disp_drv.ver_res = LCD_H;
    disp_drv.flush_cb = lvgl_flush_cb; // Use real flush callback
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    // Create a Test Object (Label)
    lv_obj_t *label = lv_label_create(lv_scr_act());
    lv_label_set_text(label, "LVGL Headless Test");
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);

    // --- EXPANDED TEST: Button & Styles ---
    // 1. Create a button
    lv_obj_t *btn = lv_btn_create(lv_scr_act());
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_size(btn, 100, 40);

    // 2. Add label to button
    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "Click Me");
    lv_obj_center(btn_label);

    // Force layout update immediately to get correct coordinates for logging
    lv_obj_update_layout(btn);

    // 3. Log object properties to prove they exist in memory
    ESP_LOGI("LVGL_TEST", "Button Created at X:%d Y:%d Size:%dx%d", 
             lv_obj_get_x(btn), lv_obj_get_y(btn), 
             lv_obj_get_width(btn), lv_obj_get_height(btn));
    
    // Create tick task with higher priority but allowing idle
    xTaskCreate(lvgl_tick_task, "lv_tick", 4096, NULL, 5, NULL);
    
    ESP_LOGI("LVGL_TEST", "LVGL Initialized and Test Object Created.");
}

// --- MAIN APPLICATION ---
void app_main(void)
{
    // 1. GPIO Init
    gpio_set_direction(PIN_DC, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_RST, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_CS, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_BCKL, GPIO_MODE_OUTPUT);
    
    gpio_set_pull_mode(PIN_CS, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_DC, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_RST, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(PIN_BCKL, GPIO_PULLUP_ONLY);

    gpio_set_level(PIN_CS, 1);
    gpio_set_level(PIN_BCKL, 0); // Backlight OFF during init

    // 2. SPI Init (Mode 3, 10MHz as per docs)
    ESP_LOGI(TAG, "Initializing SPI Bus...");
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_MOSI,
        .sclk_io_num = PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_W * 40 * 2 + 100 // Increase buffer size for LVGL flush (approx 25KB)
    };
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 10 * 1000 * 1000, // 10MHz safe start
        .mode = 3,                          // SPI Mode 3
        .spics_io_num = PIN_CS,
        .queue_size = 7,
    };
    // Assign to global handle
    spi_bus_add_device(SPI2_HOST, &devcfg, &s_spi);

    // 3. Hardware Reset
    ESP_LOGI(TAG, "Hardware Reset...");
    gpio_set_level(PIN_RST, 0); vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_level(PIN_RST, 1); vTaskDelay(pdMS_TO_TICKS(500));

    // 4. TFT Init
    ESP_LOGI(TAG, "Initializing ILI9341...");
    init_ili9341_magic(s_spi);

    // 5. Draw Tri-Color Bars (The "Feature 1" requirement)
    ESP_LOGI(TAG, "Drawing Tri-Color Bars...");
    // Landscape: 320 width. 
    // Red: 0 to 106 (width 107)
    // Green: 107 to 213 (width 107)
    // Blue: 214 to 319 (width 106)
    // Total: 107 + 107 + 106 = 320
    fill_rect(s_spi, 0,   0, 107, 240, 0xF800); // Red
    fill_rect(s_spi, 107, 0, 107, 240, 0x07E0); // Green
    fill_rect(s_spi, 214, 0, 106, 240, 0x001F); // Blue
    
    // 6. Turn Backlight ON
    ESP_LOGI(TAG, "Backlight ON");
    gpio_set_level(PIN_BCKL, 1);

    // 7. Feature 2: LVGL Integration Test (Headless)
    ESP_LOGI(TAG, "Starting LVGL Headless Test...");
    init_lvgl_headless_test();

    // 8. Main Loop
    while (1) {
        // Run LVGL timer to process internal logic (animations, layout, etc.)
        // Even without a visible display, this proves LVGL runtime is healthy.
        lv_timer_handler();
        
        // Feed watchdog explicitly if loop takes too long, though vTaskDelay should yield
        
        // Log heartbeat occasionally
        static int count = 0;
        if (count++ % 100 == 0) {
            ESP_LOGI(TAG, "Main loop running... LVGL active in background.");
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
