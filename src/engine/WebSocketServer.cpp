#include "WebSocketServer.h"
#include <unistd.h>
#include <vector>
#include "esp_log.h"
#include "payloads.h"

static auto TAG = "WebSocketServer";

namespace {
    struct Lock {
        explicit Lock(const SemaphoreHandle_t m) : m_(m) { xSemaphoreTake(m_, portMAX_DELAY); }
        ~Lock() { xSemaphoreGive(m_); }

        Lock(const Lock &) = delete;

        Lock &operator=(const Lock &) = delete;

        SemaphoreHandle_t m_;
    };

    // esp_http_server would free() the global ctx on stop; ours is `this`, so make that a no-op.
    void noFree(void *) {
    }
} // namespace

WebSocketServer::WebSocketServer(Config cfg) : cfg_(std::move(cfg)) {
}

WebSocketServer::~WebSocketServer() {
    stop();
    if (clientsMutex_)
        vSemaphoreDelete(clientsMutex_);
    if (sendMutex_)
        vSemaphoreDelete(sendMutex_);
}

WebSocketServer &WebSocketServer::onConnect(ConnectHandler h) {
    onConnect_ = std::move(h);
    return *this;
}

WebSocketServer &WebSocketServer::onDisconnect(DisconnectHandler h) {
    onDisconnect_ = std::move(h);
    return *this;
}

WebSocketServer &WebSocketServer::onText(TextHandler h) {
    onText_ = std::move(h);
    return *this;
}

WebSocketServer &WebSocketServer::onBinary(BinaryHandler h) {
    onBinary_ = std::move(h);
    return *this;
}

esp_err_t WebSocketServer::begin() {
    if (server_) return ESP_ERR_INVALID_STATE;

    if (!clientsMutex_) clientsMutex_ = xSemaphoreCreateMutex();
    if (!sendMutex_) sendMutex_ = xSemaphoreCreateMutex();
    if (!clientsMutex_ || !sendMutex_) return ESP_ERR_NO_MEM;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = cfg_.port;
    config.stack_size = cfg_.stackSize;
    config.max_open_sockets = cfg_.maxClients;
    config.lru_purge_enable = true; // drop the oldest socket when full (page reloads leave stale ones)
    config.close_fn = &WebSocketServer::handleClose;
    config.global_user_ctx = this;
    config.global_user_ctx_free_fn = &noFree;
    config.uri_match_fn = httpd_uri_match_wildcard;

    esp_err_t err = httpd_start(&server_, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed: %s", esp_err_to_name(err));
        server_ = nullptr;
        return err;
    }

    httpd_uri_t ws = {};
    ws.uri = cfg_.path.c_str();
    ws.method = HTTP_GET;
    ws.handler = &WebSocketServer::handleRequest;
    ws.user_ctx = this;
    ws.is_websocket = true;

    httpd_uri_t payloadsUri = {};
    payloadsUri.uri = "/payloads";
    payloadsUri.method = HTTP_GET;
    payloadsUri.handler = &WebSocketServer::listPayloads;
    payloadsUri.user_ctx = this;

    err = httpd_register_uri_handler(server_, &ws);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register handler failed: %s", esp_err_to_name(err));
        httpd_stop(server_);
        server_ = nullptr;
        return err;
    }

    err = httpd_register_uri_handler(server_, &payloadsUri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register payloads handler failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "listening on port %u, path %s", cfg_.port, cfg_.path.c_str());
    return ESP_OK;
}

void WebSocketServer::stop() {
    if (!server_) return;
    httpd_handle_t s = server_;
    server_ = nullptr;
    httpd_stop(s); // calls handleClose for each open socket
    Lock l(clientsMutex_);
    clients_.clear();
}

bool WebSocketServer::sendText(const int clientId, const std::string_view text) const {
    return sendFrame(clientId, HTTPD_WS_TYPE_TEXT, reinterpret_cast<const uint8_t *>(text.data()), text.size());
}

bool WebSocketServer::sendBinary(const int clientId, const uint8_t *data, const size_t len) const {
    return sendFrame(clientId, HTTPD_WS_TYPE_BINARY, data, len);
}

