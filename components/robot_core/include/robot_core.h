#pragma once

typedef enum {
    ROBOT_MODE_PET = 0,
    ROBOT_MODE_SETTINGS,
    ROBOT_MODE_POMODORO
} robot_mode_t;

void robot_core_init(void);

// Switch between modes
void robot_core_switch_mode(robot_mode_t mode);
