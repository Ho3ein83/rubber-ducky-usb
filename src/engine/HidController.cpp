#include "HidController.h"

#include <algorithm>
#include <cstring>
#include <portmacro.h>
#include <freertos/projdefs.h>
#include <freertos/semphr.h>

#include "class/hid/hid_device.h"
#include "esp_log.h"
#include "KeyMap.h"
#include "device/usbd.h"
#include "freertos/task.h"

static auto TAG = "HidController";

namespace {
    enum : uint8_t { RID_KEYBOARD = 1, RID_MOUSE = 2, RID_CONSUMER = 3 };

    constexpr uint8_t kReportDesc[] = {
        TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(RID_KEYBOARD)),
        TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(RID_MOUSE)),
        TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(RID_CONSUMER)),
    };

    constexpr uint8_t kEpIn = 0x81;
    constexpr uint8_t kEpSize = 16;
    constexpr uint8_t kPollMs = 10;

    constexpr uint8_t kConfigDesc[] = {
        TUD_CONFIG_DESCRIPTOR(1, 1, 0,
                              TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN,
                              TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
        // itf, string index (4 = interface name), protocol, report desc len, EP, size, interval
        TUD_HID_DESCRIPTOR(0, 4, HID_ITF_PROTOCOL_NONE,
                           sizeof(kReportDesc), kEpIn, kEpSize, kPollMs),
    };

    // [ascii][0] = needs shift, [ascii][1] = HID keycode
    const uint8_t kAsciiToKeycode[128][2] = {HID_ASCII_TO_KEYCODE};

    struct Lock {
        explicit Lock(const SemaphoreHandle_t m) : m_(m) { xSemaphoreTakeRecursive(m_, portMAX_DELAY); }
        ~Lock() { xSemaphoreGiveRecursive(m_); }

        Lock(const Lock &) = delete;

        Lock &operator=(const Lock &) = delete;

        SemaphoreHandle_t m_;
    };

    inline void delayMs(const uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
} // namespace

// ---- TinyUSB callbacks ----
extern "C" {
uint8_t const *tud_hid_descriptor_report_cb(uint8_t) { return kReportDesc; }
uint16_t tud_hid_get_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t *, uint16_t) { return 0; }

void tud_hid_set_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t const *, uint16_t) {
}
}

// ---- Construction / setup ----
HidController::HidController(Config cfg) : cfg_(std::move(cfg)) {
}

HidController::~HidController() {
    if (mutex_)
        vSemaphoreDelete(mutex_);
}

bool HidController::canConfigure(const char *what) const {
    if (started_) {
        ESP_LOGW(TAG, "%s ignored: call it before begin()", what);
        return false;
    }
    return true;
}

HidController &HidController::setLanguage(uint16_t v) {
    if (canConfigure("setLanguage")) cfg_.language = v;
    return *this;
}

HidController &HidController::setManufacturer(std::string s) {
    if (canConfigure("setManufacturer")) cfg_.manufacturer = std::move(s);
    return *this;
}

HidController &HidController::setProduct(std::string s) {
    if (canConfigure("setProduct")) cfg_.product = std::move(s);
    return *this;
}

HidController &HidController::setSerial(std::string s) {
    if (canConfigure("setSerial")) cfg_.serial = std::move(s);
    return *this;
}

HidController &HidController::setInterfaceName(std::string s) {
    if (canConfigure("setInterfaceName")) cfg_.interfaceName = std::move(s);
    return *this;
}

HidController &HidController::setVendorId(uint16_t v) {
    if (canConfigure("setVendorId")) cfg_.vendorId = v;
    return *this;
}

HidController &HidController::setProductId(uint16_t v) {
    if (canConfigure("setProductId")) cfg_.productId = v;
    return *this;
}

HidController &HidController::setDeviceVersion(uint16_t v) {
    if (canConfigure("setDeviceVersion")) cfg_.deviceVersion = v;
    return *this;
}

