#include <stdio.h>
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota_http.h"
#include "http_util.h"

static const char *TAG = "ota";
static ota_prepare_fn prepare_hook;

// GET /version -> {"version":"...","elf_sha256":"<first 16 hex>"}
static esp_err_t version_handler(httpd_req_t *req)
{
    if (!http_authorized(req)) {
        return ESP_OK;
    }
    const esp_app_desc_t *app = esp_app_get_description();
    char sha[17];
    esp_app_get_elf_sha256(sha, sizeof(sha));

    char json[128];
    snprintf(json, sizeof(json), "{\"version\":\"%s\",\"elf_sha256\":\"%s\"}", app->version, sha);
    httpd_resp_set_type(req, "application/json");
    http_cors(req);
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

static void restart_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(500));  // let the HTTP response go out
    esp_restart();
}

// The prepare hook may have stopped parts of the app, so any failure reboots
// back into the current firmware rather than leaving it half shut down.
static esp_err_t fail(httpd_req_t *req, httpd_err_code_t code, const char *msg)
{
    ESP_LOGE(TAG, "%s", msg);
    httpd_resp_send_err(req, code, msg);
    xTaskCreate(restart_task, "restart", 2048, NULL, 5, NULL);
    return ESP_FAIL;
}

// POST /update with the raw app .bin as the body
static esp_err_t update_handler(httpd_req_t *req)
{
    if (!http_authorized(req)) {
        return ESP_OK;  // before the prepare hook: nothing is stopped for a refused request
    }
    const esp_partition_t *target = esp_ota_get_next_update_partition(NULL);
    if (prepare_hook) {
        prepare_hook();
    }
    esp_ota_handle_t ota;
    // Sequential mode erases one 4KB sector at a time as data arrives. Erasing the
    // whole slot up front blocks interrupts long enough to trip the interrupt watchdog.
    if (!target || esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) {
        return fail(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota begin failed");
    }
    ESP_LOGI(TAG, "receiving %u bytes into %s", (unsigned)req->content_len, target->label);

    static char buf[4096];
    size_t remaining = req->content_len;
    int timeouts = 0;  // in a row, each one recv_wait_timeout (5s by default)
    while (remaining > 0) {
        int n = httpd_req_recv(req, buf, remaining < sizeof(buf) ? remaining : sizeof(buf));
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            // A sender that stopped would hold the server (and the stopped app) forever
            if (++timeouts >= 3) {
                esp_ota_abort(ota);
                return fail(req, HTTPD_408_REQ_TIMEOUT, "upload stalled");
            }
            continue;
        }
        timeouts = 0;
        if (n <= 0 || esp_ota_write(ota, buf, n) != ESP_OK) {
            esp_ota_abort(ota);
            return fail(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota write failed");
        }
        remaining -= n;
    }

    if (esp_ota_end(ota) != ESP_OK) {
        return fail(req, HTTPD_400_BAD_REQUEST, "image validation failed");
    }
    if (esp_ota_set_boot_partition(target) != ESP_OK) {
        return fail(req, HTTPD_500_INTERNAL_SERVER_ERROR, "set boot partition failed");
    }

    ESP_LOGI(TAG, "update written, rebooting");
    httpd_resp_sendstr(req, "OK, rebooting\n");
    xTaskCreate(restart_task, "restart", 2048, NULL, 5, NULL);
    return ESP_OK;
}

void ota_http_register(httpd_handle_t server, ota_prepare_fn prepare)
{
    prepare_hook = prepare;
    httpd_uri_t version = {.uri = "/version", .method = HTTP_GET, .handler = version_handler};
    httpd_uri_t update = {.uri = "/update", .method = HTTP_POST, .handler = update_handler};
    httpd_register_uri_handler(server, &version);
    httpd_register_uri_handler(server, &update);
}

void ota_mark_valid(void)
{
    esp_ota_mark_app_valid_cancel_rollback();
}

bool ota_pending_verify(void)
{
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}
