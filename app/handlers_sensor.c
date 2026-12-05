#include <stdio.h>
#include <stdlib.h>
#include "esp_camera.h"
#include "esp_log.h"
#include "handlers.h"
#include "http_util.h"

static const char *TAG = "sensor";

esp_err_t xclk_handler(httpd_req_t *req)
{
    char *q = NULL;
    if (http_query_get(req, &q) != ESP_OK) return ESP_FAIL;
    int mhz;
    bool ok = http_query_int(q, "xclk", &mhz);
    free(q);
    if (!ok) return httpd_resp_send_404(req);

    ESP_LOGI(TAG, "set XCLK %d MHz", mhz);
    sensor_t *s = esp_camera_sensor_get();
    return http_send_result(req, s->set_xclk(s, LEDC_TIMER_0, mhz));
}

esp_err_t reg_handler(httpd_req_t *req)
{
    char *q = NULL;
    if (http_query_get(req, &q) != ESP_OK) return ESP_FAIL;
    int reg, mask, val;
    bool ok = http_query_int(q, "reg", &reg) && http_query_int(q, "mask", &mask) && http_query_int(q, "val", &val);
    free(q);
    if (!ok) return httpd_resp_send_404(req);

    ESP_LOGI(TAG, "set reg 0x%02x mask 0x%02x = 0x%02x", reg, mask, val);
    sensor_t *s = esp_camera_sensor_get();
    return http_send_result(req, s->set_reg(s, reg, mask, val));
}

esp_err_t greg_handler(httpd_req_t *req)
{
    char *q = NULL;
    if (http_query_get(req, &q) != ESP_OK) return ESP_FAIL;
    int reg, mask;
    bool ok = http_query_int(q, "reg", &reg) && http_query_int(q, "mask", &mask);
    free(q);
    if (!ok) return httpd_resp_send_404(req);

    sensor_t *s = esp_camera_sensor_get();
    int val = s->get_reg(s, reg, mask);
    if (val < 0) return httpd_resp_send_500(req);
    ESP_LOGI(TAG, "get reg 0x%02x mask 0x%02x = 0x%02x", reg, mask, val);

    char out[16];
    snprintf(out, sizeof(out), "%d", val);
    http_cors(req);
    return httpd_resp_send(req, out, HTTPD_RESP_USE_STRLEN);
}

esp_err_t pll_handler(httpd_req_t *req)
{
    char *q = NULL;
    if (http_query_get(req, &q) != ESP_OK) return ESP_FAIL;
    int bypass = http_query_int_or(q, "bypass", 0);
    int mul = http_query_int_or(q, "mul", 0);
    int sys = http_query_int_or(q, "sys", 0);
    int root = http_query_int_or(q, "root", 0);
    int pre = http_query_int_or(q, "pre", 0);
    int seld5 = http_query_int_or(q, "seld5", 0);
    int pclken = http_query_int_or(q, "pclken", 0);
    int pclk = http_query_int_or(q, "pclk", 0);
    free(q);

    ESP_LOGI(TAG, "set PLL bypass %d mul %d sys %d root %d pre %d seld5 %d pclken %d pclk %d",
             bypass, mul, sys, root, pre, seld5, pclken, pclk);
    sensor_t *s = esp_camera_sensor_get();
    return http_send_result(req, s->set_pll(s, bypass, mul, sys, root, pre, seld5, pclken, pclk));
}

esp_err_t resolution_handler(httpd_req_t *req)
{
    char *q = NULL;
    if (http_query_get(req, &q) != ESP_OK) return ESP_FAIL;
    int sx = http_query_int_or(q, "sx", 0), sy = http_query_int_or(q, "sy", 0);
    int ex = http_query_int_or(q, "ex", 0), ey = http_query_int_or(q, "ey", 0);
    int offx = http_query_int_or(q, "offx", 0), offy = http_query_int_or(q, "offy", 0);
    int tx = http_query_int_or(q, "tx", 0), ty = http_query_int_or(q, "ty", 0);
    int ox = http_query_int_or(q, "ox", 0), oy = http_query_int_or(q, "oy", 0);
    bool scale = http_query_int_or(q, "scale", 0) == 1;
    bool binning = http_query_int_or(q, "binning", 0) == 1;
    free(q);

    ESP_LOGI(TAG, "set window start %d,%d end %d,%d offset %d,%d total %d,%d output %d,%d scale %d binning %d",
             sx, sy, ex, ey, offx, offy, tx, ty, ox, oy, scale, binning);
    sensor_t *s = esp_camera_sensor_get();
    return http_send_result(req, s->set_res_raw(s, sx, sy, ex, ey, offx, offy, tx, ty, ox, oy, scale, binning));
}
