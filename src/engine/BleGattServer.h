#pragma once

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "host/ble_hs.h"

struct BleConfig {
    std::string deviceName = "DuckyHID";                                  // max 31 chars
    std::string serviceUuid = "12345678-1234-5678-1234-56789abcdef0";
    std::string rxUuid = "12345678-1234-5678-1234-56789abcdef1";          // browser -> ESP32 (write)
    std::string txUuid = "12345678-1234-5678-1234-56789abcdef2";          // ESP32 -> browser (notify)
    size_t maxWriteSize = 512;
    bool requireEncryption = false;   // true: writes require a paired/encrypted link
};

class BleGattServer {
public:
    using Config = BleConfig;

    // connId is the BLE connection handle; it stays valid until onDisconnect fires.
    using ConnectHandler = std::function<void(uint16_t connId)>;
    using DisconnectHandler = std::function<void(uint16_t connId)>;
    using DataHandler = std::function<void(uint16_t connId, const uint8_t *data, size_t len)>;
    using TextHandler = std::function<void(uint16_t connId, std::string_view text)>;

    explicit BleGattServer(Config cfg = Config());
    ~BleGattServer();

    BleGattServer(const BleGattServer &) = delete;
    BleGattServer &operator=(const BleGattServer &) = delete;

    // ---- Setup (only effective before begin()) ----
    BleGattServer &setDeviceName(std::string s);
    BleGattServer &setServiceUuid(std::string s);
    BleGattServer &setRxUuid(std::string s);
    BleGattServer &setTxUuid(std::string s);
    BleGattServer &setRequireEncryption(bool v);

    // ---- Callbacks (set before begin()). They run in the NimBLE host task. ----
    BleGattServer &onConnect(ConnectHandler h);
    BleGattServer &onDisconnect(DisconnectHandler h);
    BleGattServer &onData(DataHandler h);
    BleGattServer &onText(TextHandler h);

    esp_err_t begin();   // NVS + NimBLE host + GATT service; advertising starts when the host syncs
    bool isStarted() const { return started_; }

    // ---- Sending (notifications; the client must have subscribed to the TX characteristic) ----
    bool sendData(uint16_t connId, const uint8_t *data, size_t len) const;
    bool sendText(uint16_t connId, std::string_view text) const;
    void broadcastData(const uint8_t *data, size_t len) const;
    void broadcastText(std::string_view text) const;

    void disconnect(uint16_t connId) const;
    size_t clientCount() const;

    [[nodiscard]] std::string getName() const;

private:
    static int accessCb(uint16_t connHandle, uint16_t attrHandle, ble_gatt_access_ctxt *ctxt, void *arg);
    static int gapEventCb(ble_gap_event *event, void *arg);
    static void onSyncCb();
    static void onResetCb(int reason);
    static void hostTask(void *);

    bool canConfigure(const char *what) const;
    void startAdvertising();
    std::set<uint16_t> snapshotSubscribers() const;

    Config cfg_;
    bool started_ = false;
    uint8_t ownAddrType_ = 0;
    uint16_t txHandle_ = 0;
    SemaphoreHandle_t mutex_ = nullptr;
    std::set<uint16_t> connections_;
    std::set<uint16_t> subscribers_;

    // NimBLE keeps pointers to these, so they must outlive begin() and stay unchanged.
    ble_uuid128_t svcUuid_{};
    ble_uuid128_t rxUuid_{};
    ble_uuid128_t txUuid_{};
    ble_gatt_chr_def chrs_[3]{};
    ble_gatt_svc_def svcs_[2]{};

    ConnectHandler onConnect_;
    DisconnectHandler onDisconnect_;
    DataHandler onData_;
    TextHandler onText_;

    static BleGattServer *instance_;   // NimBLE's sync/reset callbacks carry no user pointer
};