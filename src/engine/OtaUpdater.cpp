#include "OtaUpdater.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_partition.h"
#include "payloads.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static auto TAG = "OtaUpdater";

namespace {
    constexpr size_t kChunkSize = 4096;
    constexpr int kMaxTimeouts = 5;
    constexpr size_t kMinTokenLength = 8;

    // Compares without exiting early at the first mismatch
    bool constantTimeEquals(const std::string &a, const std::string &b) {
        if (a.size() != b.size()) return false;
        uint8_t diff = 0;
        for (size_t i = 0; i < a.size(); i++) diff |= static_cast<uint8_t>(a[i] ^ b[i]);
        return diff == 0;
    }

    struct UpdatingGuard {
        explicit UpdatingGuard(std::atomic<bool> &f) : f_(f) {
        }

        ~UpdatingGuard() { f_ = false; }
        std::atomic<bool> &f_;
    };
} // namespace

OtaUpdater::OtaUpdater(Config cfg) : cfg_(std::move(cfg)) {
}

bool OtaUpdater::canConfigure(const char *what) const {
    if (started_) {
        ESP_LOGW(TAG, "%s ignored: call it before begin()", what);
        return false;
    }
    return true;
}

OtaUpdater &OtaUpdater::setPath(std::string s) {
    if (canConfigure("setPath")) cfg_.path = std::move(s);
    return *this;
}

OtaUpdater &OtaUpdater::setToken(std::string s) {
    if (canConfigure("setToken")) cfg_.token = std::move(s);
    return *this;
}

OtaUpdater &OtaUpdater::setRebootDelayMs(uint32_t ms) {
    if (canConfigure("setRebootDelayMs")) cfg_.rebootDelayMs = ms;
    return *this;
}

OtaUpdater &OtaUpdater::setRebootOnSuccess(bool v) {
    if (canConfigure("setRebootOnSuccess")) cfg_.rebootOnSuccess = v;
    return *this;
}

OtaUpdater &OtaUpdater::onStart(StartHandler h) {
    onStart_ = std::move(h);
    return *this;
}

OtaUpdater &OtaUpdater::onProgress(ProgressHandler h) {
    onProgress_ = std::move(h);
    return *this;
}

OtaUpdater &OtaUpdater::onFinish(FinishHandler h) {
    onFinish_ = std::move(h);
    return *this;
}

OtaUpdater &OtaUpdater::onError(ErrorHandler h) {
    onError_ = std::move(h);
    return *this;
}

/*esp_err_t OtaUpdater::begin(httpd_handle_t server) {
    if (started_) return ESP_ERR_INVALID_STATE;
    if (!server) {
        ESP_LOGE(TAG, "no HTTP server: start it before calling begin()");
        return ESP_ERR_INVALID_ARG;
    }
    if (cfg_.token.size() < kMinTokenLength) {
        ESP_LOGE(TAG, "token must be at least %u characters", (unsigned)kMinTokenLength);
        return ESP_ERR_INVALID_ARG;
    }

    httpd_uri_t uri = {};
    uri.uri = cfg_.path.c_str();
    uri.method = HTTP_POST;
    uri.handler = &OtaUpdater::handleUpload;
    uri.user_ctx = this;

    const esp_err_t err = httpd_register_uri_handler(server, &uri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register handler failed: %s", esp_err_to_name(err));
        return err;
    }

    started_ = true;
    ESP_LOGI(TAG, "OTA endpoint ready: POST %s", cfg_.path.c_str());
    return ESP_OK;
}*/

esp_err_t OtaUpdater::begin(httpd_handle_t server) {
    if (started_) return ESP_ERR_INVALID_STATE;
    if (!server) {
        ESP_LOGE(TAG, "no HTTP server: start it before calling begin()");
        return ESP_ERR_INVALID_ARG;
    }
    if (cfg_.token.size() < kMinTokenLength) {
        ESP_LOGE(TAG, "token must be at least %u characters", (unsigned)kMinTokenLength);
        return ESP_ERR_INVALID_ARG;
    }

    httpd_uri_t fwUri = {};
    fwUri.uri = cfg_.path.c_str();
    fwUri.method = HTTP_POST;
    fwUri.handler = &OtaUpdater::handleUpload;
    fwUri.user_ctx = this;

    httpd_uri_t wwwUri = {};
    wwwUri.uri = cfg_.wwwPath.c_str();
    wwwUri.method = HTTP_POST;
    wwwUri.handler = &OtaUpdater::handleWwwUpload;
    wwwUri.user_ctx = this;

    esp_err_t err = httpd_register_uri_handler(server, &fwUri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register firmware handler failed: %s", esp_err_to_name(err));
        return err;
    }

    err = httpd_register_uri_handler(server, &wwwUri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register www handler failed: %s", esp_err_to_name(err));
        return err;
    }

    started_ = true;
    ESP_LOGI(TAG, "OTA endpoints ready: POST %s (firmware), POST %s (www)", cfg_.path.c_str(), cfg_.wwwPath.c_str());
    return ESP_OK;
}

