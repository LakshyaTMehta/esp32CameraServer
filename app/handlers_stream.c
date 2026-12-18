// MJPEG stream on :81/stream.
// Writes the multipart response straight to the socket (no chunked encoding)
// with Nagle off, so each frame goes out as soon as it's captured.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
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
    "\r\n"
    "--" BOUNDARY "\r\n";

// Each part ends with the next boundary, sent with the frame: a reader that splits on
// boundaries has the frame at once, not when the next one comes.
static const char PART_HEADER[] =
    "Content-Type: image/jpeg\r\n"
    "Content-Length: %u\r\n"
    "X-Timestamp: %s\r\n"
    "\r\n";
static const char PART_END[] = "\r\n--" BOUNDARY "\r\n";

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

// A client that takes nothing for this long is gone (or stuck): drop it. The stream
// server has one task, so a client held forever blocks every other one (it did: the
// ESP answered no stream for 13 hours).
#define STALL_US (3 * 1000 * 1000)

// lwip_writev (IDF has no plain writev) may write less than asked; keep going until
// it's all out, or nothing moves for STALL_US.
static esp_err_t writev_all(int fd, struct iovec *iov, int n)
{
    int64_t moved = esp_timer_get_time();
    while (n > 0) {
        ssize_t w = lwip_writev(fd, iov, n);
        if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (esp_timer_get_time() - moved > STALL_US) {
                ESP_LOGW(TAG, "client stalled, dropping it");
                return ESP_FAIL;
            }
            continue;  // send timeout: the client is slow, maybe not gone
        }
        if (w <= 0) {
            return ESP_FAIL;
        }
        moved = esp_timer_get_time();
        for (; n > 0 && (size_t)w >= iov->iov_len; iov++, n--) {
            w -= iov->iov_len;
        }
        if (n > 0) {
            iov->iov_base = (char *)iov->iov_base + w;
            iov->iov_len -= w;
        }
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

    // One write: header, picture and boundary leave together, in full packets
    struct iovec iov[] = {
        {header, hlen},
        {jpg, len},
        {(void *)PART_END, sizeof(PART_END) - 1},
    };
    esp_err_t res = writev_all(httpd_req_to_sockfd(req), iov, 3);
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
    // Short send timeout, so writev_all checks for a stall every 200 ms
    struct timeval tv = {.tv_sec = 0, .tv_usec = 200 * 1000};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    // Keepalive: a client gone without a word (WiFi drop) shows up within ~5 s
    int idle = 2, intvl = 1, cnt = 3;
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intvl, sizeof(intvl));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &cnt, sizeof(cnt));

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
