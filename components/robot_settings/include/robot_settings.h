#pragma once

#include "lvgl.h"

// Initialization
void robot_settings_init(void);

// Get the settings screen object (for switching)
lv_obj_t* robot_settings_get_screen(void);
