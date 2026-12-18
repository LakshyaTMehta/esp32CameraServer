#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_camera.h"
#include "esp_err.h"

esp_err_t camera_init(void);

// Formats a frame's timestamp as "sec.usec" into `buf` (needs ~24 bytes).
const char *camera_fb_timestamp(const camera_fb_t *fb, char *buf, size_t len);

// Stops streaming and releases the camera (used before OTA flash writes).
void camera_stop(void);
bool camera_running(void);

// The stream loop brackets itself with these so camera_stop() can wait for it.
void camera_stream_begin(void);
void camera_stream_end(void);

// What the last camera_init did (sizes tried, results, heap), for GET /diag.
const char *camera_init_note(void);
