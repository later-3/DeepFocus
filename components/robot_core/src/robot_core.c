#include "robot_core.h"
#include "esp_log.h"
#include "robot_hal.h"
#include "robot_face.h"
#include "robot_settings.h"
#include "robot_camera.h"
#include "robot_wifi.h"
#include "robot_web.h"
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

// --- CAMERA TEST TASK ---
static void camera_test_task(void *arg) {
    while (1) {
        ESP_LOGI(TAG, "Attempting to capture frame...");
        camera_fb_t *fb = robot_camera_capture();
        if (!fb) {
            ESP_LOGE(TAG, "Camera Capture Failed");
        } else {
            ESP_LOGI(TAG, "Frame Captured! Size: %zu bytes, Res: %dx%d, Format: %d", 
                     fb->len, fb->width, fb->height, fb->format);
            
            // Encode to Base64 and print
            size_t olen;
            // Calculate buffer size: 4 * (n + 2) / 3
            size_t b64_len = 4 * ((fb->len + 2) / 3) + 1; // +1 for null terminator
            unsigned char *b64_buf = malloc(b64_len);
            
            if (b64_buf) {
                if (mbedtls_base64_encode(b64_buf, b64_len, &olen, fb->buf, fb->len) == 0) {
                    b64_buf[olen] = '\0';
                    printf("\n--- IMAGE BEGIN ---\n");
                    printf("%s", b64_buf);
                    printf("\n--- IMAGE END ---\n");
                } else {
                    ESP_LOGE(TAG, "Base64 encode failed");
                }
                free(b64_buf);
            } else {
                ESP_LOGE(TAG, "Malloc failed for Base64 buffer");
            }

            robot_camera_return(fb);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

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

    // Init WiFi
    robot_wifi_init();

    // Init Web Server
    robot_web_init();
    
    // Init Camera
    if (robot_camera_init() == ESP_OK) {
        ESP_LOGI(TAG, "Camera verified!");
        // Start Test Task
        xTaskCreate(camera_test_task, "cam_test", 4096, NULL, 5, NULL);
    } else {
        ESP_LOGE(TAG, "Camera init failed!");
    }
    
    robot_face_init();
    robot_settings_init();
    
    // Register Event Handlers for Mode Switching
    lv_obj_t *face_scr = robot_face_get_screen();
    if (face_scr) {
        lv_obj_add_event_cb(face_scr, face_screen_event_cb, LV_EVENT_LONG_PRESSED, NULL);
    }

    lv_obj_t *settings_scr = robot_settings_get_screen();
    if (settings_scr) {
        // Also allow long press on settings background to return
        lv_obj_add_event_cb(settings_scr, settings_screen_event_cb, LV_EVENT_LONG_PRESSED, NULL);
        
        // Find the "BACK" button and attach event?
        // Ideally robot_settings should expose a "set_back_cb" or similar.
        // For now, let's just rely on Long Press on background for consistency.
    }
}
