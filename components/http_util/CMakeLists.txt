idf_component_register(
    SRCS "http_util.c" "http_auth.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_http_server)
