/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "robot_core.h"
#include "robot_hal.h"
#include "robot_face.h"

static const char *TAG = "YeQi_Car";

// --- MAIN APPLICATION ---
void app_main(void)
{
    // Initialize Robot Core (New Architecture)
    robot_core_init();

    // 8. Main Loop
    while (1) {
        // Run LVGL timer to process internal logic (animations, layout, etc.)
        // Even without a visible display, this proves LVGL runtime is healthy.
        robot_face_update();
        
        // Feed watchdog explicitly if loop takes too long, though vTaskDelay should yield
        
        // Log heartbeat occasionally
        static int count = 0;
        if (count++ % 100 == 0) {
            ESP_LOGI(TAG, "Main loop running... LVGL active in background.");
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
