#pragma once
#include "esp_http_server.h"

// handlers_page.c
esp_err_t index_handler(httpd_req_t *req);

// handlers_capture.c
esp_err_t capture_handler(httpd_req_t *req);
esp_err_t bmp_handler(httpd_req_t *req);

// handlers_stream.c
esp_err_t stream_handler(httpd_req_t *req);

// handlers_control.c
esp_err_t control_handler(httpd_req_t *req);
esp_err_t status_handler(httpd_req_t *req);

// handlers_sensor.c (low-level sensor tuning)
esp_err_t xclk_handler(httpd_req_t *req);
esp_err_t reg_handler(httpd_req_t *req);
esp_err_t greg_handler(httpd_req_t *req);
esp_err_t pll_handler(httpd_req_t *req);
esp_err_t resolution_handler(httpd_req_t *req);
