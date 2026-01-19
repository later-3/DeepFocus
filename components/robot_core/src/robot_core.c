#include "robot_core.h"
#include "esp_log.h"
#include "robot_hal.h"
#include "robot_face.h"
#include "robot_settings.h"

static const char *TAG = "robot_core";

void robot_core_init(void)
{
    ESP_LOGI(TAG, "Robot Core initialized");
    robot_hal_init();
    robot_face_init();
    robot_settings_init();
}