void WebSocketServer::broadcastText(const std::string_view text) const {
    for (const int fd: snapshotClients()) sendText(fd, text);
}

void WebSocketServer::broadcastBinary(const uint8_t *data, const size_t len) const {
    for (const int fd: snapshotClients()) sendBinary(fd, data, len);
}

void WebSocketServer::disconnect(const int clientId) const {
    if (server_) httpd_sess_trigger_close(server_, clientId);
}

size_t WebSocketServer::clientCount() const {
    Lock l(clientsMutex_);
    return clients_.size();
}

esp_err_t WebSocketServer::handleRequest(httpd_req_t *req) {
    auto *self = static_cast<WebSocketServer *>(req->user_ctx);
    const int fd = httpd_req_to_sockfd(req);

    if (req->method == HTTP_GET) {
        // the WebSocket handshake
        self->addClient(fd);
        ESP_LOGI(TAG, "client %d connected", fd);
        if (self->onConnect_) self->onConnect_(fd);
        return ESP_OK;
    }

    httpd_ws_frame_t frame = {};
    // First call with len 0 only fills in frame.len and frame.type
    esp_err_t err = httpd_ws_recv_frame(req, &frame, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "recv header failed: %s", esp_err_to_name(err));
        return err;
    }
    if (frame.len > self->cfg_.maxMessageSize) {
        ESP_LOGW(TAG, "client %d: message too large (%u)", fd, (unsigned)frame.len);
        return ESP_ERR_INVALID_SIZE; // returning an error closes the connection
    }

    std::vector<uint8_t> buf(frame.len + 1, 0); // +1 keeps text null-terminated
    if (frame.len > 0) {
        frame.payload = buf.data();
        err = httpd_ws_recv_frame(req, &frame, frame.len);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "recv payload failed: %s", esp_err_to_name(err));
            return err;
        }
    }

    switch (frame.type) {
        case HTTPD_WS_TYPE_TEXT:
            if (self->onText_) {
                self->onText_(fd, std::string_view(reinterpret_cast<const char *>(buf.data()), frame.len));
            }
            break;
        case HTTPD_WS_TYPE_BINARY:
            if (self->onBinary_) self->onBinary_(fd, buf.data(), frame.len);
            break;
        default:
            // PING/PONG/CLOSE are answered by the server; fragments are not reassembled.
            break;
    }
    return ESP_OK;
}

esp_err_t WebSocketServer::listPayloads(httpd_req_t *req) {
    std::string json = "[";
    for (size_t i = 0; i < std::size(payloadsName); i++) {
        if (i > 0) json += ",";
        json += "\"" + payloadsName[i] + "\"";
    }
    json += "]";

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_send(req, json.c_str(), json.length());
    return ESP_OK;
}

// ---- Server callbacks ----
void WebSocketServer::handleClose(httpd_handle_t hd, const int fd) {
    if(auto *self = static_cast<WebSocketServer *>(httpd_get_global_user_ctx(hd)); self && self->removeClient(fd) && self->onDisconnect_)
        self->onDisconnect_(fd);
    close(fd); // a custom close_fn is responsible for closing the socket
}

// ---- Sending ----
bool WebSocketServer::sendFrame(int fd, httpd_ws_type_t type, const uint8_t *data, size_t len) const {
    if (!server_) return false;

    httpd_ws_frame_t f = {};
    f.type = type;
    f.final = true;
    f.payload = const_cast<uint8_t *>(data);
    f.len = len;

    esp_err_t err;
    {
        Lock l(sendMutex_); // keep frames from different tasks from interleaving
        err = httpd_ws_send_frame_async(server_, fd, &f);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "send to %d failed: %s", fd, esp_err_to_name(err));
        return false;
    }
    return true;
}

std::set<int> WebSocketServer::snapshotClients() const {
    Lock l(clientsMutex_);
    return clients_;
}

// ---- Client tracking ----
void WebSocketServer::addClient(const int fd) {
    Lock l(clientsMutex_);
    clients_.insert(fd);
}

bool WebSocketServer::removeClient(const int fd) {
    Lock l(clientsMutex_);
    return clients_.erase(fd) > 0;
}
