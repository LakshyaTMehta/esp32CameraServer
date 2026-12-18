#include <string.h>
#include "http_util.h"
#include "sdkconfig.h"

#define KEY CONFIG_HTTP_API_KEY
#define KEY_LEN (sizeof(KEY) - 1)

// Constant time, so response timing doesn't reveal how much of a guess matched.
static bool matches(const char *given)
{
    if (strlen(given) != KEY_LEN) {
        return false;
    }
    unsigned char diff = 0;
    for (size_t i = 0; i < KEY_LEN; i++) {
        diff |= given[i] ^ KEY[i];
    }
    return diff == 0;
}

static bool header_ok(httpd_req_t *req)
{
    char buf[KEY_LEN + 2];
    return httpd_req_get_hdr_value_len(req, "X-Api-Key") == KEY_LEN &&
           httpd_req_get_hdr_value_str(req, "X-Api-Key", buf, sizeof(buf)) == ESP_OK && matches(buf);
}

static bool query_ok(httpd_req_t *req)
{
    char query[KEY_LEN + 64];
    char val[KEY_LEN + 2];
    return httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
           httpd_query_key_value(query, "key", val, sizeof(val)) == ESP_OK && matches(val);
}

bool http_authorized(httpd_req_t *req)
{
    if (KEY_LEN == 0 || header_ok(req) || query_ok(req)) {
        return true;
    }
    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_send(req, "Unauthorized\n", HTTPD_RESP_USE_STRLEN);
    return false;
}
