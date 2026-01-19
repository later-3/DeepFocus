#pragma once

#include <stdint.h>
#include <stddef.h>

// LCD Resolution
#define ROBOT_LCD_W 320
#define ROBOT_LCD_H 240

// Initialization
void robot_hal_init(void);

// LCD Control
void robot_hal_lcd_init(void);
void robot_hal_lcd_flush(int x1, int y1, int x2, int y2, const void *color_data);
void robot_hal_lcd_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

// Backlight Control
void robot_hal_backlight_on(void);
void robot_hal_backlight_off(void);
