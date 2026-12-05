#include "stream_stats.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

#define WINDOW_US (2 * 1000 * 1000)

static const char *TAG = "stream";
static int64_t window_start;
static unsigned frames;
static size_t bytes_sent;
static int64_t wait_total, send_total;
static float fps, kbps;

void stream_stats_frame(size_t bytes, int64_t wait_us, int64_t send_us)
{
    int64_t now = esp_timer_get_time();
    if (!window_start) {
        window_start = now;
    }
    frames++;
    bytes_sent += bytes;
    wait_total += wait_us;
    send_total += send_us;

    int64_t elapsed = now - window_start;
    if (elapsed >= WINDOW_US) {
        fps = frames * 1e6f / elapsed;
        kbps = bytes_sent / 1024.0f * 1e6f / elapsed;
        ESP_LOGI(TAG, "%.1f fps, %.0f KB/s, %u KB/frame, avg wait %lldms send %lldms, free internal heap %u",
                 fps, kbps, (unsigned)(bytes_sent / frames / 1024),
                 wait_total / frames / 1000, send_total / frames / 1000,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        window_start = now;
        frames = 0;
        bytes_sent = 0;
        wait_total = 0;
        send_total = 0;
    }
}

void stream_stats_reset(void)
{
    window_start = 0;
    frames = 0;
    bytes_sent = 0;
    wait_total = 0;
    send_total = 0;
    fps = 0;
    kbps = 0;
}

float stream_stats_fps(void) { return fps; }
float stream_stats_kbps(void) { return kbps; }
