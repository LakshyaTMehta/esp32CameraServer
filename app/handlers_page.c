#include "esp_camera.h"
#include "esp_log.h"
#include "handlers.h"

// Gzipped pages embedded by main/CMakeLists.txt from www/*.html
extern const uint8_t ov2640_start[] asm("_binary_index_ov2640_html_gz_start");
extern const uint8_t ov2640_end[] asm("_binary_index_ov2640_html_gz_end");
extern const uint8_t ov3660_start[] asm("_binary_index_ov3660_html_gz_start");
extern const uint8_t ov3660_end[] asm("_binary_index_ov3660_html_gz_end");
extern const uint8_t ov5640_start[] asm("_binary_index_ov5640_html_gz_start");
extern const uint8_t ov5640_end[] asm("_binary_index_ov5640_html_gz_end");

esp_err_t index_handler(httpd_req_t *req)
{
    sensor_t *s = esp_camera_sensor_get();
    if (!s) {
        ESP_LOGE("page", "camera sensor not found");
        return httpd_resp_send_500(req);
    }

    const uint8_t *start = ov2640_start, *end = ov2640_end;
    if (s->id.PID == OV3660_PID) {
        start = ov3660_start;
        end = ov3660_end;
    } else if (s->id.PID == OV5640_PID) {
        start = ov5640_start;
        end = ov5640_end;
    }

    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, (const char *)start, end - start);
}
