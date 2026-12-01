#include "BleGattServer.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "esp_log.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

extern "C" void ble_store_config_init(void);

static const char *TAG = "BleGattServer";

BleGattServer *BleGattServer::instance_ = nullptr;

namespace {

struct Lock {
    explicit Lock(const SemaphoreHandle_t m) : m_(m) { xSemaphoreTake(m_, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(m_); }
    Lock(const Lock &) = delete;
    Lock &operator=(const Lock &) = delete;
    SemaphoreHandle_t m_;
};

// "12345678-1234-5678-1234-56789abcdef0" -> NimBLE's little-endian 128-bit UUID
bool parseUuid128(const std::string &s, ble_uuid128_t &out) {
    uint8_t bytes[16];
    int n = 0, hi = -1;
    for (char c : s) {
        if (c == '-') continue;
        int v;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        else return false;
        if (hi < 0) {
            hi = v;
        } else {
            if (n >= 16) return false;
            bytes[n++] = static_cast<uint8_t>((hi << 4) | v);
            hi = -1;
        }
    }
    if (n != 16 || hi >= 0) return false;
    out.u.type = BLE_UUID_TYPE_128;
    for (int i = 0; i < 16; i++) out.value[i] = bytes[15 - i];
    return true;
}

}  // namespace

BleGattServer::BleGattServer(Config cfg) : cfg_(std::move(cfg)) {}

BleGattServer::~BleGattServer() {
    if (mutex_) vSemaphoreDelete(mutex_);
}

bool BleGattServer::canConfigure(const char *what) const {
    if (started_) {
        ESP_LOGW(TAG, "%s ignored: call it before begin()", what);
        return false;
    }
    return true;
}

BleGattServer &BleGattServer::setDeviceName(std::string s)  { if (canConfigure("setDeviceName")) cfg_.deviceName = std::move(s); return *this; }
BleGattServer &BleGattServer::setServiceUuid(std::string s) { if (canConfigure("setServiceUuid")) cfg_.serviceUuid = std::move(s); return *this; }
BleGattServer &BleGattServer::setRxUuid(std::string s)      { if (canConfigure("setRxUuid")) cfg_.rxUuid = std::move(s); return *this; }
BleGattServer &BleGattServer::setTxUuid(std::string s)      { if (canConfigure("setTxUuid")) cfg_.txUuid = std::move(s); return *this; }
BleGattServer &BleGattServer::setRequireEncryption(bool v)  { if (canConfigure("setRequireEncryption")) cfg_.requireEncryption = v; return *this; }

BleGattServer &BleGattServer::onConnect(ConnectHandler h)       { onConnect_ = std::move(h); return *this; }
BleGattServer &BleGattServer::onDisconnect(DisconnectHandler h) { onDisconnect_ = std::move(h); return *this; }
BleGattServer &BleGattServer::onData(DataHandler h)             { onData_ = std::move(h); return *this; }
BleGattServer &BleGattServer::onText(TextHandler h)             { onText_ = std::move(h); return *this; }

esp_err_t BleGattServer::begin() {
    if (started_) return ESP_ERR_INVALID_STATE;

    if (cfg_.deviceName.empty() || cfg_.deviceName.size() > 31) {
        ESP_LOGE(TAG, "device name must be 1-31 characters");
        return ESP_ERR_INVALID_ARG;
    }
    if (!parseUuid128(cfg_.serviceUuid, svcUuid_) ||
        !parseUuid128(cfg_.rxUuid, rxUuid_) ||
        !parseUuid128(cfg_.txUuid, txUuid_)) {
        ESP_LOGE(TAG, "invalid UUID (expected xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx)");
        return ESP_ERR_INVALID_ARG;
    }

    mutex_ = xSemaphoreCreateMutex();
    if (!mutex_) return ESP_ERR_NO_MEM;

    // NVS is needed for PHY calibration data and bonding keys (safe to call again if already done)
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    instance_ = this;

    // ---- GATT table: one service, RX (write) + TX (notify) ----
    uint16_t rxFlags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP;
    if (cfg_.requireEncryption) rxFlags |= BLE_GATT_CHR_F_WRITE_ENC;

    chrs_[0].uuid = &rxUuid_.u;
    chrs_[0].access_cb = &BleGattServer::accessCb;
    chrs_[0].arg = this;
    chrs_[0].flags = rxFlags;

    chrs_[1].uuid = &txUuid_.u;
    chrs_[1].access_cb = &BleGattServer::accessCb;
    chrs_[1].arg = this;
    chrs_[1].val_handle = &txHandle_;
    chrs_[1].flags = BLE_GATT_CHR_F_NOTIFY;
    // chrs_[2] stays zeroed: the terminator

    svcs_[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
    svcs_[0].uuid = &svcUuid_.u;
    svcs_[0].characteristics = chrs_;
    // svcs_[1] stays zeroed: the terminator

    // ---- NimBLE host ----
    err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init failed: %s", esp_err_to_name(err));
        return err;
    }

    ble_hs_cfg.reset_cb = &BleGattServer::onResetCb;
    ble_hs_cfg.sync_cb = &BleGattServer::onSyncCb;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    // "Just Works" pairing with bonding: encrypted link, but no man-in-the-middle protection
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

    ble_svc_gap_init();
    ble_svc_gatt_init();

    int rc = ble_gatts_count_cfg(svcs_);
    if (rc == 0) rc = ble_gatts_add_svcs(svcs_);
    if (rc != 0) {
        ESP_LOGE(TAG, "GATT setup failed, rc=%d", rc);
        return ESP_FAIL;
    }

    rc = ble_svc_gap_device_name_set(cfg_.deviceName.c_str());
    if (rc != 0) {
        ESP_LOGE(TAG, "device name set failed, rc=%d", rc);
        return ESP_FAIL;
    }

    ble_store_config_init();
    nimble_port_freertos_init(&BleGattServer::hostTask);

    started_ = true;
    ESP_LOGI(TAG, "BLE host started, device name \"%s\"", cfg_.deviceName.c_str());
    return ESP_OK;
}

void BleGattServer::hostTask(void *) {
    nimble_port_run();   // returns only when nimble_port_stop() is called
    nimble_port_freertos_deinit();
}

void BleGattServer::onResetCb(const int reason) {
    ESP_LOGW(TAG, "host reset, reason=%d", reason);
}

void BleGattServer::onSyncCb() {
    BleGattServer *self = instance_;
    if (!self) return;

    int rc = ble_hs_util_ensure_addr(0);
    if (rc == 0) rc = ble_hs_id_infer_auto(0, &self->ownAddrType_);
    if (rc != 0) {
        ESP_LOGE(TAG, "address setup failed, rc=%d", rc);
        return;
    }
    self->startAdvertising();
}

void BleGattServer::startAdvertising() {
    // Advertising packet: flags + our 128-bit service UUID (so browsers can filter by service)
    ble_hs_adv_fields fields = {};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.uuids128 = &svcUuid_;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_set_fields failed, rc=%d", rc);
        return;
    }

