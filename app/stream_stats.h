#pragma once
#include <stddef.h>
#include <stdint.h>

// Rolling stream throughput, logged every couple of seconds and shown in /status.
// wait_us = time blocked in esp_camera_fb_get, send_us = time writing the frame.
void stream_stats_frame(size_t bytes, int64_t wait_us, int64_t send_us);
void stream_stats_reset(void);
float stream_stats_fps(void);
float stream_stats_kbps(void);  // kilobytes per second
