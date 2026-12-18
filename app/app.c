#include "app.h"
#include "camera.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "http_server.h"
#include "led_flash.h"
#include "ota_http.h"

static const char *TAG = "app";

static void start_camera(void)
{
    if (camera_init() != ESP_OK) {
        // No camera means nothing to serve; reboot and try again.
        ESP_LOGE(TAG, "camera init failed, restarting in 5s");
        vTaskDelay(pdMS_TO_TICKS(5000));
        esp_restart();
    }
}

void app_init(void)
{
    led_flash_init();
    start_camera();
}

void app_start(void)
{
    // First boot after an update: confirming the image writes flash, which disables the
    // cache while camera DMA keeps writing frames to PSRAM (that crashed SVGA builds).
    // The camera has already started once, so a broken camera still rolls back.
    if (ota_pending_verify()) {
        camera_stop();
        ota_mark_valid();
        ESP_LOGI(TAG, "update confirmed");
        start_camera();
    }
    http_server_start();
}
