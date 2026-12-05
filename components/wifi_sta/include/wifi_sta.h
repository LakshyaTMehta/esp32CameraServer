#pragma once

// Connects as a station using CONFIG_WIFI_SSID / CONFIG_WIFI_PASSWORD.
// Blocks until an IP address is obtained. To change networks, change the
// config (sdkconfig.defaults.local) and redeploy over OTA.
void wifi_connect(void);