bool OtaUpdater::authorized(httpd_req_t *req) const {
    const size_t len = httpd_req_get_hdr_value_len(req, "Authorization");
    if (len == 0) return false;

    std::string value(len + 1, '\0');
    if (httpd_req_get_hdr_value_str(req, "Authorization", value.data(), value.size()) != ESP_OK) {
        return false;
    }
    value.resize(len);
    return constantTimeEquals(value, "Bearer " + cfg_.token);
}

esp_err_t OtaUpdater::fail(httpd_req_t *req, const char *status, const char *msg) const {
    ESP_LOGW(TAG, "rejected: %s (%s)", msg, status);
    if (onError_) onError_(msg);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_sendstr(req, msg);
    return ESP_FAIL; // closes the socket, so any unread request body is dropped
}

/*esp_err_t OtaUpdater::handleUpload(httpd_req_t *req) {
    auto *self = static_cast<OtaUpdater *>(req->user_ctx);

    // Check the token before reading any of the body
    if (!self->authorized(req)) return self->fail(req, "401 Unauthorized", "unauthorized");

    bool expected = false;
    if (!self->updating_.compare_exchange_strong(expected, true)) {
        return self->fail(req, "409 Conflict", "an update is already in progress");
    }
    UpdatingGuard guard(self->updating_);

    const size_t total = req->content_len;
    const esp_partition_t *part = esp_ota_get_next_update_partition(nullptr);
    if (!part) return self->fail(req, "500 Internal Server Error", "no OTA partition (check partitions.csv)");
    if (total == 0) return self->fail(req, "400 Bad Request", "empty body");
    if (total > part->size) return self->fail(req, "413 Payload Too Large", "image larger than the OTA partition");

    esp_ota_handle_t handle = 0;
    // Sequential writes: sectors are erased as they are written instead of erasing the whole slot first
    esp_err_t err = esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(err));
        return self->fail(req, "500 Internal Server Error", "could not start the update");
    }

    ESP_LOGI(TAG, "update started: %u bytes -> partition %s", (unsigned)total, part->label);
    if (self->onStart_) self->onStart_(total);

    auto abortWith = [&](const char *status, const char *msg) {
        esp_ota_abort(handle);
        return self->fail(req, status, msg);
    };

    std::vector<uint8_t> buf(kChunkSize);
    size_t received = 0;
    int timeouts = 0;
    size_t lastLoggedPercent = 0;

    while (received < total) {
        const size_t want = std::min(buf.size(), total - received);
        const int n = httpd_req_recv(req, reinterpret_cast<char *>(buf.data()), want);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            if (++timeouts > kMaxTimeouts) return abortWith("408 Request Timeout", "upload timed out");
            continue;
        }
        if (n <= 0) return abortWith("500 Internal Server Error", "connection lost during upload");
        timeouts = 0;

        err = esp_ota_write(handle, buf.data(), n);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_write failed: %s", esp_err_to_name(err));
            return abortWith("500 Internal Server Error", "flash write failed");
        }
        received += n;

        if (self->onProgress_) self->onProgress_(received, total);
        const size_t percent = received * 100 / total;
        if (percent >= lastLoggedPercent + 10) {
            lastLoggedPercent = percent;
            ESP_LOGI(TAG, "%u%%", (unsigned)percent);
        }
    }

    // Verifies the image header and checksum
    err = esp_ota_end(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(err));
        return self->fail(req, "400 Bad Request",
                          err == ESP_ERR_OTA_VALIDATE_FAILED ? "image validation failed"
                                                             : "could not finalize the update");
    }

    err = esp_ota_set_boot_partition(part);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set_boot_partition failed: %s", esp_err_to_name(err));
        return self->fail(req, "500 Internal Server Error", "could not select the new firmware");
    }

    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, self->cfg_.rebootOnSuccess ? "OK, rebooting" : "OK");
    ESP_LOGI(TAG, "update complete");
    if (self->onFinish_) self->onFinish_();

    if (self->cfg_.rebootOnSuccess) {
        xTaskCreate(&OtaUpdater::rebootTask, "ota_reboot", 2048,
                    reinterpret_cast<void *>(static_cast<uintptr_t>(self->cfg_.rebootDelayMs)),
                    5, nullptr);
    }
    return ESP_OK;
}*/

esp_err_t OtaUpdater::handleUpload(httpd_req_t *req) {
    auto *self = static_cast<OtaUpdater *>(req->user_ctx);
    return doUpload(req, self, /*isWww=*/false);
}

esp_err_t OtaUpdater::handleWwwUpload(httpd_req_t *req) {
    auto *self = static_cast<OtaUpdater *>(req->user_ctx);
    return doUpload(req, self, /*isWww=*/true);
}

