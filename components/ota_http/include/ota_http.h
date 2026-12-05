#pragma once
#include "esp_http_server.h"

// Called once before the first flash write of an update. Use it to stop
// anything that touches PSRAM/flash from interrupts (e.g. camera DMA), since
// flash writes disable the cache on both cores. May be NULL.
typedef void (*ota_prepare_fn)(void);

// Adds GET /version and POST /update (raw app .bin) to a running server.
// Used by scripts/deploy.sh to update firmware over WiFi.
void ota_http_register(httpd_handle_t server, ota_prepare_fn prepare);

// Call once the app is up and reachable, so the bootloader keeps this firmware
// instead of rolling back on the next reset.
void ota_mark_valid(void);
