idf_component_register(SRCS "src/robot_web.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_http_server robot_camera json esp_timer)
