#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_camera.h"
#include "esp_log.h"
#include "handlers.h"
#include "http_util.h"
#include "led_flash.h"
#include "stream_stats.h"

static const char *TAG = "control";

typedef int (*int_setter_t)(sensor_t *, int);

#define SETTER(name, fn) {name, offsetof(sensor_t, fn)}

// /control?var=<name>&val=<int> for every sensor setter that takes a plain int
static const struct {
    const char *name;
    size_t offset;
} setters[] = {
    SETTER("quality", set_quality),
    SETTER("contrast", set_contrast),
    SETTER("brightness", set_brightness),
    SETTER("saturation", set_saturation),
    SETTER("colorbar", set_colorbar),
    SETTER("awb", set_whitebal),
    SETTER("agc", set_gain_ctrl),
    SETTER("aec", set_exposure_ctrl),
    SETTER("hmirror", set_hmirror),
    SETTER("vflip", set_vflip),
    SETTER("awb_gain", set_awb_gain),
    SETTER("agc_gain", set_agc_gain),
    SETTER("aec_value", set_aec_value),
    SETTER("aec2", set_aec2),
    SETTER("dcw", set_dcw),
    SETTER("bpc", set_bpc),
    SETTER("wpc", set_wpc),
    SETTER("raw_gma", set_raw_gma),
    SETTER("lenc", set_lenc),
    SETTER("special_effect", set_special_effect),
    SETTER("wb_mode", set_wb_mode),
    SETTER("ae_level", set_ae_level),
};

static int apply(sensor_t *s, const char *var, int val)
{
    if (!strcmp(var, "framesize")) {
        return s->pixformat == PIXFORMAT_JPEG ? s->set_framesize(s, (framesize_t)val) : 0;
    }
    if (!strcmp(var, "gainceiling")) {
        return s->set_gainceiling(s, (gainceiling_t)val);
    }
    if (!strcmp(var, "led_intensity")) {
        led_flash_set_intensity(val);
        return 0;
    }
    for (size_t i = 0; i < sizeof(setters) / sizeof(setters[0]); i++) {
        if (!strcmp(var, setters[i].name)) {
            int_setter_t fn = *(int_setter_t *)((char *)s + setters[i].offset);
            return fn(s, val);
        }
    }
    ESP_LOGW(TAG, "unknown command: %s", var);
    return -1;
}

esp_err_t control_handler(httpd_req_t *req)
{
    char *query = NULL;
    if (http_query_get(req, &query) != ESP_OK) {
        return ESP_FAIL;
    }

    char var[32];
    int val;
    bool ok = httpd_query_key_value(query, "var", var, sizeof(var)) == ESP_OK && http_query_int(query, "val", &val);
    free(query);
    if (!ok) {
        return httpd_resp_send_404(req);
    }

    ESP_LOGI(TAG, "%s = %d", var, val);
    int res = apply(esp_camera_sensor_get(), var, val);
    return http_send_result(req, res < 0);
}

static int print_reg(char *p, char *end, sensor_t *s, uint16_t reg, uint32_t mask)
{
    return snprintf(p, end - p, "\"0x%04x\":%d,", reg, s->get_reg(s, reg, mask));
}

// Sensor-specific registers shown in the UI's advanced panel
static char *print_regs(char *p, char *end, sensor_t *s)
{
    if (s->id.PID == OV5640_PID || s->id.PID == OV3660_PID) {
        for (int reg = 0x3400; reg < 0x3406; reg += 2) p += print_reg(p, end, s, reg, 0xFFF);
        p += print_reg(p, end, s, 0x3406, 0xFF);
        p += print_reg(p, end, s, 0x3500, 0xFFFF0);
        p += print_reg(p, end, s, 0x3503, 0xFF);
        p += print_reg(p, end, s, 0x350a, 0x3FF);
        p += print_reg(p, end, s, 0x350c, 0xFFFF);
        for (int reg = 0x5480; reg <= 0x5490; reg++) p += print_reg(p, end, s, reg, 0xFF);
        for (int reg = 0x5380; reg <= 0x538b; reg++) p += print_reg(p, end, s, reg, 0xFF);
        for (int reg = 0x5580; reg < 0x558a; reg++) p += print_reg(p, end, s, reg, 0xFF);
        p += print_reg(p, end, s, 0x558a, 0x1FF);
    } else if (s->id.PID == OV2640_PID) {
        p += print_reg(p, end, s, 0xd3, 0xFF);
        p += print_reg(p, end, s, 0x111, 0xFF);
        p += print_reg(p, end, s, 0x132, 0xFF);
    }
    return p;
}

esp_err_t status_handler(httpd_req_t *req)
{
    static char json[1024];
    sensor_t *s = esp_camera_sensor_get();
    camera_status_t *st = &s->status;
    char *end = json + sizeof(json);

    char *p = json;
    *p++ = '{';
    p = print_regs(p, end, s);
    snprintf(p, end - p,
             "\"xclk\":%u,\"pixformat\":%u,\"framesize\":%u,\"quality\":%u,"
             "\"brightness\":%d,\"contrast\":%d,\"saturation\":%d,\"sharpness\":%d,"
             "\"special_effect\":%u,\"wb_mode\":%u,\"awb\":%u,\"awb_gain\":%u,"
             "\"aec\":%u,\"aec2\":%u,\"ae_level\":%d,\"aec_value\":%u,"
             "\"agc\":%u,\"agc_gain\":%u,\"gainceiling\":%u,\"bpc\":%u,\"wpc\":%u,"
             "\"raw_gma\":%u,\"lenc\":%u,\"hmirror\":%u,\"vflip\":%u,\"dcw\":%u,"
             "\"colorbar\":%u,\"led_intensity\":%d,\"stream_fps\":%.1f,\"stream_kbps\":%.0f}",
             (unsigned)(s->xclk_freq_hz / 1000000), s->pixformat, st->framesize, st->quality,
             st->brightness, st->contrast, st->saturation, st->sharpness,
             st->special_effect, st->wb_mode, st->awb, st->awb_gain,
             st->aec, st->aec2, st->ae_level, st->aec_value,
             st->agc, st->agc_gain, st->gainceiling, st->bpc, st->wpc,
             st->raw_gma, st->lenc, st->hmirror, st->vflip, st->dcw,
             st->colorbar, led_flash_get_intensity(), stream_stats_fps(), stream_stats_kbps());

    httpd_resp_set_type(req, "application/json");
    http_cors(req);
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}
