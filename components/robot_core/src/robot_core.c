#include "robot_core.h"
#include "esp_log.h"
#include "robot_hal.h"
#include "robot_face.h"
#include "robot_settings.h"
#include "robot_camera.h"
#include "robot_wifi.h"
#include "robot_web.h"
#include "robot_pomodoro.h"
#include "lvgl.h"
#include "mbedtls/base64.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "robot_core";
static robot_mode_t s_current_mode = ROBOT_MODE_PET;

// --- EVENT HANDLERS ---

// Handle Long Press on Face Screen -> Go to Settings
static void face_screen_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_LONG_PRESSED) {
        ESP_LOGI(TAG, "Long Press Detected! Switching to Settings...");
        robot_core_switch_mode(ROBOT_MODE_SETTINGS);
    }
}

// Handle Click on Back Button (we need to find the back button, 
// or simpler: handle Long Press on Settings Screen to go back)
static void settings_screen_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_LONG_PRESSED) { // Or GESTURE_SWIPE_RIGHT
        ESP_LOGI(TAG, "Long Press Detected! Switching to Pet Mode...");
        robot_core_switch_mode(ROBOT_MODE_PET);
    }
}

// --- CAMERA TEST TASK (Disabled) ---
/*
static void camera_test_task(void *arg) {
    while (1) {
        // ... (code removed) ...
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
*/

// --- CORE FUNCTIONS ---
void robot_core_switch_mode(robot_mode_t mode) {
    if (mode == s_current_mode) return;

    lv_obj_t *target_scr = NULL;
    lv_scr_load_anim_t anim_type = LV_SCR_LOAD_ANIM_NONE;

    switch (mode) {
        case ROBOT_MODE_SETTINGS:
            target_scr = robot_settings_get_screen();
            anim_type = LV_SCR_LOAD_ANIM_MOVE_LEFT; // Slide in from right
            break;
            
        case ROBOT_MODE_PET:
            target_scr = robot_face_get_screen();
            anim_type = LV_SCR_LOAD_ANIM_MOVE_RIGHT; // Slide back to right
            break;

        case ROBOT_MODE_POMODORO:
            target_scr = robot_pomodoro_get_screen();
            anim_type = LV_SCR_LOAD_ANIM_FADE_ON;
            robot_pomodoro_start();
            break;
    }

    if (target_scr) {
        lv_scr_load_anim(target_scr, anim_type, 300, 0, false);
        s_current_mode = mode;
        ESP_LOGI(TAG, "Switched to mode: %d", mode);
    }
}

void robot_core_init(void)
{
    ESP_LOGI(TAG, "Robot Core initialized");
    robot_hal_init();

    // Init WiFi (Optional for Pomodoro, but okay to keep if no pin conflict)
    // robot_wifi_init();

    // Init Web Server (Disabled for Pomodoro Phase)
    // robot_web_init();
    
    // Init Camera (Disabled to save pins for LCD)
    /*
    if (robot_camera_init() == ESP_OK) {
        ESP_LOGI(TAG, "Camera verified!");
        // xTaskCreate(camera_test_task, "cam_test", 4096, NULL, 5, NULL);
    } else {
        ESP_LOGE(TAG, "Camera init failed!");
    }
    */

    // Init Face UI (Main Pomodoro Interface)
    robot_face_init();
    robot_settings_init();
    robot_pomodoro_init();
    
    // Set initial screen to POMODORO
    lv_scr_load(robot_pomodoro_get_screen());
    s_current_mode = ROBOT_MODE_POMODORO;
    robot_pomodoro_start();
    
    // Register event callbacks for switching modes
    // Long press on Pomodoro -> Go to Pet Mode? Or Settings?
    lv_obj_add_event_cb(robot_pomodoro_get_screen(), face_screen_event_cb, LV_EVENT_LONG_PRESSED, NULL);

    lv_obj_add_event_cb(robot_face_get_screen(), face_screen_event_cb, LV_EVENT_LONG_PRESSED, NULL);
    lv_obj_add_event_cb(robot_settings_get_screen(), settings_screen_event_cb, LV_EVENT_LONG_PRESSED, NULL);
}
