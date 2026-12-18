#include "camera.h"
#include "board.h"
#include "esp_camera.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "camera";

static volatile bool running;
static volatile int active_streams;

static camera_config_t base_config(void)
{
    return (camera_config_t){
        .ledc_channel = LEDC_CHANNEL_0,
        .ledc_timer = LEDC_TIMER_0,
        .pin_d0 = Y2_GPIO_NUM,
        .pin_d1 = Y3_GPIO_NUM,
        .pin_d2 = Y4_GPIO_NUM,
        .pin_d3 = Y5_GPIO_NUM,
        .pin_d4 = Y6_GPIO_NUM,
        .pin_d5 = Y7_GPIO_NUM,
        .pin_d6 = Y8_GPIO_NUM,
        .pin_d7 = Y9_GPIO_NUM,
        .pin_xclk = XCLK_GPIO_NUM,
        .pin_pclk = PCLK_GPIO_NUM,
        .pin_vsync = VSYNC_GPIO_NUM,
        .pin_href = HREF_GPIO_NUM,
        .pin_sccb_sda = SIOD_GPIO_NUM,
        .pin_sccb_scl = SIOC_GPIO_NUM,
        .pin_pwdn = PWDN_GPIO_NUM,
        .pin_reset = RESET_GPIO_NUM,
        .xclk_freq_hz = 20000000,
        .pixel_format = PIXFORMAT_JPEG,
        // VGA at quality 20 (~18KB frames, ~22fps), for realtime pose and gesture detection
        // (hands need more pixels than poses); quality 12 (~26KB) filled the WiFi at ~12fps.
        // QVGA ran ~45fps (the OV2640's fast CIF mode, ~7KB frames); SVGA at quality 10
        // (36KB frames) filled the ESP32's WiFi at ~10fps with ~170ms of queue. Buffers are
        // sized for it, and nothing can change it at runtime.
        .frame_size = FRAMESIZE_VGA,
        // lower = better quality, bigger frames
        .jpeg_quality = 20,
        .fb_count = 1,
        .fb_location = CAMERA_FB_IN_PSRAM,
        .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
    };
}

// What the last camera_init did, for GET /diag: the size it runs at, and why a
// larger one failed (heap before trying, error).
static char init_note[160];

static esp_err_t try_init(camera_config_t *config)
{
    size_t internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    size_t dma = heap_caps_get_largest_free_block(MALLOC_CAP_DMA);
    esp_err_t err = esp_camera_init(config);
    snprintf(init_note + strlen(init_note), sizeof(init_note) - strlen(init_note),
             "%sframesize %d: %s (internal %u, dma block %u)", init_note[0] ? "; " : "",
             config->frame_size, esp_err_to_name(err), (unsigned)internal, (unsigned)dma);
    return err;
}

esp_err_t camera_init(void)
{
    camera_config_t config = base_config();

    // With PSRAM: several buffers there. Without: one buffer in internal RAM.
    if (esp_psram_is_initialized()) {
        // 3 buffers: one being sent, one finished, one filling, so a
        // finished frame is ready the moment the sender asks.
        config.fb_count = 3;
        config.grab_mode = CAMERA_GRAB_LATEST;
    } else {
        config.fb_location = CAMERA_FB_IN_DRAM;
    }

    init_note[0] = 0;
    esp_err_t err = try_init(&config);
    if (err != ESP_OK && config.frame_size != FRAMESIZE_QVGA) {
        // Still a camera rather than none (GET /diag says why)
        esp_camera_deinit();
        config.frame_size = FRAMESIZE_QVGA;
        err = try_init(&config);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "init failed: 0x%x", err);
        return err;
    }

    sensor_t *s = esp_camera_sensor_get();
    // OV3660 starts flipped and over-saturated
    if (s->id.PID == OV3660_PID) {
        s->set_vflip(s, 1);
        s->set_brightness(s, 1);
        s->set_saturation(s, -2);
    }
    running = true;
    return ESP_OK;
}

const char *camera_fb_timestamp(const camera_fb_t *fb, char *buf, size_t len)
{
    // uint32_t is safe until 2106
    snprintf(buf, len, "%" PRIu32 ".%06" PRIu32,
             (uint32_t)fb->timestamp.tv_sec, (uint32_t)fb->timestamp.tv_usec);
    return buf;
}

bool camera_running(void)
{
    return running;
}

void camera_stream_begin(void)
{
    active_streams++;
}

void camera_stream_end(void)
{
    active_streams--;
}

void camera_stop(void)
{
    if (!running) {
        return;
    }
    running = false;
    // Let stream loops notice and return their frame buffers (max ~2s).
    for (int i = 0; i < 200 && active_streams > 0; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    esp_camera_deinit();
    ESP_LOGI(TAG, "stopped");
}

const char *camera_init_note(void)
{
    return init_note;
}
