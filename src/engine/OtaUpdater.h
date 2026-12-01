#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

#include "config.h"
#include "esp_err.h"
#include "esp_http_server.h"

struct OtaConfig {
    std::string path = OTA_PATH;
    std::string wwwPath = OTA_WWW_PATH;
    std::string wwwPartitionLabel = WWW_PARTITION_LABEL;
    std::string token; // Required, at least 8 chars; sent as "Authorization: Bearer <token>"
    uint32_t rebootDelayMs = 1000; // Gives the HTTP response time to flush
    bool rebootOnSuccess = true;
};

class OtaUpdater {
public:
    using Config = OtaConfig;

    using StartHandler = std::function<void(size_t totalBytes)>;
    using ProgressHandler = std::function<void(size_t received, size_t total)>;
    using FinishHandler = std::function<void()>; // image verified, about to reboot
    using ErrorHandler = std::function<void(const char *reason)>;

    explicit OtaUpdater(Config cfg = Config());

    OtaUpdater(const OtaUpdater &) = delete;

    OtaUpdater &operator=(const OtaUpdater &) = delete;

    // ---- Setup (only effective before begin()) ----
    OtaUpdater &setPath(std::string s);

    OtaUpdater &setToken(std::string s);

    OtaUpdater &setRebootDelayMs(uint32_t ms);

    OtaUpdater &setRebootOnSuccess(bool v);

    // ---- Callbacks (set before begin()). They run in the HTTP server task. ----
    OtaUpdater &onStart(StartHandler h);

    OtaUpdater &onProgress(ProgressHandler h);

    OtaUpdater &onFinish(FinishHandler h);

    OtaUpdater &onError(ErrorHandler h);

    // Registers the upload route on an already running HTTP server (e.g. WebSocketServer::handle()).
    esp_err_t begin(httpd_handle_t server);

    bool isUpdating() const { return updating_; }

    // ---- Rollback support (needs CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) ----
    static bool isPendingVerify(); // true on the first boot after an OTA, until confirmed
    static esp_err_t markAppValid(); // confirm this firmware works; cancels the rollback
    static esp_err_t rollbackAndReboot();

private:
    static esp_err_t handleUpload(httpd_req_t *req);
    static esp_err_t handleWwwUpload(httpd_req_t *req); // www partition
    static esp_err_t doUpload(httpd_req_t *req, OtaUpdater *self, bool isWww); // Upload OTA firmware / www partition

    static void rebootTask(void *arg);

    bool canConfigure(const char *what) const;

    bool authorized(httpd_req_t *req) const;

    esp_err_t fail(httpd_req_t *req, const char *status, const char *msg) const;

    Config cfg_;
    bool started_ = false;
    std::atomic<bool> updating_{false};

    StartHandler onStart_;
    ProgressHandler onProgress_;
    FinishHandler onFinish_;
    ErrorHandler onError_;
};
