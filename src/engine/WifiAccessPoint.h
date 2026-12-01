#pragma once

#include <cstdint>
#include <string>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"

struct WifiApConfig {
    std::string ssid = "DuckyHID";
    std::string password = "changeme123"; // 8-63 chars, or empty for an open network
    uint8_t channel = 1;
    uint8_t maxConnections = 2;
    bool hidden = false;
};

class WifiAccessPoint {
public:
    using Config = WifiApConfig;

    explicit WifiAccessPoint(Config cfg = Config());

    // ---- Setup (only effective before begin()) ----
    WifiAccessPoint &setSsid(std::string s);

    WifiAccessPoint &setPassword(std::string s);

    WifiAccessPoint &setChannel(uint8_t ch);

    WifiAccessPoint &setMaxConnections(uint8_t n);

    WifiAccessPoint &setHidden(bool hidden);

    esp_err_t begin(); // NVS + netif + event loop + WiFi AP
    [[nodiscard]] bool isRunning() const { return started_; }

    [[nodiscard]] std::string ipAddress() const; // 192.168.4.1 by default

private:
    static void onWifiEvent(void *arg, esp_event_base_t base, int32_t id, void *data);

    bool canConfigure(const char *what) const;

    Config cfg_;
    bool started_ = false;
    esp_netif_t *netif_ = nullptr;
};
