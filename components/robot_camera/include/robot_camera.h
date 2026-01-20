#pragma once

#include "esp_err.h"
#include "esp_camera.h"

// Initialize Camera
esp_err_t robot_camera_init(void);

// Capture a frame
camera_fb_t* robot_camera_capture(void);

// Return frame buffer
void robot_camera_return(camera_fb_t *fb);
