#include "http_server.h"
#include "esp_log.h"
#include "camera.h"
#include "handlers.h"
#include "ota_http.h"

static const char *TAG = "http";

typedef struct {
    const char *uri;
    httpd_method_t method;
    esp_err_t (*handler)(httpd_req_t *req);
} route_t;

static const route_t routes[] = {
    {"/", HTTP_GET, index_handler},
    {"/control", HTTP_GET, control_handler},
    {"/status", HTTP_GET, status_handler},
    {"/capture", HTTP_GET, capture_handler},
    {"/bmp", HTTP_GET, bmp_handler},
    {"/xclk", HTTP_GET, xclk_handler},
    {"/reg", HTTP_GET, reg_handler},
    {"/greg", HTTP_GET, greg_handler},
    {"/pll", HTTP_GET, pll_handler},
    {"/resolution", HTTP_GET, resolution_handler},
};

static void register_route(httpd_handle_t server, const route_t *r)
{
    httpd_uri_t u = {.uri = r->uri, .method = r->method, .handler = r->handler};
    httpd_register_uri_handler(server, &u);
}

void http_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 16;

    // The stream blocks its server task forever, so it gets its own server.
    httpd_handle_t web = NULL;
    ESP_LOGI(TAG, "web server on port %u", config.server_port);
    if (httpd_start(&web, &config) == ESP_OK) {
        for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
            register_route(web, &routes[i]);
        }
        // Camera DMA must be stopped before flash writes (they disable the cache).
        ota_http_register(web, camera_stop);
    }

    config.server_port += 1;
    config.ctrl_port += 1;
    httpd_handle_t stream = NULL;
    ESP_LOGI(TAG, "stream server on port %u", config.server_port);
    if (httpd_start(&stream, &config) == ESP_OK) {
        register_route(stream, &(route_t){"/stream", HTTP_GET, stream_handler});
    }
}
