#include "WifiAccessPoint.h"

#include <cstring>

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static auto TAG = "WifiAccessPoint";

#define TRY(expr)                          \
    do {                                   \
        const esp_err_t err_ = (expr);     \
        if (err_ != ESP_OK) {              \
            ESP_LOGE(TAG, "%s failed: %s", #expr, esp_err_to_name(err_)); \
            return err_;                   \
        }                                  \
    } while (0)

WifiAccessPoint::WifiAccessPoint(Config cfg) : cfg_(std::move(cfg)) {
}

bool WifiAccessPoint::canConfigure(const char *what) const {
    if (started_) {
        ESP_LOGW(TAG, "%s ignored: call it before begin()", what);
        return false;
    }
    return true;
}

WifiAccessPoint &WifiAccessPoint::setSsid(std::string s) {
    if (canConfigure("setSsid")) cfg_.ssid = std::move(s);
    return *this;
}

WifiAccessPoint &WifiAccessPoint::setPassword(std::string s) {
    if (canConfigure("setPassword")) cfg_.password = std::move(s);
    return *this;
}

WifiAccessPoint &WifiAccessPoint::setChannel(const uint8_t ch) {
    if (canConfigure("setChannel")) cfg_.channel = ch;
    return *this;
}

WifiAccessPoint &WifiAccessPoint::setMaxConnections(uint8_t n) {
    if (canConfigure("setMaxConnections")) cfg_.maxConnections = n;
    return *this;
}

WifiAccessPoint &WifiAccessPoint::setHidden(bool hidden) {
    if (canConfigure("setHidden")) cfg_.hidden = hidden;
    return *this;
}

esp_err_t WifiAccessPoint::begin() {
    if (started_) return ESP_ERR_INVALID_STATE;

    if (cfg_.ssid.empty() || cfg_.ssid.size() > 32) {
        ESP_LOGE(TAG, "SSID must be 1-32 characters");
        return ESP_ERR_INVALID_ARG;
    }
    const size_t pw = cfg_.password.size();
    if (pw != 0 && (pw < 8 || pw > 63)) {
        ESP_LOGE(TAG, "password must be 8-63 characters (or empty for an open network)");
        return ESP_ERR_INVALID_ARG;
    }

    // ---- NVS (required by the Wi-Fi driver) ----
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        TRY(nvs_flash_erase());
        err = nvs_flash_init();
    }
    TRY(err);

    // ---- Network stack and event loop ----
    TRY(esp_netif_init());
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        // INVALID_STATE = already created
        ESP_LOGE(TAG, "event loop failed: %s", esp_err_to_name(err));
        return err;
    }
    netif_ = esp_netif_create_default_wifi_ap();

    // ---- WiFi driver ----
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    TRY(esp_wifi_init(&init));
    TRY(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiAccessPoint::onWifiEvent, this));

    wifi_config_t wc = {};
    memcpy(wc.ap.ssid, cfg_.ssid.c_str(), cfg_.ssid.size());
    wc.ap.ssid_len = static_cast<uint8_t>(cfg_.ssid.size());
    memcpy(wc.ap.password, cfg_.password.c_str(), pw); // not needed to be null-terminated if 63+ chars
    wc.ap.channel = cfg_.channel;
    wc.ap.max_connection = cfg_.maxConnections;
    wc.ap.ssid_hidden = cfg_.hidden ? 1 : 0;
    wc.ap.authmode = (pw == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    TRY(esp_wifi_set_mode(WIFI_MODE_AP));
    TRY(esp_wifi_set_config(WIFI_IF_AP, &wc));
    TRY(esp_wifi_start());

    started_ = true;
    ESP_LOGI(TAG, "AP \"%s\" started on channel %u, IP %s",
             cfg_.ssid.c_str(), cfg_.channel, ipAddress().c_str());
    return ESP_OK;
}

std::string WifiAccessPoint::ipAddress() const {
    if (!netif_) return {};
    esp_netif_ip_info_t info;
    if (esp_netif_get_ip_info(netif_, &info) != ESP_OK) return {};
    char buf[16];
    snprintf(buf, sizeof(buf), IPSTR, IP2STR(&info.ip));
    return buf;
}

void WifiAccessPoint::onWifiEvent(void *, esp_event_base_t, int32_t id, void *data) {
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        auto *e = static_cast<wifi_event_ap_staconnected_t *>(data);
        ESP_LOGI(TAG, "station " MACSTR " joined (aid %d)", MAC2STR(e->mac), e->aid);
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        auto *e = static_cast<wifi_event_ap_stadisconnected_t *>(data);
        ESP_LOGI(TAG, "station " MACSTR " left (aid %d)", MAC2STR(e->mac), e->aid);
    }
}

#undef TRY
