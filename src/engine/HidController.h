#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "tinyusb.h"
#include "tusb.h"

struct HidConfig {
    uint16_t language = 0x0409; // 0x0409 = English (US)
    std::string manufacturer = "Manufacturer";
    std::string product = "Product";
    std::string serial = "000001";
    std::string interfaceName = "Interface Name";
    uint16_t vendorId = 0x303A;
    uint16_t productId = 0x4002;
    uint16_t deviceVersion = 0x0101;
};

class HidController {
public:
    using Config = HidConfig;

    explicit HidController(Config cfg = Config());

    ~HidController();

    HidController(const HidController &) = delete;

    HidController &operator=(const HidController &) = delete;

    // ---- Setup (only effective before begin()) ----
    HidController &setLanguage(uint16_t langId);

    HidController &setManufacturer(std::string s);

    HidController &setProduct(std::string s);

    HidController &setSerial(std::string s);

    HidController &setInterfaceName(std::string s);

    HidController &setVendorId(uint16_t vid);

    HidController &setProductId(uint16_t pid);

    HidController &setDeviceVersion(uint16_t bcd);

    esp_err_t begin(); // installs the TinyUSB driver
    [[nodiscard]] bool isStarted() const { return started_; }

    [[nodiscard]] bool isMounted() const; // true once the host enumerated us

    // ---- Keyboard ----
    bool keyboardPress(uint8_t keycode, uint8_t modifiers = 0) const; // key down, stays held
    bool keyboardRelease() const; // release everything
    bool keyboardTap(uint8_t keycode, uint8_t modifiers = 0, uint32_t holdMs = 10) const;

    bool eval(const char *keys, uint32_t holdMs = 10) const;

    bool typeChar(char c, uint32_t holdMs = 10) const; // US layout ASCII
    bool type(std::string_view text, uint32_t charDelayMs = 10) const;

    // ---- Mouse ----
    bool mouseMove(int dx, int dy, int8_t wheel = 0, int8_t pan = 0) const;
    bool mouseScroll(int dx, int dy) const; // dx = horizontal, dy = vertical

    bool mousePress(uint8_t buttons); // MOUSE_BUTTON_LEFT etc.
    bool mouseRelease(uint8_t buttons = 0xFF);

    bool mouseClick(uint8_t button = MOUSE_BUTTON_LEFT, uint32_t holdMs = 20);

    // ---- Media keys ----
    // usage: HID_USAGE_CONSUMER_PLAY_PAUSE, _MUTE, _VOLUME_INCREMENT, ...
    bool mediaPress(uint16_t usage) const; // key down, stays held
    bool mediaRelease() const;
    bool mediaKey(uint16_t usage, uint32_t holdMs = 10) const; // press + release

private:
    bool canConfigure(const char *what) const;

    static bool waitReady(uint32_t timeoutMs = 200);

    static bool sendKeyboard(uint8_t modifiers, uint8_t keycode);

    static bool sendMouse(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel, int8_t pan);

    static bool sendConsumer(uint16_t usage);

    Config cfg_;
    bool started_ = false;
    SemaphoreHandle_t mutex_ = nullptr;
    uint8_t mouseButtons_ = 0;

    // These must stay alive and unchanged after begin(): TinyUSB keeps the pointers.
    char langId_[2] = {0x09, 0x04};
    std::array<const char *, 5> strings_{};
    tusb_desc_device_t deviceDesc_{};
};
