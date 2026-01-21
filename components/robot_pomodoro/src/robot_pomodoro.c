#include "robot_pomodoro.h"
#include "robot_face.h" // We will reuse face or embed it
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "robot_pomodoro";

static lv_obj_t *s_scr = NULL;
static lv_obj_t *s_label_time = NULL;
static lv_obj_t *s_label_status = NULL;
static lv_timer_t *s_timer = NULL;

#define WORK_TIME_SEC (30 * 60)
#define REST_TIME_SEC (10 * 60)

typedef enum {
    POMODORO_WORK,
    POMODORO_REST
} pomodoro_state_t;

static pomodoro_state_t s_state = POMODORO_WORK;
static int32_t s_remaining_sec = WORK_TIME_SEC;

static void update_ui(void) {
    if (!s_label_time) return;

    int min = s_remaining_sec / 60;
    int sec = s_remaining_sec % 60;
    
    lv_label_set_text_fmt(s_label_time, "%02d:%02d", min, sec);
    
    if (s_state == POMODORO_WORK) {
        lv_label_set_text(s_label_status, "FOCUS");
        lv_obj_set_style_text_color(s_label_status, lv_color_hex(0xFF5555), 0); // Reddish
    } else {
        lv_label_set_text(s_label_status, "RELAX");
        lv_obj_set_style_text_color(s_label_status, lv_color_hex(0x55FF55), 0); // Greenish
    }
}

static void timer_cb(lv_timer_t *timer) {
    if (s_remaining_sec > 0) {
        s_remaining_sec--;
    } else {
        // Switch state
        if (s_state == POMODORO_WORK) {
            s_state = POMODORO_REST;
            s_remaining_sec = REST_TIME_SEC;
            // TODO: Change Face Expression to HAPPY/SLEEP
        } else {
            s_state = POMODORO_WORK;
            s_remaining_sec = WORK_TIME_SEC;
            // TODO: Change Face Expression to NORMAL/FOCUS
        }
    }
    update_ui();
}

void robot_pomodoro_init(void) {
    s_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_scr, lv_color_black(), 0);

    // Reuse Robot Face? 
    // Ideally we want the face in the background. 
    // Since robot_face uses a dedicated screen, we might need to refactor robot_face 
    // to allow creating eyes on an arbitrary parent object.
    // For now, let's just create a simple UI first.
    
    // Time Label (Big Font)
    s_label_time = lv_label_create(s_scr);
    lv_obj_set_style_text_font(s_label_time, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_label_time, lv_color_white(), 0);
    lv_obj_align(s_label_time, LV_ALIGN_CENTER, 0, 0);

    // Status Label
    s_label_status = lv_label_create(s_scr);
    lv_obj_set_style_text_font(s_label_status, &lv_font_montserrat_28, 0);
    lv_obj_align(s_label_status, LV_ALIGN_BOTTOM_MID, 0, -30);

    update_ui();

    ESP_LOGI(TAG, "Pomodoro UI Initialized");
}

lv_obj_t* robot_pomodoro_get_screen(void) {
    return s_scr;
}

void robot_pomodoro_start(void) {
    if (!s_timer) {
        s_timer = lv_timer_create(timer_cb, 1000, NULL);
    }
    lv_timer_resume(s_timer);
}

void robot_pomodoro_stop(void) {
    if (s_timer) {
        lv_timer_pause(s_timer);
    }
}
