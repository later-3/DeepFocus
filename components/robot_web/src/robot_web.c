#include "robot_web.h"
#include "robot_camera.h"
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "cJSON.h"

static const char *TAG = "robot_web";

#define PART_BOUNDARY "123456789000000000000987654321"
static const char* _STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* _STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* _STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

// --- HANDLERS ---

// MJPEG Stream Handler
static esp_err_t camera_handler(httpd_req_t *req) {
    camera_fb_t *fb = NULL;
    esp_err_t res = ESP_OK;
    size_t _jpg_buf_len;
    uint8_t * _jpg_buf;
    char * part_buf[64];

    res = httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);
    if(res != ESP_OK){
        return res;
    }

    while(true){
        fb = robot_camera_capture();
        if(!fb){
            ESP_LOGE(TAG, "Camera capture failed");
            res = ESP_FAIL;
            break;
        }

        if(fb->format != PIXFORMAT_JPEG){
            // Should not happen if camera is init as JPEG
            ESP_LOGE(TAG, "Camera format not JPEG");
            robot_camera_return(fb);
            res = ESP_FAIL;
            break;
        } else {
            _jpg_buf_len = fb->len;
            _jpg_buf = fb->buf;
        }

        if(res == ESP_OK){
            res = httpd_resp_send_chunk(req, _STREAM_BOUNDARY, strlen(_STREAM_BOUNDARY));
        }
        if(res == ESP_OK){
            size_t hlen = snprintf((char *)part_buf, 64, _STREAM_PART, _jpg_buf_len);
            res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
        }
        if(res == ESP_OK){
            res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
        }
        
        robot_camera_return(fb);
        
        if(res != ESP_OK){
            break;
        }

        // Simple delay to control framerate
        // vTaskDelay(pdMS_TO_TICKS(100)); // 10 FPS
    }
    return res;
}

// Index Page Handler
static esp_err_t index_handler(httpd_req_t *req) {
    const char* resp_str = 
        "<!DOCTYPE html>"
        "<html>"
        "<head>"
        "<meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        "<title>Ye-qi Car Control</title>"
        "<style>"
        "body { font-family: Arial; text-align: center; margin: 0; background: #222; color: #fff; }"
        "h1 { margin: 10px; }"
        "img { width: 100%; max-width: 640px; height: auto; border: 2px solid #555; }"
        ".btn { background: #4CAF50; border: none; color: white; padding: 15px 32px; text-align: center; text-decoration: none; display: inline-block; font-size: 16px; margin: 4px 2px; cursor: pointer; border-radius: 8px; }"
        ".btn-red { background: #f44336; }"
        "</style>"
        "</head>"
        "<body>"
        "<h1>Ye-qi Car Vision</h1>"
        "<div><img src='/camera' /></div>"
        "<br/>"
        "<button class='btn' onclick=\"fetch('/api/mode/pet')\">Pet Mode</button>"
        "<button class='btn btn-red' onclick=\"fetch('/api/mode/settings')\">Settings</button>"
        "</body>"
        "</html>";
    httpd_resp_send(req, resp_str, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// API Handlers (Placeholder for now)
static esp_err_t mode_handler(httpd_req_t *req) {
    char buf[100];
    // Check URL to decide mode
    // For now just return OK
    httpd_resp_send(req, "OK", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// --- INIT ---

esp_err_t robot_web_init(void) {
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;

    // Increase stack size for camera handler
    config.stack_size = 8192; 

    ESP_LOGI(TAG, "Starting web server on port: '%d'", config.server_port);
    if (httpd_start(&server, &config) == ESP_OK) {
        // Register URI handlers
        httpd_uri_t camera_uri = {
            .uri       = "/camera",
            .method    = HTTP_GET,
            .handler   = camera_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &camera_uri);

        httpd_uri_t index_uri = {
            .uri       = "/",
            .method    = HTTP_GET,
            .handler   = index_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &index_uri);
        
        httpd_uri_t api_uri = {
            .uri       = "/api/mode/*",
            .method    = HTTP_GET,
            .handler   = mode_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &api_uri);

        return ESP_OK;
    }

    ESP_LOGI(TAG, "Error starting server!");
    return ESP_FAIL;
}
