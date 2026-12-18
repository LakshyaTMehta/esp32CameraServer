#pragma once
#include <stdbool.h>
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

// True on the first boot of a new image, before ota_mark_valid(): marking it valid then
// writes flash. Apps with DMA running from interrupts (e.g. a camera) should stop it,
// call ota_mark_valid(), and restart it, instead of leaving the write to app_main.
bool ota_pending_verify(void);
