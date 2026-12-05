#include "wifi_sta.h"
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs.h"

static const char *TAG = "wifi";
static const char *NVS_NS = "wifi";

static EventGroupHandle_t events;
#define GOT_IP_BIT BIT0

static wifi_config_t cfg;
static bool using_saved;  // true while trying NVS credentials (fallback allowed)
static esp_timer_handle_t fallback_timer;

static void apply_default_credentials(void)
{
    memset(&cfg, 0, sizeof(cfg));
    strlcpy((char *)cfg.sta.ssid, CONFIG_WIFI_SSID, sizeof(cfg.sta.ssid));
    strlcpy((char *)cfg.sta.password, CONFIG_WIFI_PASSWORD, sizeof(cfg.sta.password));
    using_saved = false;
}

static bool load_saved_credentials(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NS, NVS_READONLY, &nvs) != ESP_OK) {
        return false;
    }
    memset(&cfg, 0, sizeof(cfg));
    size_t ssid_len = sizeof(cfg.sta.ssid);
    size_t pass_len = sizeof(cfg.sta.password);
    bool ok = nvs_get_str(nvs, "ssid", (char *)cfg.sta.ssid, &ssid_len) == ESP_OK &&
              nvs_get_str(nvs, "pass", (char *)cfg.sta.password, &pass_len) == ESP_OK;
    nvs_close(nvs);
    using_saved = ok;
    return ok;
}

static void save_credentials(bool clear)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NS, NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    if (clear) {
        nvs_erase_all(nvs);
    } else {
        nvs_set_str(nvs, "ssid", (const char *)cfg.sta.ssid);
        nvs_set_str(nvs, "pass", (const char *)cfg.sta.password);
    }
    nvs_commit(nvs);
    nvs_close(nvs);
}

// Applies cfg and starts a fresh connection attempt.
static void reconnect(void)
{
    xEventGroupClearBits(events, GOT_IP_BIT);
    // Drop any current link; the explicit connect covers the case where we were
    // not connected (a duplicate connect from the DISCONNECTED event is harmless).
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
    esp_wifi_connect();
    esp_timer_stop(fallback_timer);
    if (using_saved) {
        esp_timer_start_once(fallback_timer, (uint64_t)CONFIG_WIFI_FALLBACK_TIMEOUT_S * 1000000);
    }
    ESP_LOGI(TAG, "connecting to %s", (const char *)cfg.sta.ssid);
}

static void on_fallback_timeout(void *arg)
{
    ESP_LOGW(TAG, "%s timed out, falling back to %s", (const char *)cfg.sta.ssid, CONFIG_WIFI_SSID);
    apply_default_credentials();
    reconnect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "disconnected, retrying");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = data;
        esp_timer_stop(fallback_timer);
        ESP_LOGI(TAG, "connected to %s, ip " IPSTR, (const char *)cfg.sta.ssid, IP2STR(&ev->ip_info.ip));
        xEventGroupSetBits(events, GOT_IP_BIT);
    }
}

void wifi_connect(void)
{
    events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    // Credentials are managed here (NVS namespace "wifi"), not by the driver.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    esp_timer_create_args_t timer = {.callback = on_fallback_timeout, .name = "wifi_fallback"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &fallback_timer));

    if (!load_saved_credentials()) {
        apply_default_credentials();
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    // No modem sleep: keeps latency low for servers on this device
    esp_wifi_set_ps(WIFI_PS_NONE);

    if (using_saved) {
        esp_timer_start_once(fallback_timer, (uint64_t)CONFIG_WIFI_FALLBACK_TIMEOUT_S * 1000000);
    }
    ESP_LOGI(TAG, "connecting to %s", (const char *)cfg.sta.ssid);
    xEventGroupWaitBits(events, GOT_IP_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
}

void wifi_set_credentials(const char *ssid, const char *password)
{
    if (!ssid || !ssid[0]) {
        apply_default_credentials();
        save_credentials(true);
    } else {
        strlcpy((char *)cfg.sta.ssid, ssid, sizeof(cfg.sta.ssid));
        if (password) {
            strlcpy((char *)cfg.sta.password, password, sizeof(cfg.sta.password));
        }
        using_saved = true;
        save_credentials(false);
    }
    reconnect();
}

void wifi_current_ssid(char *buf, size_t len)
{
    strlcpy(buf, (const char *)cfg.sta.ssid, len);
}
