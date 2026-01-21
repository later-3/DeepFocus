idf_component_register(SRCS "src/robot_core.c"
                       INCLUDE_DIRS "include"
                       REQUIRES robot_hal robot_face robot_settings robot_camera mbedtls robot_wifi robot_web robot_pomodoro)
