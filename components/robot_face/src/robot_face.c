#include "robot_face.h"
#include "esp_log.h"
#include "lvgl.h"
#include "robot_hal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_random.h"

static const char *TAG = "robot_face";

// Internal State
static lv_obj_t *s_face_scr = NULL;
static lv_obj_t *s_left_eye = NULL;
static lv_obj_t *s_right_eye = NULL;
static robot_face_mood_t s_current_mood = ROBOT_FACE_MOOD_NORMAL;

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

// --- EYE CREATION ---
lv_obj_t* robot_face_create_eye(lv_obj_t *parent) {
    // Create a base object (Rectangle)
    lv_obj_t *eye = lv_obj_create(parent);
    
    // Remove default scrolling and borders
    lv_obj_clear_flag(eye, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(eye, 0, LV_PART_MAIN);
    
    // Set default size (e.g. 80x100)
    lv_obj_set_size(eye, 80, 100);
    
    // Set default style (White, Roundness)
    lv_obj_set_style_bg_color(eye, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_radius(eye, 40, LV_PART_MAIN); // Fully rounded (Pill shape)
    
    return eye;
}

// --- ANIMATIONS ---

// Blink Animation Callback
// Value 0: Open (Height 100%), Value 100: Closed (Height ~10%)
static void anim_blink_cb(void *var, int32_t v) {
    if (s_current_mood != ROBOT_FACE_MOOD_NORMAL) return; // Only blink in normal mode

    lv_obj_t *eye = (lv_obj_t *)var;
    int32_t base_h = 100; // Normal height
    int32_t min_h = 5;    // Closed height
    
    // Calculate current height based on animation value (0..100)
    // 0 -> base_h
    // 100 -> min_h
    int32_t h = base_h - ((base_h - min_h) * v) / 100;
    
    lv_obj_set_height(eye, h);
}

// Trigger a single blink
void robot_face_blink(void) {
    if (!s_left_eye || !s_right_eye) return;

    // Blink duration: 200ms close, 200ms open
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_left_eye);
    lv_anim_set_exec_cb(&a, anim_blink_cb);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_time(&a, 150);
    lv_anim_set_playback_time(&a, 150);
    lv_anim_set_repeat_count(&a, 1); // Play once (close then open)
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);

    // Apply same animation to right eye
    lv_anim_set_var(&a, s_right_eye);
    lv_anim_start(&a);
}

// Timer to trigger auto-blinking
static void blink_timer_cb(lv_timer_t *timer) {
    // Randomize next blink interval (between 2s and 6s)
    uint32_t next_interval = 2000 + (esp_random() % 4000);
    lv_timer_set_period(timer, next_interval);
    
    robot_face_blink();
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

    // --- FACE UI SETUP ---
    
    // 1. Set Screen Background to Black
    s_face_scr = lv_scr_act();
    lv_obj_set_style_bg_color(s_face_scr, lv_color_black(), LV_PART_MAIN);

    // 2. Create Eyes
    s_left_eye = robot_face_create_eye(s_face_scr);
    s_right_eye = robot_face_create_eye(s_face_scr);

    // 3. Position Eyes
    // Align relative to center
    // Screen is 320 wide. Center is 160.
    // Let's put them at +/- 60px from center?
    lv_obj_align(s_left_eye, LV_ALIGN_CENTER, -60, 0);
    lv_obj_align(s_right_eye, LV_ALIGN_CENTER, 60, 0);
    
    ESP_LOGI(TAG, "Robot Eyes Created");
    
    // Default Mood
    robot_face_set_mood(ROBOT_FACE_MOOD_NORMAL);

    // Start Auto-Blink Timer (Initial delay 2s)
    lv_timer_create(blink_timer_cb, 2000, NULL);
}

lv_obj_t* robot_face_get_screen(void) {
    return s_face_scr;
}

// --- MOOD CONTROL ---
void robot_face_set_mood(robot_face_mood_t mood) {
    s_current_mood = mood;
    if (!s_left_eye || !s_right_eye) return;

    switch (mood) {
        case ROBOT_FACE_MOOD_SLEEP:
            // Sleep: Eyes become thin lines
            lv_obj_set_size(s_left_eye, 80, 10);
            lv_obj_set_size(s_right_eye, 80, 10);
            lv_obj_set_style_radius(s_left_eye, 5, LV_PART_MAIN);
            lv_obj_set_style_radius(s_right_eye, 5, LV_PART_MAIN);
            break;
            
        case ROBOT_FACE_MOOD_HAPPY:
            // Happy: Eyes become wider and shorter (squinting smile)
            // Or maybe inverted arc? For now just wide and short.
            lv_obj_set_size(s_left_eye, 90, 40);
            lv_obj_set_size(s_right_eye, 90, 40);
            lv_obj_set_style_radius(s_left_eye, 20, LV_PART_MAIN);
            lv_obj_set_style_radius(s_right_eye, 20, LV_PART_MAIN);
            break;

        case ROBOT_FACE_MOOD_ANGRY:
            // Angry: Ideally needs a mask. For now, tall and narrow?
            // Or maybe small pupils?
            lv_obj_set_size(s_left_eye, 60, 100);
            lv_obj_set_size(s_right_eye, 60, 100);
            lv_obj_set_style_radius(s_left_eye, 20, LV_PART_MAIN);
            lv_obj_set_style_radius(s_right_eye, 20, LV_PART_MAIN);
            break;

        case ROBOT_FACE_MOOD_NORMAL:
        default:
            // Normal: 80x100 Pill shape
            lv_obj_set_size(s_left_eye, 80, 100);
            lv_obj_set_size(s_right_eye, 80, 100);
            lv_obj_set_style_radius(s_left_eye, 40, LV_PART_MAIN);
            lv_obj_set_style_radius(s_right_eye, 40, LV_PART_MAIN);
            break;
    }
}

robot_face_mood_t robot_face_get_mood(void) {
    return s_current_mood;
}

// --- LVGL HANDLER TASK ---
// This should be called periodically in the main loop or a dedicated task
void robot_face_update(void) {
    lv_timer_handler();
}
