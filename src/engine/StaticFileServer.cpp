#include "StaticFileServer.h"

#include <cstring>
#include <string>

#include "esp_log.h"
#include "esp_spiffs.h"

static auto TAG = "StaticFileServer";

namespace {
    struct ExtMap {
        const char *ext;
        const char *type;
    };

    // Checked in order; first match wins. Keep the most common ones near the top.
    constexpr ExtMap kContentTypes[] = {
        {".html", "text/html"},
        {".css", "text/css"},
        {".js", "application/javascript"},
        {".json", "application/json"},
        {".png", "image/png"},
        {".jpg", "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif", "image/gif"},
        {".svg", "image/svg+xml"},
        {".ico", "image/x-icon"},
        {".woff", "font/woff"},
        {".woff2", "font/woff2"},
        {".ttf", "font/ttf"},
        {".txt", "text/plain"},
        {".map", "application/json"}, // source maps
        {".mjs", "application/javascript"},
    };

    bool endsWith(const std::string &s, const char *suffix) {
        const size_t n = strlen(suffix);
        return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
    }
}

StaticFileServer::StaticFileServer(Config cfg) : cfg_(std::move(cfg)) {}

StaticFileServer::~StaticFileServer() {
    if (mounted_) esp_vfs_spiffs_unregister(cfg_.partitionLabel.c_str());
}

const char *StaticFileServer::contentTypeFor(const std::string &path) {
    // Strip a trailing ".gz" before matching, so style.css.gz still maps to text/css
    std::string base = path;
    if (endsWith(base, ".gz")) base.resize(base.size() - 3);

    for (const auto &m: kContentTypes)
        if (endsWith(base, m.ext)) return m.type;
    return "application/octet-stream";
}

esp_err_t StaticFileServer::begin(httpd_handle_t server) {
    if (mounted_) return ESP_ERR_INVALID_STATE;
    if (!server) {
        ESP_LOGE(TAG, "no HTTP server: start it before calling begin()");
        return ESP_ERR_INVALID_ARG;
    }

    esp_vfs_spiffs_conf_t conf = {};
    conf.base_path = cfg_.mountPath.c_str();
    conf.partition_label = cfg_.partitionLabel.c_str();
    conf.max_files = cfg_.maxOpenFiles;
    conf.format_if_mount_failed = cfg_.formatIfMountFailed;

    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err != ESP_OK) {
        if (err == ESP_ERR_NOT_FOUND) {
            ESP_LOGE(TAG, "partition \"%s\" not found (check partitions.csv)", cfg_.partitionLabel.c_str());
        } else if (err == ESP_FAIL) {
            ESP_LOGE(TAG, "failed to mount or format SPIFFS (image corrupt or never flashed?)");
        } else {
            ESP_LOGE(TAG, "esp_vfs_spiffs_register failed: %s", esp_err_to_name(err));
        }
        return err;
    }
    mounted_ = true;

    size_t used = 0, total = 0;
    if (spaceInfo(used, total) == ESP_OK) {
        ESP_LOGI(TAG, "mounted \"%s\": %u / %u bytes used", cfg_.partitionLabel.c_str(),
                 (unsigned)used, (unsigned)total);
    }

    httpd_uri_t uri = {};
    // Wildcard: catches every path under urlPrefix. Register this AFTER your other routes
    // (WebSocket, OTA) so it doesn't shadow more specific handlers with the same prefix.
    static std::string wildcard = cfg_.urlPrefix + (cfg_.urlPrefix.back() == '/' ? "*" : "/*");
    uri.uri = wildcard.c_str();
    uri.method = HTTP_GET;
    uri.handler = &StaticFileServer::handleRequest;
    uri.user_ctx = this;

    err = httpd_register_uri_handler(server, &uri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "register handler failed: %s", esp_err_to_name(err));
        esp_vfs_spiffs_unregister(cfg_.partitionLabel.c_str());
        mounted_ = false;
        return err;
    }

    ESP_LOGI(TAG, "serving %s from partition \"%s\"", wildcard.c_str(), cfg_.partitionLabel.c_str());
    return ESP_OK;
}

esp_err_t StaticFileServer::spaceInfo(size_t &usedBytes, size_t &totalBytes) const {
    if (!mounted_) return ESP_ERR_INVALID_STATE;
    return esp_spiffs_info(cfg_.partitionLabel.c_str(), &totalBytes, &usedBytes);
}

esp_err_t StaticFileServer::handleRequest(httpd_req_t *req) {
    auto *self = static_cast<StaticFileServer *>(req->user_ctx);

    // req->uri includes any query string; strip it before touching the filesystem
    std::string urlPath(req->uri);
    const size_t q = urlPath.find('?');
    if (q != std::string::npos) urlPath.resize(q);

    if (urlPath.empty() || urlPath.back() == '/') urlPath += self->cfg_.indexFile;

    // Build the real filesystem path: mountPath + urlPath (urlPath always starts with '/')
    std::string fsPath = self->cfg_.mountPath + urlPath;

    // Reject ".." to prevent escaping the mounted partition
    if (fsPath.find("..") != std::string::npos) {
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_sendstr(req, "bad path");
        return ESP_OK;
    }

    // Prefer a pre-gzipped variant if the client accepts it and it exists
    bool serveGzip = false;
    FILE *f = nullptr;
    size_t acceptLen = httpd_req_get_hdr_value_len(req, "Accept-Encoding");
    if (acceptLen > 0) {
        std::string accept(acceptLen + 1, '\0');
        httpd_req_get_hdr_value_str(req, "Accept-Encoding", accept.data(), accept.size());
        if (accept.find("gzip") != std::string::npos) {
            f = fopen((fsPath + ".gz").c_str(), "rb");
            if (f) serveGzip = true;
        }
    }
    if (!f) f = fopen(fsPath.c_str(), "rb");

    // SPA fallback: if the exact path wasn't found and it isn't already the index,
    // try the index file so client-side routers can handle the URL themselves.
    if (!f && urlPath != "/" + self->cfg_.indexFile) {
        std::string fallback = self->cfg_.mountPath + "/" + self->cfg_.indexFile;
        f = fopen(fallback.c_str(), "rb");
        if (f) fsPath = fallback;
    }

    if (!f) {
        httpd_resp_set_status(req, "404 Not Found");
        httpd_resp_set_type(req, "text/plain");
        httpd_resp_sendstr(req, "not found");
        return ESP_OK;
    }

    httpd_resp_set_type(req, contentTypeFor(fsPath));
    if (serveGzip) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=3600");

    char buf[1024];
    size_t n;
    esp_err_t err = ESP_OK;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        err = httpd_resp_send_chunk(req, buf, n);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "send_chunk failed for %s: %s", fsPath.c_str(), esp_err_to_name(err));
            break;
        }
    }
    fclose(f);

    if (err == ESP_OK) httpd_resp_send_chunk(req, nullptr, 0); // terminates the chunked response
    return ESP_OK;
}
