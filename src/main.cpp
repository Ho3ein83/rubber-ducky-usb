#include <esp_log.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "nvs_flash.h"
#include <cerrno>
#include <cstdlib>
#include <memory>
#include <cstdio>

#include "config.h"
#include "engine/HidController.h"
#include "engine/WebSocketServer.h"
#include "engine/OtaUpdater.h"
#include "engine/WifiAccessPoint.h"
#include "engine/StaticFileServer.h"

#include "cJSON.h"
#include "payloads.h"
#include "engine/KeyMap.h"

struct Command {
    char line[160];
};

static QueueHandle_t cmdQueue;

static WebSocketServer *gLogWs = nullptr;
static vprintf_like_t gOrigVprintf = nullptr;

static int logHook(const char *fmt, va_list args) {

    const int ret = gOrigVprintf ? gOrigVprintf(fmt, args) : vprintf(fmt, args);

    if (gLogWs && gLogWs->isRunning()) {
        char buf[256];
        va_list argsCopy;
        va_copy(argsCopy, args);
        int n = vsnprintf(buf, sizeof(buf), fmt, argsCopy);
        va_end(argsCopy);

        if (n > 0) {
            if (n >= static_cast<int>(sizeof(buf))) n = sizeof(buf) - 1;
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';
            if (n > 0) gLogWs->broadcastText(std::string("LOG:") + buf);
        }
    }
    return ret;
}

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

[[noreturn]] static void hidWorker(void *arg) {
#if !DISABLE_USB_HID
    auto *hid = static_cast<HidController *>(arg);
#endif
    Command c{};
    while (true) {
        if (xQueueReceive(cmdQueue, &c, portMAX_DELAY) != pdTRUE) continue;

        ESP_LOGI("json", "Parsing JSON...");

        JsonPtr root(cJSON_Parse(c.line), cJSON_Delete);
        if (!root) {
            const char* err = cJSON_GetErrorPtr();
            ESP_LOGE("json", "Parse error near: %s", err ? err : "unknown");
            continue;
        }

        const cJSON *action = cJSON_GetObjectItemCaseSensitive(root.get(), "action");

        if (cJSON_IsString(action) && action->valuestring) {
            ESP_LOGI("json", "Action: %s", action->valuestring);

            const cJSON *commands = cJSON_GetObjectItemCaseSensitive(root.get(), "commands");

            if (cJSON_IsString(commands) && commands->valuestring) {
                if (strncmp(action->valuestring, "keystroke", 9) == 0) {

                    const auto combo = keymap::parseCombo(commands->valuestring);
                    ESP_LOGI("json", "Commands (%s): %s", combo.ok ? "valid" : "invalid", commands->valuestring);
#if !DISABLE_USB_HID
                    if (combo.ok)
                        (void) hid->keyboardTap(combo.key, combo.modifiers);
#endif

                }
                else if (strncmp(action->valuestring, "media", 5) == 0) {
                    const uint16_t usage = keymap::mediaUsage(commands->valuestring);
                    ESP_LOGI("json", "Media key: %s", commands->valuestring);
#if !DISABLE_USB_HID
                    (void) hid->mediaKey(usage);
#endif
                }
            }
            else if (strncmp(action->valuestring, "type", 4) == 0) {
                if (const cJSON *text = cJSON_GetObjectItemCaseSensitive(root.get(), "text"); cJSON_IsString(text) && text->valuestring) {
                    ESP_LOGI("json", "Type: %s", commands->valuestring);
#if !DISABLE_USB_HID
                    (void) hid->type(text->valuestring);
#endif
                }
            }
            else if (strncmp(action->valuestring, "mouse_", 6) == 0) {
                const char *mouseAction = action->valuestring + 6;
                if (const cJSON *movement = cJSON_GetObjectItemCaseSensitive(root.get(), "movement"); cJSON_IsArray(movement)) {
                    const cJSON *dx = cJSON_GetArrayItem(movement, 0);
                    const cJSON *dy = cJSON_GetArrayItem(movement, 1);
#if !DISABLE_USB_HID
                    if (cJSON_IsNumber(dx) && cJSON_IsNumber(dy)) {
                        if (strcmp(mouseAction, "move") == 0) {
                            hid->mouseMove(dx->valueint, dy->valueint);
                        }
                        else if (strcmp(mouseAction, "scroll") == 0) {
                            hid->mouseScroll(dx->valueint, dy->valueint);
                        }
                    }
#endif
                }
                const char *buttonAction = "none";
                hid_mouse_button_bm_t whichButton = MOUSE_BUTTON_LEFT;
                if (strncmp(mouseAction, "left_", 5) == 0) {
                    buttonAction = mouseAction + 5;
                    whichButton = MOUSE_BUTTON_LEFT;
                }
                else if (strncmp(mouseAction, "right_", 6) == 0) {
                    buttonAction = mouseAction + 6;
                    whichButton = MOUSE_BUTTON_RIGHT;
                }
                else if (strncmp(mouseAction, "mid_", 4) == 0) {
                    buttonAction = mouseAction + 4;
                    whichButton = MOUSE_BUTTON_MIDDLE;
                }
                if (strcmp(buttonAction, "click") == 0) {
                    ESP_LOGI("json", "Mouse %s click", whichButton == MOUSE_BUTTON_LEFT ? "left" : (whichButton == MOUSE_BUTTON_RIGHT ? "right" : "middle"));
#if !DISABLE_USB_HID
                    hid->mouseClick(whichButton);
#endif
                }
                else if (strcmp(buttonAction, "down") == 0) {
                    ESP_LOGI("json", "Mouse %s down", whichButton == MOUSE_BUTTON_LEFT ? "left" : (whichButton == MOUSE_BUTTON_RIGHT ? "right" : "middle"));
#if !DISABLE_USB_HID
                    hid->mousePress(whichButton);
#endif
                }
                else if (strcmp(buttonAction, "up") == 0) {
                    ESP_LOGI("json", "Mouse %s up", whichButton == MOUSE_BUTTON_LEFT ? "left" : (whichButton == MOUSE_BUTTON_RIGHT ? "right" : "middle"));
#if !DISABLE_USB_HID
                    hid->mouseRelease(whichButton);
#endif
                }
            }
            else if (strncmp(action->valuestring, "payload", 6) == 0) {
                const cJSON *payloadIndex = cJSON_GetObjectItemCaseSensitive(root.get(), "payload");
                if (cJSON_IsNumber(payloadIndex)) {
                    ESP_LOGI("json", "Running payload #%d", payloadIndex->valueint);
                }
#if !DISABLE_USB_HID
                size_t index = static_cast<size_t>(payloadIndex->valueint);
                executePayload(index, *hid);
#endif
            }
        }

    }

}

