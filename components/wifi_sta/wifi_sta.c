#include "wifi_sta.h"
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi";
static EventGroupHandle_t events;
#define GOT_IP_BIT BIT0

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "disconnected, retrying");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = data;
        ESP_LOGI(TAG, "connected to %s, ip " IPSTR, CONFIG_WIFI_SSID, IP2STR(&ev->ip_info.ip));
        xEventGroupSetBits(events, GOT_IP_BIT);
    }
}

// CONFIG_WIFI_STATIC_IP set: fixed address instead of DHCP (gateway doubles as DNS).
// GOT_IP still fires on connect, so the wait below works the same either way.
static void use_static_ip(esp_netif_t *netif)
{
#ifdef CONFIG_WIFI_STATIC_GATEWAY
    esp_netif_ip_info_t ip = {0};
    esp_netif_dns_info_t dns = {0};
    ESP_ERROR_CHECK(esp_netif_str_to_ip4(CONFIG_WIFI_STATIC_IP, &ip.ip));
    ESP_ERROR_CHECK(esp_netif_str_to_ip4(CONFIG_WIFI_STATIC_NETMASK, &ip.netmask));
    ESP_ERROR_CHECK(esp_netif_str_to_ip4(CONFIG_WIFI_STATIC_GATEWAY, &ip.gw));
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4 = ip.gw;
    esp_netif_dhcpc_stop(netif);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(netif, &ip));
    ESP_ERROR_CHECK(esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns));
    ESP_LOGI(TAG, "static ip %s", CONFIG_WIFI_STATIC_IP);
#endif
}

void wifi_connect(void)
{
    events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    use_static_ip(esp_netif_create_default_wifi_sta());

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    // Credentials come only from the build config, never from what the driver saved.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    wifi_config_t cfg = {0};
    strlcpy((char *)cfg.sta.ssid, CONFIG_WIFI_SSID, sizeof(cfg.sta.ssid));
    strlcpy((char *)cfg.sta.password, CONFIG_WIFI_PASSWORD, sizeof(cfg.sta.password));
    // With a password, only WPA2 or better: an open or WEP network that copies the SSID
    // is not joined. PMF when the router offers it.
    if (CONFIG_WIFI_PASSWORD[0]) {
        cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    }
    cfg.sta.pmf_cfg.capable = true;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    // No modem sleep: keeps latency low for servers on this device
    esp_wifi_set_ps(WIFI_PS_NONE);

    ESP_LOGI(TAG, "connecting to %s", CONFIG_WIFI_SSID);
    xEventGroupWaitBits(events, GOT_IP_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
}
