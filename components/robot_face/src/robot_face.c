#include "robot_face.h"
#include "esp_log.h"
#include "lvgl.h"
#include "robot_hal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"

static const char *TAG = "robot_face";

// --- LVGL FLUSH CALLBACK ---
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    // Note: robot_hal_lcd_flush expects raw data. 
    // We assume color_p is already in correct format or we swap here.
    // In Task 1.2 we moved swapping logic to HAL or kept it in flush_cb. 
    // Let's implement swapping here as it's LVGL specific (Little Endian) vs Display (Big Endian).
    
    uint16_t w = area->x2 - area->x1 + 1;
    uint16_t h = area->y2 - area->y1 + 1;
    size_t len = w * h;

    // Swap bytes manually (Little Endian -> Big Endian)
    // Modify in place if allowed, or we rely on the buffer being writable (it usually is for flush)
    uint16_t *buf16 = (uint16_t *)color_p;
    for (size_t i = 0; i < len; i++) {
        buf16[i] = (buf16[i] >> 8) | (buf16[i] << 8);
    }

    // Use HAL to flush
    robot_hal_lcd_flush(area->x1, area->y1, area->x2, area->y2, color_p);

    lv_disp_flush_ready(drv);
}

// --- LVGL TICK TASK ---
static void lvgl_tick_task(void *arg) {
    while(1) {
        lv_tick_inc(10);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// --- LVGL INITIALIZATION ---
void robot_face_init(void)
{
    ESP_LOGI(TAG, "Initializing LVGL core...");
    lv_init();

    // 1. Alloc draw buffer
    // 320 * 20 * 2 bytes = 12,800 bytes
    static lv_color_t *buf1 = NULL;
    buf1 = (lv_color_t *)heap_caps_malloc(ROBOT_LCD_W * 20 * sizeof(lv_color_t), MALLOC_CAP_DMA);
    if (!buf1) {
        ESP_LOGE(TAG, "LVGL buffer alloc failed");
        return;
    }
    static lv_disp_draw_buf_t draw_buf;
    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, ROBOT_LCD_W * 20);

    // 2. Register Display Driver
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = ROBOT_LCD_W;
    disp_drv.ver_res = ROBOT_LCD_H;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    // 3. Create tick task
    xTaskCreate(lvgl_tick_task, "lv_tick", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "Robot Face (LVGL) initialized");

    // --- TEST UI (Temporary) ---
    // Create a Test Object (Label)
    lv_obj_t *label = lv_label_create(lv_scr_act());
    lv_label_set_text(label, "Robot Face Active");
    lv_obj_align(label, LV_ALIGN_CENTER, 0, -20);

    // Create a Button
    lv_obj_t *btn = lv_btn_create(lv_scr_act());
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_size(btn, 100, 40);
    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "Click Me");
    lv_obj_center(btn_label);
    
    // Force layout update
    lv_obj_update_layout(btn);
}

// --- LVGL HANDLER TASK ---
// This should be called periodically in the main loop or a dedicated task
void robot_face_update(void) {
    lv_timer_handler();
}