esp_err_t HidController::begin() {
    if (started_) return ESP_ERR_INVALID_STATE;

    mutex_ = xSemaphoreCreateRecursiveMutex();
    if (!mutex_) return ESP_ERR_NO_MEM;

    langId_[0] = cfg_.language & 0xFF;
    langId_[1] = (cfg_.language >> 8) & 0xFF;
    strings_ = {
        langId_,
        cfg_.manufacturer.c_str(),
        cfg_.product.c_str(),
        cfg_.serial.c_str(),
        cfg_.interfaceName.c_str()
    };

    deviceDesc_ = {};
    deviceDesc_.bLength = sizeof(tusb_desc_device_t);
    deviceDesc_.bDescriptorType = TUSB_DESC_DEVICE;
    deviceDesc_.bcdUSB = 0x0200;
    deviceDesc_.bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE;
    deviceDesc_.idVendor = cfg_.vendorId;
    deviceDesc_.idProduct = cfg_.productId;
    deviceDesc_.bcdDevice = cfg_.deviceVersion;
    deviceDesc_.iManufacturer = 1;
    deviceDesc_.iProduct = 2;
    deviceDesc_.iSerialNumber = 3;
    deviceDesc_.bNumConfigurations = 1;

    tinyusb_config_t tusb = {};
    tusb.device_descriptor = &deviceDesc_;
    tusb.string_descriptor = strings_.data();
    tusb.string_descriptor_count = strings_.size();
    tusb.configuration_descriptor = kConfigDesc;
    tusb.external_phy = false;

    if (const esp_err_t err = tinyusb_driver_install(&tusb); err != ESP_OK) {
        ESP_LOGE(TAG, "tinyusb_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }
    started_ = true;
    return ESP_OK;
}

bool HidController::isMounted() const { return started_ && tud_mounted(); }

// ---- Low-level senders (caller holds the lock) ----
bool HidController::waitReady(const uint32_t timeoutMs) {
    const TickType_t start = xTaskGetTickCount();
    const TickType_t timeout = pdMS_TO_TICKS(timeoutMs);
    while (!tud_hid_ready()) {
        if (!tud_mounted()) return false;
        if (xTaskGetTickCount() - start > timeout) return false;
        vTaskDelay(1);
    }
    return true;
}

bool HidController::sendKeyboard(const uint8_t modifiers, const uint8_t keycode) {
    if (!waitReady()) return false;
    const uint8_t keys[6] = {keycode};
    return tud_hid_keyboard_report(RID_KEYBOARD, modifiers, keycode ? keys : nullptr);
}

bool HidController::sendMouse(const uint8_t buttons, const int8_t dx, const int8_t dy, const int8_t wheel, const int8_t pan) {
    if (!waitReady()) return false;
    return tud_hid_mouse_report(RID_MOUSE, buttons, dx, dy, wheel, pan);
}

bool HidController::sendConsumer(const uint16_t usage) {
    if (!waitReady()) return false;
    return tud_hid_report(RID_CONSUMER, &usage, sizeof(usage));
}

// ---- Keyboard ----
bool HidController::keyboardPress(const uint8_t keycode, const uint8_t modifiers) const {
    if (!started_) return false;
    Lock l(mutex_);
    return sendKeyboard(modifiers, keycode);
}

bool HidController::keyboardRelease() const {
    if (!started_) return false;
    Lock l(mutex_);
    return sendKeyboard(0, 0);
}

bool HidController::keyboardTap(const uint8_t keycode, const uint8_t modifiers, const uint32_t holdMs) const {
    if (!started_) return false;
    Lock l(mutex_);
    if (!sendKeyboard(modifiers, keycode)) return false;
    delayMs(holdMs);
    return sendKeyboard(0, 0);
}

bool HidController::eval(const char *keys, const uint32_t holdMs) const {
    const auto combo = keymap::parseCombo(keys);
    if (combo.ok)
        return keyboardTap(combo.key, combo.modifiers, holdMs);
    return false;
}

bool HidController::typeChar(const char c, const uint32_t holdMs) const {
    if (!started_) return false;
    uint8_t shift = 0, key = 0;
    if (c == '\n' || c == '\r') {
        key = HID_KEY_ENTER;
    } else {
        const auto uc = static_cast<unsigned char>(c);
        if (uc >= 128) return false; // non-ASCII isn't supported
        shift = kAsciiToKeycode[uc][0];
        key = kAsciiToKeycode[uc][1];
    }
    if (key == 0) return false;
    return keyboardTap(key, shift ? KEYBOARD_MODIFIER_LEFTSHIFT : 0, holdMs);
}

bool HidController::type(const std::string_view text, const uint32_t charDelayMs) const {
    if (!started_) return false;
    Lock l(mutex_);
    for (const char c: text) {
        if (!typeChar(c)) return false;
        delayMs(charDelayMs);
    }
    return true;
}

// ---- Mouse ----
bool HidController::mouseMove(int dx, int dy, int8_t wheel, int8_t pan) const {
    if (!started_) return false;
    Lock l(mutex_);
    while (dx != 0 || dy != 0 || wheel != 0 || pan != 0) {
        const int sx = std::clamp(dx, -127, 127);
        const int sy = std::clamp(dy, -127, 127);
        if (!sendMouse(mouseButtons_, sx, sy, wheel, pan)) return false;
        dx -= sx;
        dy -= sy;
        wheel = 0;
        pan = 0;
    }
    return true;
}

bool HidController::mouseScroll(int dx, int dy) const {
    if (!started_) return false;
    Lock l(mutex_);
    while (dx != 0 || dy != 0) {
        const int sx = std::clamp(dx, -127, 127);
        const int sy = std::clamp(dy, -127, 127);
        if (!sendMouse(mouseButtons_, 0, 0, sy, sx)) return false;
        dx -= sx;
        dy -= sy;
    }
    return true;
}

bool HidController::mousePress(const uint8_t buttons) {
    if (!started_) return false;
    Lock l(mutex_);
    mouseButtons_ |= buttons;
    return sendMouse(mouseButtons_, 0, 0, 0, 0);
}

bool HidController::mouseRelease(const uint8_t buttons) {
    if (!started_) return false;
    Lock l(mutex_);
    mouseButtons_ &= ~buttons;
    return sendMouse(mouseButtons_, 0, 0, 0, 0);
}

bool HidController::mouseClick(const uint8_t button, const uint32_t holdMs) {
    if (!started_) return false;
    Lock l(mutex_);
    if (!mousePress(button)) return false;
    delayMs(holdMs);
    return mouseRelease(button);
}

// ---- Media keys (Consumer Control) ----
bool HidController::mediaPress(const uint16_t usage) const {
    if (!started_) return false;
    Lock l(mutex_);
    return sendConsumer(usage);
}

bool HidController::mediaRelease() const {
    if (!started_) return false;
    Lock l(mutex_);
    return sendConsumer(0);
}

bool HidController::mediaKey(const uint16_t usage, const uint32_t holdMs) const {
    if (!started_) return false;
    Lock l(mutex_);
    if (!sendConsumer(usage)) return false;
    delayMs(holdMs);
    return sendConsumer(0);
}
