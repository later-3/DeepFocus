#include "robot_settings.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "robot_settings";

static lv_obj_t *s_settings_scr = NULL;

static void event_handler(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_target(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "Clicked: %s", lv_list_get_btn_text(lv_obj_get_parent(obj), obj));
    }
}

void robot_settings_init(void)
{
    ESP_LOGI(TAG, "Initializing Settings UI...");
    
    // Create a dedicated screen for settings
    s_settings_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_settings_scr, lv_color_black(), LV_PART_MAIN);

    // Create a List (Menu)
    lv_obj_t * list = lv_list_create(s_settings_scr);
    lv_obj_set_size(list, 280, 200);
    lv_obj_center(list);
    
    // Add Header
    lv_obj_t * label = lv_label_create(s_settings_scr);
    lv_label_set_text(label, "Settings");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);

    // Add Items
    lv_obj_t * btn;
    
    lv_list_add_text(list, "Connectivity");
    btn = lv_list_add_btn(list, LV_SYMBOL_WIFI, "Wi-Fi");
    lv_obj_add_event_cb(btn, event_handler, LV_EVENT_CLICKED, NULL);
    
    btn = lv_list_add_btn(list, LV_SYMBOL_BLUETOOTH, "Bluetooth");
    lv_obj_add_event_cb(btn, event_handler, LV_EVENT_CLICKED, NULL);

    lv_list_add_text(list, "System");
    btn = lv_list_add_btn(list, LV_SYMBOL_VOLUME_MAX, "Volume");
    lv_obj_add_event_cb(btn, event_handler, LV_EVENT_CLICKED, NULL);
    
    btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, "About");
    lv_obj_add_event_cb(btn, event_handler, LV_EVENT_CLICKED, NULL);
    
    // Add "Back" button at bottom (Temporary, for testing)
    lv_obj_t * back_btn = lv_btn_create(s_settings_scr);
    lv_obj_align(back_btn, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_size(back_btn, 80, 30);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x555555), LV_PART_MAIN);
    
    lv_obj_t * back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "BACK");
    lv_obj_center(back_label);
}

lv_obj_t* robot_settings_get_screen(void) {
    return s_settings_scr;
}
