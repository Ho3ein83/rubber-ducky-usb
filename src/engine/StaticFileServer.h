#pragma once

#include <cstdint>
#include <string>

#include "config.h"
#include "esp_err.h"
#include "esp_http_server.h"

struct StaticFileServerConfig {
    std::string partitionLabel = WWW_PARTITION_LABEL;
    std::string mountPath = WWW_VFS_MOUNT_POINT;
    std::string urlPrefix = "/"; // URL prefix this handler serves
    std::string indexFile = "index.html"; // served for "/" and any path ending in "/"
    size_t maxOpenFiles = 5;
    bool formatIfMountFailed = false; // true: auto-format a corrupt SPIFFS on first boot
};

class StaticFileServer {
public:
    using Config = StaticFileServerConfig;

    explicit StaticFileServer(Config cfg = Config());

    ~StaticFileServer();

    StaticFileServer(const StaticFileServer &) = delete;

    StaticFileServer &operator=(const StaticFileServer &) = delete;

    esp_err_t begin(httpd_handle_t server); // mounts SPIFFS + registers the wildcard route
    bool isMounted() const { return mounted_; }

    // Diagnostics
    esp_err_t spaceInfo(size_t &usedBytes, size_t &totalBytes) const;

private:
    static esp_err_t handleRequest(httpd_req_t *req);

    static const char *contentTypeFor(const std::string &path);

    Config cfg_;
    bool mounted_ = false;
};
