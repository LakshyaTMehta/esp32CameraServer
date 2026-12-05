// Generic entry point shared by every project built from this template.
// Device-specific logic lives in app/, hardware details in boards/<BOARD>/.
#include "app.h"
#include "nvs_flash.h"
#include "ota_http.h"
#include "wifi_sta.h"

static void nvs_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    nvs_init();
    app_init();
    wifi_connect();
    app_start();
    ota_mark_valid();
}
