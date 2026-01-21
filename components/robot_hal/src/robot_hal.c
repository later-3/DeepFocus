#include "robot_hal.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"

static const char *TAG = "robot_hal";

// --- TFT PINS & CONFIG (Pomodoro Temporary Layout) ---
#define PIN_MOSI 48
#define PIN_CLK  47
#define PIN_CS   45
#define PIN_DC   21
#define PIN_RST  46
#define PIN_BCKL 3

static spi_device_handle_t s_spi = NULL;

// --- SPI UTILS ---
static void send_cmd(spi_device_handle_t spi, uint8_t cmd) {
    gpio_set_level(PIN_DC, 0);
    spi_transaction_t t = { .length = 8, .tx_buffer = &cmd };
    spi_device_polling_transmit(spi, &t);
}

static void send_data(spi_device_handle_t spi, uint8_t *data, size_t len) {
    gpio_set_level(PIN_DC, 1);
    spi_transaction_t t = { .length = 8 * len, .tx_buffer = data };
    spi_device_polling_transmit(spi, &t);
}

static inline uint16_t swap16(uint16_t v) {
    return (v >> 8) | (v << 8);
}

static void set_addr_window(spi_device_handle_t spi, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t data[4];
    send_cmd(spi, 0x2A);
    data[0] = x0 >> 8; data[1] = x0 & 0xFF; data[2] = x1 >> 8; data[3] = x1 & 0xFF;
    send_data(spi, data, 4);
    send_cmd(spi, 0x2B);
    data[0] = y0 >> 8; data[1] = y0 & 0xFF; data[2] = y1 >> 8; data[3] = y1 & 0xFF;
    send_data(spi, data, 4);
}

void robot_hal_lcd_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    if (!s_spi) return;
    
    uint16_t sc = swap16(color);
    set_addr_window(s_spi, x, y, x + w - 1, y + h - 1);
    send_cmd(s_spi, 0x2C);
    
    // Allocate a line buffer on heap to save stack
    uint16_t *line = heap_caps_malloc(w * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!line) {
        ESP_LOGE(TAG, "Line buffer alloc failed");
        return;
    }
    for (int i = 0; i < w; i++) line[i] = sc;
    
    for (int yy = 0; yy < h; yy++) {
        send_data(s_spi, (uint8_t*)line, w * 2);
    }
    free(line);
}

// --- INIT SEQUENCE ---
static void init_ili9341_magic(spi_device_handle_t spi) {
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
    send_cmd(spi, 0x36); send_data(spi, (uint8_t[]){0x28}, 1);
    // COLMOD
    send_cmd(spi, 0x3A); send_data(spi, (uint8_t[]){0x55}, 1);
    // Frame Rate
    send_cmd(spi, 0xB1); send_data(spi, (uint8_t[]){0x00, 0x18}, 2);
    // Display Function
    send_cmd(spi, 0xB6); send_data(spi, (uint8_t[]){0x08, 0x82, 0x27}, 3);

    // Sleep Out
    send_cmd(spi, 0x11); vTaskDelay(pdMS_TO_TICKS(150)); // Extended delay

    // Display ON
    send_cmd(spi, 0x29); vTaskDelay(pdMS_TO_TICKS(150)); // Extended delay
}

void robot_hal_lcd_init(void) {
    if (s_spi) {
        ESP_LOGW(TAG, "LCD already initialized");
        return;
    }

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

    // 2. SPI Init
    ESP_LOGI(TAG, "Initializing SPI Bus...");
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_MOSI,
        .sclk_io_num = PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = ROBOT_LCD_W * 40 * 2 + 100
    };
    // Note: Assuming SPI2_HOST is available. 
    // In IDF 5.x SPI2_HOST is defined.
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 10 * 1000 * 1000, // 10MHz
        .mode = 3,                          // SPI Mode 3
        .spics_io_num = PIN_CS,
        .queue_size = 7,
    };
    spi_bus_add_device(SPI2_HOST, &devcfg, &s_spi);

    // 3. Hardware Reset
    ESP_LOGI(TAG, "Hardware Reset...");
    gpio_set_level(PIN_RST, 0); vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_level(PIN_RST, 1); vTaskDelay(pdMS_TO_TICKS(500));

    // 4. TFT Init
    ESP_LOGI(TAG, "Initializing ILI9341...");
    init_ili9341_magic(s_spi);
}

void robot_hal_lcd_flush(int x1, int y1, int x2, int y2, const void *color_data) {
    if (!s_spi) return;

    uint16_t w = x2 - x1 + 1;
    uint16_t h = y2 - y1 + 1;
    size_t len = w * h;

    set_addr_window(s_spi, x1, y1, x2, y2);
    send_cmd(s_spi, 0x2C);

    // Note: color swapping is done by caller (LVGL) or here?
    // In previous main.c, we did swapping in flush_cb.
    // Ideally HAL should just take bytes.
    // But since LVGL buffer is little endian and screen is big endian,
    // and we don't want to modify const buffer, we usually need to swap.
    // However, for efficiency, the caller often handles this or we assume buffer is writable.
    // Let's assume the caller provides correct data OR we handle swapping here if needed.
    // BUT wait, in main.c we modified the buffer in place:
    // uint16_t *buf16 = (uint16_t *)color_p;
    // for (size_t i = 0; i < len; i++) ...
    
    // To keep HAL clean, it should just send data. 
    // The swapping logic is specific to the LVGL config vs Screen config.
    // Let's blindly send for now, but provide a helper or assume caller did it.
    // Actually, looking at main.c, the swapping was inside `lvgl_flush_cb`.
    // If `lvgl_flush_cb` stays in `robot_face` or `main` (for now), it can do the swapping
    // before calling `robot_hal_lcd_flush`.
    
    send_data(s_spi, (uint8_t*)color_data, len * 2);
}

void robot_hal_backlight_on(void) {
    gpio_set_level(PIN_BCKL, 1);
}

void robot_hal_backlight_off(void) {
    gpio_set_level(PIN_BCKL, 0);
}

void robot_hal_init(void)
{
    ESP_LOGI(TAG, "Robot HAL initialized");
    robot_hal_lcd_init();
    
    // Test Pattern (Tri-color) - Optional, can be removed later
    robot_hal_lcd_fill_rect(0,   0, 107, 240, 0xF800); // Red
    robot_hal_lcd_fill_rect(107, 0, 107, 240, 0x07E0); // Green
    robot_hal_lcd_fill_rect(214, 0, 106, 240, 0x001F); // Blue
    
    robot_hal_backlight_on();
}
