idf_component_register(SRCS "hello_world_main.c"
                       PRIV_REQUIRES spi_flash esp_lcd driver esp_timer lvgl esp_lcd_ili9341 robot_core
                       INCLUDE_DIRS "")
