#pragma once

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>

#include "config.h"
#include "esp_err.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

struct WebSocketConfig {
    uint16_t port = WS_PORT;
    std::string path = WS_PATH;
    uint8_t maxClients = WS_MAX_CLIENTS;
    size_t maxMessageSize = WS_MAX_MESSAGE_SIZE;
    uint16_t stackSize = WS_STACK_SIZE;
};

class WebSocketServer {
public:
    using Config = WebSocketConfig;

    // clientId is the socket fd; it stays valid until onDisconnect fires.
    using ConnectHandler = std::function<void(int clientId)>;
    using DisconnectHandler = std::function<void(int clientId)>;
    using TextHandler = std::function<void(int clientId, std::string_view text)>;
    using BinaryHandler = std::function<void(int clientId, const uint8_t *data, size_t len)>;

    explicit WebSocketServer(Config cfg = Config());

    ~WebSocketServer();

    WebSocketServer(const WebSocketServer &) = delete;

    WebSocketServer &operator=(const WebSocketServer &) = delete;

    // ---- Callbacks (set before begin()). They run in the HTTP server task. ----
    WebSocketServer &onConnect(ConnectHandler h);

    WebSocketServer &onDisconnect(DisconnectHandler h);

    WebSocketServer &onText(TextHandler h);

    WebSocketServer &onBinary(BinaryHandler h);

    esp_err_t begin();

    void stop();

    [[nodiscard]] bool isRunning() const { return server_ != nullptr; }

    // ---- Sending (safe from any task) ----
    bool sendText(int clientId, std::string_view text) const;

    bool sendBinary(int clientId, const uint8_t *data, size_t len) const;

    void broadcastText(std::string_view text) const;

    void broadcastBinary(const uint8_t *data, size_t len) const;

    void disconnect(int clientId) const;

    [[nodiscard]] size_t clientCount() const;

    httpd_handle_t handle() const { return server_; } // to register extra routes

private:
    static esp_err_t handleRequest(httpd_req_t *req);

    static esp_err_t listPayloads(httpd_req_t *req); // list payloads as JSON

    static void handleClose(httpd_handle_t hd, int fd);

    bool sendFrame(int fd, httpd_ws_type_t type, const uint8_t *data, size_t len) const;

    std::set<int> snapshotClients() const;

    void addClient(int fd);

    bool removeClient(int fd); // true if it was a WebSocket client

    Config cfg_;
    httpd_handle_t server_ = nullptr;
    SemaphoreHandle_t clientsMutex_ = nullptr;
    SemaphoreHandle_t sendMutex_ = nullptr;
    std::set<int> clients_;

    ConnectHandler onConnect_;
    DisconnectHandler onDisconnect_;
    TextHandler onText_;
    BinaryHandler onBinary_;
};