    // Scan response: the device name (it doesn't fit next to a 128-bit UUID)
    const char *name = ble_svc_gap_device_name();
    ble_hs_adv_fields rsp = {};
    rsp.name = reinterpret_cast<const uint8_t *>(name);
    rsp.name_len = static_cast<uint8_t>(strlen(name));
    rsp.name_is_complete = 1;
    rc = ble_gap_adv_rsp_set_fields(&rsp);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_rsp_set_fields failed, rc=%d", rc);
        return;
    }

    ble_gap_adv_params params = {};
    params.conn_mode = BLE_GAP_CONN_MODE_UND;   // connectable
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;   // general discoverable
    rc = ble_gap_adv_start(ownAddrType_, nullptr, BLE_HS_FOREVER, &params,
                           &BleGattServer::gapEventCb, this);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "adv_start failed, rc=%d", rc);
        return;
    }
    ESP_LOGI(TAG, "advertising as \"%s\"", name);
}

// ---- GAP events (connect / disconnect / subscribe) ----
int BleGattServer::gapEventCb(ble_gap_event *event, void *arg) {
    auto *self = static_cast<BleGattServer *>(arg);

    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                const uint16_t id = event->connect.conn_handle;
                {
                    Lock l(self->mutex_);
                    self->connections_.insert(id);
                }
                ESP_LOGI(TAG, "client %u connected", id);
                if (self->onConnect_) self->onConnect_(id);
            } else {
                ESP_LOGW(TAG, "connect failed, status=%d", event->connect.status);
                self->startAdvertising();
            }
            break;

        case BLE_GAP_EVENT_DISCONNECT: {
            const uint16_t id = event->disconnect.conn.conn_handle;
            {
                Lock l(self->mutex_);
                self->connections_.erase(id);
                self->subscribers_.erase(id);
            }
            ESP_LOGI(TAG, "client %u disconnected, reason=%d", id, event->disconnect.reason);
            if (self->onDisconnect_) self->onDisconnect_(id);
            self->startAdvertising();   // allow the next connection
            break;
        }

        case BLE_GAP_EVENT_ADV_COMPLETE:
            self->startAdvertising();
            break;

        case BLE_GAP_EVENT_SUBSCRIBE:
            if (event->subscribe.attr_handle == self->txHandle_) {
                Lock l(self->mutex_);
                if (event->subscribe.cur_notify) {
                    self->subscribers_.insert(event->subscribe.conn_handle);
                } else {
                    self->subscribers_.erase(event->subscribe.conn_handle);
                }
                ESP_LOGI(TAG, "client %u %s notifications", event->subscribe.conn_handle,
                         event->subscribe.cur_notify ? "enabled" : "disabled");
            }
            break;

        case BLE_GAP_EVENT_MTU:
            ESP_LOGI(TAG, "client %u MTU = %u", event->mtu.conn_handle, event->mtu.value);
            break;

        default:
            break;
    }
    return 0;
}

