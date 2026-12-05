# Camera web server app: UI on :80, MJPEG stream on :81
idf_component_register(
    SRCS
        "app.c"
        "camera.c"
        "led_flash.c"
        "http_server.c"
        "handlers_page.c"
        "handlers_capture.c"
        "handlers_stream.c"
        "stream_stats.c"
        "handlers_control.c"
        "handlers_sensor.c"
    INCLUDE_DIRS "include"
    REQUIRES board
    PRIV_REQUIRES esp_http_server esp_timer lwip esp_psram esp_driver_ledc http_util ota_http
)

# Web UI pages are kept as plain HTML in www/ and gzipped at build time.
foreach(page ov2640 ov3660 ov5640)
    set(src "${COMPONENT_DIR}/www/index_${page}.html")
    set(gz "${CMAKE_CURRENT_BINARY_DIR}/index_${page}.html.gz")
    add_custom_command(
        OUTPUT "${gz}"
        COMMAND sh -c "gzip -9 -n -c '${src}' > '${gz}'"
        DEPENDS "${src}"
        VERBATIM)
    add_custom_target(gzip_${page} DEPENDS "${gz}")
    add_dependencies(${COMPONENT_LIB} gzip_${page})
    target_add_binary_data(${COMPONENT_LIB} "${gz}" BINARY)
endforeach()
