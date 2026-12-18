# Camera app: MJPEG stream on :81 (port 80 has OTA /version and /update, and /diag)
idf_component_register(
    SRCS
        "app.c"
        "camera.c"
        "led_flash.c"
        "http_server.c"
        "handlers_stream.c"
        "stream_stats.c"
    INCLUDE_DIRS "include"
    REQUIRES board
    PRIV_REQUIRES esp_http_server esp_system esp_hw_support heap esp_timer lwip esp_psram esp_driver_ledc http_util ota_http
)

