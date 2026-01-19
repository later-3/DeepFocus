#pragma once

#include "lvgl.h"

// Face Moods
typedef enum {
    ROBOT_FACE_MOOD_NORMAL = 0,
    ROBOT_FACE_MOOD_SLEEP,
    ROBOT_FACE_MOOD_HAPPY,
    ROBOT_FACE_MOOD_ANGRY,
    ROBOT_FACE_MOOD_CONFUSED
} robot_face_mood_t;

// Initialization
void robot_face_init(void);

// Update loop (for LVGL timer)
void robot_face_update(void);

// Mood Control
void robot_face_set_mood(robot_face_mood_t mood);
robot_face_mood_t robot_face_get_mood(void);

// Eye Creation (Internal use mainly, but exposed if needed)
lv_obj_t* robot_face_create_eye(lv_obj_t *parent);

// Get Screen Object (For switching)
lv_obj_t* robot_face_get_screen(void);
