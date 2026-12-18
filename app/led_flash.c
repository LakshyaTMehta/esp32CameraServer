#include "led_flash.h"
#include "board.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "led";
// Brightness while streaming (0..255). The example firmware set it with a slider on its web page;
// that page is gone, so it is fixed here: dim, since at full power the LED is a floodlight.
static int intensity = 8;
static bool lit = false;

// Timer 0 / channel 0 are taken by the camera XCLK.
#define LED_TIMER   LEDC_TIMER_1
#define LED_CHANNEL LEDC_CHANNEL_1
#define LED_MODE    LEDC_LOW_SPEED_MODE

void led_flash_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LED_TIMER,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t channel = {
        .gpio_num = LED_GPIO_NUM,
        .speed_mode = LED_MODE,
        .channel = LED_CHANNEL,
        .timer_sel = LED_TIMER,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
}

static void apply(void)
{
    int duty = lit ? intensity : 0;
    ledc_set_duty(LED_MODE, LED_CHANNEL, duty);
    ledc_update_duty(LED_MODE, LED_CHANNEL);
    ESP_LOGD(TAG, "intensity %d", duty);
}

void led_flash_set_intensity(int duty)
{
    if (duty < 0) duty = 0;
    if (duty > 255) duty = 255;
    intensity = duty;
    if (lit) {
        apply();  // e.g. slider moved while streaming
    }
}

int led_flash_get_intensity(void)
{
    return intensity;
}

void led_flash_enable(bool on)
{
    lit = on;
    apply();
}
