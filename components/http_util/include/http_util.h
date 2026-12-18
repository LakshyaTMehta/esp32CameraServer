#pragma once
#include <stdbool.h>
#include "esp_http_server.h"

// Reads the URL query into a malloc'd buffer (caller frees).
// On failure it has already sent a 404/500 and returns ESP_FAIL.
esp_err_t http_query_get(httpd_req_t *req, char **out);

// Parses an int query parameter. Returns false if it's missing.
bool http_query_int(const char *query, const char *key, int *out);

// Like http_query_int, but returns `def` when the key is missing.
int http_query_int_or(const char *query, const char *key, int def);

void http_cors(httpd_req_t *req);

// Empty 200 with CORS, or a 500 if `res` is non-zero.
esp_err_t http_send_result(httpd_req_t *req, int res);

// True if the request carries CONFIG_HTTP_API_KEY (X-Api-Key header or key= query), or no
// key is configured. Otherwise it has already sent 401 and returns false:
//     if (!http_authorized(req)) return ESP_OK;
bool http_authorized(httpd_req_t *req);
