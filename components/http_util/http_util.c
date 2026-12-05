#include "http_util.h"
#include <stdlib.h>

esp_err_t http_query_get(httpd_req_t *req, char **out)
{
    size_t len = httpd_req_get_url_query_len(req) + 1;
    if (len > 1) {
        char *buf = malloc(len);
        if (!buf) {
            httpd_resp_send_500(req);
            return ESP_FAIL;
        }
        if (httpd_req_get_url_query_str(req, buf, len) == ESP_OK) {
            *out = buf;
            return ESP_OK;
        }
        free(buf);
    }
    httpd_resp_send_404(req);
    return ESP_FAIL;
}

bool http_query_int(const char *query, const char *key, int *out)
{
    char val[16];
    if (httpd_query_key_value(query, key, val, sizeof(val)) != ESP_OK) {
        return false;
    }
    *out = atoi(val);
    return true;
}

int http_query_int_or(const char *query, const char *key, int def)
{
    int v;
    return http_query_int(query, key, &v) ? v : def;
}

void http_cors(httpd_req_t *req)
{
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
}

esp_err_t http_send_result(httpd_req_t *req, int res)
{
    if (res) {
        return httpd_resp_send_500(req);
    }
    http_cors(req);
    return httpd_resp_send(req, NULL, 0);
}