extern "C" void app_main() {

    // Command pipeline: WebSocket -> queue -> HID worker
    cmdQueue = xQueueCreate(16, sizeof(Command));

    // Wi-Fi (also initializes NVS)
    static WifiAccessPoint ap;
    ap.setSsid(AP_SSID).setPassword(AP_PASS);
    ESP_ERROR_CHECK(ap.begin());

#if !DISABLE_USB_HID
    // USB HID
    HidController::Config cfg;
    cfg.manufacturer = HID_MANUFACTURER;
    cfg.product = HID_PRODUCT;
    cfg.serial = HID_SERIAL;
    cfg.interfaceName = HID_INTERFACE_NAME;
    cfg.deviceVersion = HID_BCD_DEVICE_VERSION;
    cfg.productId = HID_PRODUCT_ID;
    cfg.vendorId = HID_VENDOR_ID;

    static HidController hid(cfg);
    ESP_ERROR_CHECK(hid.begin());

    while (!hid.isMounted()) vTaskDelay(pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(1000)); // let the host settle
#endif

    xTaskCreate(
        hidWorker,
        "hidWorker",
        8192,
#if DISABLE_USB_HID
        nullptr,
#else
        &hid,
#endif
        5,
        nullptr
    );

    // WebSocket
    static WebSocketServer ws;
    ws.onConnect([](const int id) { ESP_LOGI("main", "client %d joined", id); })
            .onDisconnect([](const int id) { ESP_LOGI("main", "client %d left", id); })
            .onText([](const int id, const std::string_view text) {
                Command c{};
                snprintf(c.line, sizeof(c.line), "%.*s", static_cast<int>(text.size()), text.data());
                ESP_LOGI("WS", "Input: %s", c.line);
                if (xQueueSend(cmdQueue, &c, 0) != pdTRUE)
                    (void) ws.sendText(id, "busy");
            });
    ESP_ERROR_CHECK(ws.begin());

    ESP_LOGI("main", "ready: join WiFi, open ws://%s/ws", ap.ipAddress().c_str());

    gLogWs = &ws;
    gOrigVprintf = esp_log_set_vprintf(&logHook);

#if OTA_ENABLED
    static OtaUpdater ota;
    ota.setToken(OTA_TOKEN)
    .onStart([](const size_t total){ ESP_LOGI("main", "OTA start: %u bytes", total); })
    .onFinish([] { ESP_LOGI("main", "OTA done, rebooting"); })
    .onError([](const char *why){ ESP_LOGW("main", "OTA failed: %s", why); });
    ESP_ERROR_CHECK(ota.begin(ws.handle()));

    if (OtaUpdater::isPendingVerify())
        OtaUpdater::markAppValid();
#endif

    static StaticFileServer www;
    ESP_ERROR_CHECK(www.begin(ws.handle()));

    ESP_LOGI("main", "webserver is available on http://%s", ap.ipAddress().c_str());

}