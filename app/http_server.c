#include "http_server.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_camera.h"
#include "stream_stats.h"
#include "camera.h"
#include "handlers.h"
#include "http_util.h"
#include "ota_http.h"

static const char *TAG = "http";

// The stream runs behind the API key check (CONFIG_HTTP_API_KEY, http_util);
// ota_http checks it itself.
static esp_err_t guarded_stream(httpd_req_t *req)
{
    if (!http_authorized(req)) {
        return ESP_OK;
    }
    return stream_handler(req);
}

// GET /diag: why the ESP last restarted, the camera's size and what init said,
// free memory, and the stream's rate. For checking it without a serial cable.
static esp_err_t diag_handler(httpd_req_t *req)
{
    if (!http_authorized(req)) {
        return ESP_OK;
    }
    sensor_t *s = esp_camera_sensor_get();
    char body[512];
    snprintf(body, sizeof(body),
             "{\"reset_reason\":%d,\"uptime_s\":%lld,\"framesize\":%d,\"quality\":%d,"
             "\"init\":\"%s\",\"free_internal\":%u,\"free_psram\":%u,"
             "\"stream_fps\":%.1f,\"stream_kBps\":%.1f}",
             (int)esp_reset_reason(), esp_timer_get_time() / 1000000,
             s ? (int)s->status.framesize : -1, s ? s->status.quality : -1, camera_init_note(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             stream_stats_fps(), stream_stats_kbps());
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, body);
}

void http_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    // :80 carries OTA (GET /version, POST /update) for scripts/deploy.sh, and GET /diag.
    // Camera DMA must be stopped before flash writes (they disable the cache).
    httpd_handle_t web = NULL;
    ESP_LOGI(TAG, "ota server on port %u", config.server_port);
    if (httpd_start(&web, &config) == ESP_OK) {
        ota_http_register(web, camera_stop);
        httpd_uri_t d = {.uri = "/diag", .method = HTTP_GET, .handler = diag_handler};
        httpd_register_uri_handler(web, &d);
    }

    // The stream blocks its server task for as long as it runs, so it gets its own server.
    config.server_port += 1;
    config.ctrl_port += 1;
    httpd_handle_t stream = NULL;
    ESP_LOGI(TAG, "stream server on port %u", config.server_port);
    if (httpd_start(&stream, &config) == ESP_OK) {
        httpd_uri_t u = {.uri = "/stream", .method = HTTP_GET, .handler = guarded_stream};
        httpd_register_uri_handler(stream, &u);
    }
}
