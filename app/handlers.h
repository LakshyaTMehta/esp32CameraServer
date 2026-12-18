#pragma once
#include "esp_http_server.h"

// handlers_stream.c: GET /stream, MJPEG
esp_err_t stream_handler(httpd_req_t *req);
