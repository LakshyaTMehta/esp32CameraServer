#pragma once
#include <stddef.h>

// Connects as a station and blocks until an IP address is obtained.
// Uses credentials saved in NVS if any, else CONFIG_WIFI_SSID/PASSWORD.
// If saved credentials don't connect within CONFIG_WIFI_FALLBACK_TIMEOUT_S,
// it switches to the default network (and keeps retrying that).
void wifi_connect(void);

// Saves new credentials to NVS and reconnects with them.
// ssid NULL or "" -> forget saved credentials and use the default network.
// password NULL   -> keep the current password.
void wifi_set_credentials(const char *ssid, const char *password);

// Copies the SSID currently in use into buf.
void wifi_current_ssid(char *buf, size_t len);
