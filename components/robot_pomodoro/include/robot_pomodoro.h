#pragma once

#include "esp_err.h"
#include "lvgl.h"

// Init Pomodoro UI and Logic
void robot_pomodoro_init(void);

// Get the Pomodoro Screen Object
lv_obj_t* robot_pomodoro_get_screen(void);

// Start the timer
void robot_pomodoro_start(void);

// Stop/Pause
void robot_pomodoro_stop(void);