esp_err_t OtaUpdater::doUpload(httpd_req_t *req, OtaUpdater *self, bool isWww) {
    if (!self->authorized(req)) return self->fail(req, "401 Unauthorized", "unauthorized");

    if (bool expected = false; !self->updating_.compare_exchange_strong(expected, true)) {
        return self->fail(req, "409 Conflict", "an update is already in progress");
    }
    UpdatingGuard guard(self->updating_);

    const size_t total = req->content_len;
    if (total == 0) return self->fail(req, "400 Bad Request", "empty body");

    const esp_partition_t *part = nullptr;
    esp_ota_handle_t otaHandle = 0; // used only for the firmware path

    if (isWww) {
        part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS,
                                        self->cfg_.wwwPartitionLabel.c_str());
        if (!part)
            return self->fail(req, "500 Internal Server Error",
                              "www partition not found (check partitions.csv)");
        if (total > part->size) return self->fail(req, "413 Payload Too Large", "image larger than the www partition");

        ESP_LOGI(TAG, "erasing www partition (%u bytes)", (unsigned)part->size);
        const esp_err_t eraseErr = esp_partition_erase_range(part, 0, part->size);
        if (eraseErr != ESP_OK) {
            ESP_LOGE(TAG, "esp_partition_erase_range failed: %s", esp_err_to_name(eraseErr));
            return self->fail(req, "500 Internal Server Error", "could not erase www partition");
        }
    } else {
        part = esp_ota_get_next_update_partition(nullptr);
        if (!part) return self->fail(req, "500 Internal Server Error", "no OTA partition (check partitions.csv)");
        if (total > part->size) return self->fail(req, "413 Payload Too Large", "image larger than the OTA partition");

        const esp_err_t beginErr = esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &otaHandle);
        if (beginErr != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(beginErr));
            return self->fail(req, "500 Internal Server Error", "could not start the update");
        }
    }

    ESP_LOGI(TAG, "update started: %u bytes -> partition %s", (unsigned)total, part->label);
    if (self->onStart_) self->onStart_(total);

    auto abortWith = [&](const char *status, const char *msg) {
        if (!isWww) esp_ota_abort(otaHandle);
        return self->fail(req, status, msg);
    };

    std::vector<uint8_t> buf(kChunkSize);
    size_t received = 0;
    int timeouts = 0;
    size_t lastLoggedPercent = 0;

    while (received < total) {
        const size_t want = std::min(buf.size(), total - received);
        const int n = httpd_req_recv(req, reinterpret_cast<char *>(buf.data()), want);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            if (++timeouts > kMaxTimeouts) return abortWith("408 Request Timeout", "upload timed out");
            continue;
        }
        if (n <= 0) return abortWith("500 Internal Server Error", "connection lost during upload");
        timeouts = 0;

        esp_err_t writeErr;
        if (isWww) {
            writeErr = esp_partition_write(part, received, buf.data(), n);
        } else {
            writeErr = esp_ota_write(otaHandle, buf.data(), n);
        }
        if (writeErr != ESP_OK) {
            ESP_LOGE(TAG, "flash write failed: %s", esp_err_to_name(writeErr));
            return abortWith("500 Internal Server Error", "flash write failed");
        }
        received += n;

        if (self->onProgress_) self->onProgress_(received, total);
        const size_t percent = received * 100 / total;
        if (percent >= lastLoggedPercent + 10) {
            lastLoggedPercent = percent;
            ESP_LOGI(TAG, "%u%%", (unsigned)percent);
        }
    }

    if (!isWww) {
        const esp_err_t endErr = esp_ota_end(otaHandle);
        if (endErr != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(endErr));
            return self->fail(req, "400 Bad Request",
                              endErr == ESP_ERR_OTA_VALIDATE_FAILED
                                  ? "image validation failed"
                                  : "could not finalize the update");
        }
        const esp_err_t bootErr = esp_ota_set_boot_partition(part);
        if (bootErr != ESP_OK) {
            ESP_LOGE(TAG, "set_boot_partition failed: %s", esp_err_to_name(bootErr));
            return self->fail(req, "500 Internal Server Error", "could not select the new firmware");
        }
    }
    // www partition needs no "end"/"set_boot" step: it's just data, mounted by path, not selected at boot

    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, (self->cfg_.rebootOnSuccess && !isWww) ? "OK, rebooting" : "OK");
    ESP_LOGI(TAG, "update complete (%s)", isWww ? "www" : "firmware");
    if (self->onFinish_) self->onFinish_();

    // Only reboot for firmware updates; www changes are picked up on the next SPIFFS mount,
    // which for a running device means "on next reboot" anyway unless you unmount/remount live.
    if (self->cfg_.rebootOnSuccess && !isWww) {
        xTaskCreate(&OtaUpdater::rebootTask, "ota_reboot", 2048,
                    reinterpret_cast<void *>(static_cast<uintptr_t>(self->cfg_.rebootDelayMs)),
                    5, nullptr);
    }
    return ESP_OK;
}

void OtaUpdater::rebootTask(void *arg) {
    const auto delayMs = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(arg));
    vTaskDelay(pdMS_TO_TICKS(delayMs));
    esp_restart();
}

// ---- Rollback support ----
bool OtaUpdater::isPendingVerify() {
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    return running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

esp_err_t OtaUpdater::markAppValid() {
    return esp_ota_mark_app_valid_cancel_rollback();
}

esp_err_t OtaUpdater::rollbackAndReboot() {
    return esp_ota_mark_app_invalid_rollback_and_reboot(); // only returns on failure
}