// ---- GATT access (writes from the browser land here) ----
int BleGattServer::accessCb(const uint16_t connHandle, uint16_t, ble_gatt_access_ctxt *ctxt, void *arg) {
    const auto *self = static_cast<BleGattServer *>(arg);

    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return BLE_ATT_ERR_UNLIKELY;   // the TX characteristic is notify-only
    }

    const uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len > self->cfg_.maxWriteSize)
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    std::vector<uint8_t> buf(len);
    uint16_t copied = 0;
    if (len > 0 && ble_hs_mbuf_to_flat(ctxt->om, buf.data(), len, &copied) != 0)
        return BLE_ATT_ERR_UNLIKELY;

    if (self->onData_) self->onData_(connHandle, buf.data(), copied);
    if (self->onText_) {
        self->onText_(connHandle,
                      std::string_view(reinterpret_cast<const char *>(buf.data()), copied));
    }
    return 0;
}

// ---- Sending ----
std::set<uint16_t> BleGattServer::snapshotSubscribers() const {
    Lock l(mutex_);
    return subscribers_;
}

size_t BleGattServer::clientCount() const {
    if (!mutex_) return 0;
    Lock l(mutex_);
    return connections_.size();
}

std::string BleGattServer::getName() const {
    return cfg_.deviceName;
}

bool BleGattServer::sendData(const uint16_t connId, const uint8_t *data, const size_t len) const {
    if (!started_) return false;
    {
        Lock l(mutex_);
        if (!subscribers_.contains(connId)) return false;   // client hasn't enabled notifications
    }

    const uint16_t mtu = ble_att_mtu(connId);
    if (mtu <= 3) return false;
    const size_t chunk = mtu - 3;   // payload that fits in one notification

    for (size_t off = 0; off < len; off += chunk) {
        const size_t n = std::min(chunk, len - off);
        os_mbuf *om = ble_hs_mbuf_from_flat(data + off, static_cast<uint16_t>(n));
        if (!om) return false;
        if (const int rc = ble_gatts_notify_custom(connId, txHandle_, om); rc != 0) {
            ESP_LOGW(TAG, "notify to %u failed, rc=%d", connId, rc);
            return false;
        }
    }
    return true;
}

bool BleGattServer::sendText(const uint16_t connId, const std::string_view text) const {
    return sendData(connId, reinterpret_cast<const uint8_t *>(text.data()), text.size());
}

void BleGattServer::broadcastData(const uint8_t *data, const size_t len) const {
    for (const uint16_t id : snapshotSubscribers()) sendData(id, data, len);
}

void BleGattServer::broadcastText(const std::string_view text) const {
    for (const uint16_t id : snapshotSubscribers()) sendText(id, text);
}

void BleGattServer::disconnect(const uint16_t connId) const {
    if (started_) ble_gap_terminate(connId, BLE_ERR_REM_USER_CONN_TERM);
}