// MJPEG stream on :81/stream.
// Writes the multipart response straight to the socket (no chunked encoding)
// with Nagle off, so each frame goes out as soon as it's captured.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "camera.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "handlers.h"
#include "img_converters.h"
#include "led_flash.h"
#include "lwip/sockets.h"
#include "stream_stats.h"

static const char *TAG = "stream";

#define BOUNDARY "123456789000000000000987654321"

static const char RESPONSE_HEADER[] =
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: multipart/x-mixed-replace;boundary=" BOUNDARY "\r\n"
    "Access-Control-Allow-Origin: *\r\n"
    "Cache-Control: no-cache, no-store\r\n"
    "Connection: close\r\n"
    "\r\n";

static const char PART_HEADER[] =
    "\r\n--" BOUNDARY "\r\n"
    "Content-Type: image/jpeg\r\n"
    "Content-Length: %u\r\n"
    "X-Timestamp: %s\r\n"
    "\r\n";

// httpd_send may write less than asked; keep going until it's all out.
static esp_err_t send_all(httpd_req_t *req, const void *data, size_t len)
{
    const char *p = data;
    while (len > 0) {
        int n = httpd_send(req, p, len);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (n <= 0) {
            return ESP_FAIL;
        }
        p += n;
        len -= n;
    }
    return ESP_OK;
}

static esp_err_t send_frame(httpd_req_t *req, camera_fb_t *fb, size_t *sent)
{
    uint8_t *jpg = fb->buf;
    size_t len = fb->len;
    bool converted = false;

    if (fb->format != PIXFORMAT_JPEG) {
        if (!frame2jpg(fb, 80, &jpg, &len)) {
            ESP_LOGE(TAG, "JPEG compression failed");
            return ESP_FAIL;
        }
        converted = true;
    }

    char ts[24];
    char header[160];
    int hlen = snprintf(header, sizeof(header), PART_HEADER, (unsigned)len, camera_fb_timestamp(fb, ts, sizeof(ts)));

    esp_err_t res = send_all(req, header, hlen);
    if (res == ESP_OK) {
        res = send_all(req, jpg, len);
    }
    if (converted) {
        free(jpg);
    }
    *sent = len;
    return res;
}

esp_err_t stream_handler(httpd_req_t *req)
{
    int fd = httpd_req_to_sockfd(req);
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    if (send_all(req, RESPONSE_HEADER, sizeof(RESPONSE_HEADER) - 1) != ESP_OK) {
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "client connected");
    camera_stream_begin();
    led_flash_enable(true);
    esp_err_t res = ESP_OK;
    while (res == ESP_OK && camera_running()) {
        int64_t t0 = esp_timer_get_time();
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) {
            ESP_LOGE(TAG, "capture failed");
            break;
        }
        int64_t t1 = esp_timer_get_time();
        size_t sent = 0;
        res = send_frame(req, fb, &sent);
        esp_camera_fb_return(fb);
        if (res == ESP_OK) {
            stream_stats_frame(sent, t1 - t0, esp_timer_get_time() - t1);
        }
    }
    led_flash_enable(false);
    stream_stats_reset();
    camera_stream_end();

    ESP_LOGI(TAG, "client disconnected");
    return ESP_FAIL;  // response was written by hand; tell httpd to close the socket
}
