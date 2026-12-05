#include <stdlib.h>
#include "esp_camera.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "camera.h"
#include "handlers.h"
#include "http_util.h"
#include "img_converters.h"
#include "led_flash.h"

static const char *TAG = "capture";

typedef struct {
    httpd_req_t *req;
    size_t len;
} jpg_chunking_t;

static size_t jpg_encode_stream(void *arg, size_t index, const void *data, size_t len)
{
    jpg_chunking_t *j = arg;
    if (!index) {
        j->len = 0;
    }
    if (httpd_resp_send_chunk(j->req, data, len) != ESP_OK) {
        return 0;
    }
    j->len += len;
    return len;
}

esp_err_t capture_handler(httpd_req_t *req)
{
    int64_t start = esp_timer_get_time();

    // The LED needs ~150ms to be visible in the frame
    led_flash_enable(true);
    vTaskDelay(pdMS_TO_TICKS(150));
    camera_fb_t *fb = esp_camera_fb_get();
    led_flash_enable(false);

    if (!fb) {
        ESP_LOGE(TAG, "capture failed");
        return httpd_resp_send_500(req);
    }

    char ts[24];
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    httpd_resp_set_hdr(req, "X-Timestamp", camera_fb_timestamp(fb, ts, sizeof(ts)));
    http_cors(req);

    esp_err_t res;
    size_t len;
    if (fb->format == PIXFORMAT_JPEG) {
        len = fb->len;
        res = httpd_resp_send(req, (const char *)fb->buf, fb->len);
    } else {
        jpg_chunking_t chunk = {req, 0};
        res = frame2jpg_cb(fb, 80, jpg_encode_stream, &chunk) ? ESP_OK : ESP_FAIL;
        httpd_resp_send_chunk(req, NULL, 0);
        len = chunk.len;
    }
    esp_camera_fb_return(fb);

    ESP_LOGI(TAG, "JPG: %uB %lldms", (unsigned)len, (esp_timer_get_time() - start) / 1000);
    return res;
}

esp_err_t bmp_handler(httpd_req_t *req)
{
    int64_t start = esp_timer_get_time();
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        ESP_LOGE(TAG, "capture failed");
        return httpd_resp_send_500(req);
    }

    char ts[24];
    httpd_resp_set_type(req, "image/x-windows-bmp");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.bmp");
    httpd_resp_set_hdr(req, "X-Timestamp", camera_fb_timestamp(fb, ts, sizeof(ts)));
    http_cors(req);

    uint8_t *buf = NULL;
    size_t len = 0;
    bool converted = frame2bmp(fb, &buf, &len);
    esp_camera_fb_return(fb);
    if (!converted) {
        ESP_LOGE(TAG, "BMP conversion failed");
        return httpd_resp_send_500(req);
    }

    esp_err_t res = httpd_resp_send(req, (const char *)buf, len);
    free(buf);
    ESP_LOGI(TAG, "BMP: %uB %lldms", (unsigned)len, (esp_timer_get_time() - start) / 1000);
    return res;
}
