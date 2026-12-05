#include "app.h"
#include "camera.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "http_server.h"
#include "led_flash.h"

void app_init(void)
{
    led_flash_init();
    if (camera_init() != ESP_OK) {
        // No camera means nothing to serve; reboot and try again.
        ESP_LOGE("app", "camera init failed, restarting in 5s");
        vTaskDelay(pdMS_TO_TICKS(5000));
        esp_restart();
    }
}

void app_start(void)
{
    http_server_start();
}
