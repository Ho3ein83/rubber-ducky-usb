#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <strings.h>

#include "class/hid/hid.h"

namespace keymap {

struct NamedKey   { const char *name; uint8_t  code;  };
struct NamedMod   { const char *name; uint8_t  mask;  };
struct NamedUsage { const char *name; uint16_t usage; };

inline constexpr NamedKey kKeys[] = {
    {"Escape", HID_KEY_ESCAPE}, {"Esc", HID_KEY_ESCAPE},
    {"F1", HID_KEY_F1}, {"F2", HID_KEY_F2},
     {"F3", HID_KEY_F3}, {"F4", HID_KEY_F4},
     {"F5", HID_KEY_F5}, {"F6", HID_KEY_F6},
     {"F7", HID_KEY_F7}, {"F8", HID_KEY_F8},
     {"F9", HID_KEY_F9}, {"F10", HID_KEY_F10},
     {"F11", HID_KEY_F11}, {"F12", HID_KEY_F12},
    {"PrintScreen", HID_KEY_PRINT_SCREEN}, {"Delete", HID_KEY_DELETE},
    {"Backquote", HID_KEY_GRAVE}, {"Backspace", HID_KEY_BACKSPACE},
    {"Digit1", HID_KEY_1},{"Digit2", HID_KEY_2},
    {"Digit3", HID_KEY_3},{"Digit4", HID_KEY_4},
    {"Digit5", HID_KEY_5},{"Digit6", HID_KEY_6},
    {"Digit7", HID_KEY_7},{"Digit8", HID_KEY_8},
    {"Digit9", HID_KEY_9},{"Digit0", HID_KEY_0},
    {"Tab", HID_KEY_TAB}, {"CapsLock", HID_KEY_CAPS_LOCK},
    {"Insert", HID_KEY_INSERT}, {"ContextMenu", HID_KEY_MENU},
    {"Home", HID_KEY_HOME}, {"End", HID_KEY_END},
    {"NumLock", HID_KEY_NUM_LOCK}, {"ArrowLeft", HID_KEY_ARROW_LEFT},
    {"ArrowRight", HID_KEY_ARROW_RIGHT}, {"ArrowDown", HID_KEY_ARROW_DOWN},
    {"ArrowUp", HID_KEY_ARROW_UP}, {"Space", HID_KEY_SPACE},
    {"PageUp", HID_KEY_PAGE_UP}, {"PageDown", HID_KEY_PAGE_DOWN},
    {"Enter", HID_KEY_ENTER}, {"KeypadEnter", HID_KEY_KEYPAD_ENTER} ,
    {"KeyA", HID_KEY_A},{"KeyB", HID_KEY_B},
    {"KeyC", HID_KEY_C},{"KeyD", HID_KEY_D},
    {"KeyE", HID_KEY_E},{"KeyF", HID_KEY_F},
    {"KeyG", HID_KEY_G},{"KeyH", HID_KEY_H},
    {"KeyI", HID_KEY_I},{"KeyJ", HID_KEY_J},
    {"KeyK", HID_KEY_K},{"KeyL", HID_KEY_L},
    {"KeyM", HID_KEY_M},{"KeyN", HID_KEY_N},
    {"KeyN", HID_KEY_N},{"KeyO", HID_KEY_O},
    {"KeyP", HID_KEY_P},{"KeyQ", HID_KEY_Q},
    {"KeyR", HID_KEY_R},{"KeyR", HID_KEY_R},
    {"KeyS", HID_KEY_S},{"KeyT", HID_KEY_T},
    {"KeyU", HID_KEY_U},{"KeyV", HID_KEY_V},
    {"KeyW", HID_KEY_W},{"KeyX", HID_KEY_X},
    {"KeyY", HID_KEY_Y},{"KeyZ", HID_KEY_Z},
};

inline constexpr NamedMod kMods[] = {
    {"Control", KEYBOARD_MODIFIER_LEFTCTRL}, {"Ctrl", KEYBOARD_MODIFIER_LEFTCTRL},
    {"ControlLeft", KEYBOARD_MODIFIER_LEFTCTRL},
    {"ControlRight", KEYBOARD_MODIFIER_RIGHTCTRL},
    {"Shift", KEYBOARD_MODIFIER_LEFTSHIFT}, {"ShiftLeft", KEYBOARD_MODIFIER_LEFTSHIFT},
    {"ShiftRight", KEYBOARD_MODIFIER_RIGHTSHIFT},
    {"Alt", KEYBOARD_MODIFIER_LEFTALT}, {"AltLeft", KEYBOARD_MODIFIER_LEFTALT},
    {"AltRight", KEYBOARD_MODIFIER_RIGHTALT}, {"AltGr", KEYBOARD_MODIFIER_RIGHTALT},
    {"Meta", KEYBOARD_MODIFIER_LEFTGUI}, {"Win", KEYBOARD_MODIFIER_LEFTGUI},
    {"Cmd", KEYBOARD_MODIFIER_LEFTGUI}, {"Super", KEYBOARD_MODIFIER_LEFTGUI},
    {"GUI", KEYBOARD_MODIFIER_LEFTGUI},
    {"MetaLeft", KEYBOARD_MODIFIER_LEFTGUI}, {"OSLeft", KEYBOARD_MODIFIER_LEFTGUI},
    {"MetaRight", KEYBOARD_MODIFIER_RIGHTGUI}, {"OSRight", KEYBOARD_MODIFIER_RIGHTGUI},
};

inline constexpr NamedUsage kMedia[] = {
    {"PlayPause", HID_USAGE_CONSUMER_PLAY_PAUSE}, {"MediaPlayPause", HID_USAGE_CONSUMER_PLAY_PAUSE},
    {"Stop", HID_USAGE_CONSUMER_STOP}, {"MediaStop", HID_USAGE_CONSUMER_STOP},
    {"Next", 0x00B5}, {"MediaTrackNext", 0x00B5},
    {"Previous", 0x00B6}, {"MediaTrackPrevious", 0x00B6},
    {"Mute", HID_USAGE_CONSUMER_MUTE}, {"AudioVolumeMute", HID_USAGE_CONSUMER_MUTE},
    {"VolumeUp", HID_USAGE_CONSUMER_VOLUME_INCREMENT}, {"AudioVolumeUp", HID_USAGE_CONSUMER_VOLUME_INCREMENT},
    {"VolumeDown", HID_USAGE_CONSUMER_VOLUME_DECREMENT}, {"AudioVolumeDown", HID_USAGE_CONSUMER_VOLUME_DECREMENT},
};

// Returns the modifier bitmask for a name, or 0 if it isn't a modifier.
inline uint8_t modifier(const char *name) {
    for (const auto &m : kMods)
        if (strcasecmp(name, m.name) == 0) return m.mask;
    return 0;
}

// Returns the Consumer Control usage for a name, or 0 if unknown.
inline uint16_t mediaUsage(const char *name) {
    for (const auto &m : kMedia)
        if (strcasecmp(name, m.name) == 0) return m.usage;
    return 0;
}

// Returns the HID keycode for a (non-modifier) key name, or 0 if unknown.
inline uint8_t keycode(const char *name) {
    if (!name || !*name) return 0;
    const size_t len = strlen(name);

    // Single characters: "a".."z", "0".."9", " "
    if (len == 1) {
        const char c = name[0];
        if (std::isalpha(static_cast<unsigned char>(c)))
            return HID_KEY_A + (std::tolower(static_cast<unsigned char>(c)) - 'a');
        if (c >= '1' && c <= '9') return HID_KEY_1 + (c - '1');
        if (c == '0') return HID_KEY_0;
        if (c == ' ') return HID_KEY_SPACE;
    }
    // "KeyA" .. "KeyZ" (event.code style)
    if (len == 4 && strncasecmp(name, "Key", 3) == 0 && std::isalpha(static_cast<unsigned char>(name[3])))
        return HID_KEY_A + (std::tolower(static_cast<unsigned char>(name[3])) - 'a');
    // "Digit0" .. "Digit9"
    if (len == 6 && strncasecmp(name, "Digit", 5) == 0 && std::isdigit(static_cast<unsigned char>(name[5])))
        return name[5] == '0' ? HID_KEY_0 : HID_KEY_1 + (name[5] - '1');
    // "Numpad0" .. "Numpad9"
    if (len == 7 && strncasecmp(name, "Numpad", 6) == 0 && std::isdigit(static_cast<unsigned char>(name[6])))
        return name[6] == '0' ? HID_KEY_KEYPAD_0 : HID_KEY_KEYPAD_1 + (name[6] - '1');
    // "F1" .. "F24"
    if ((name[0] == 'F' || name[0] == 'f') && len >= 2) {
        char *end = nullptr;
        const long n = strtol(name + 1, &end, 10);
        if (*end == '\0') {
            if (n >= 1 && n <= 12) return HID_KEY_F1 + (n - 1);
            if (n >= 13 && n <= 24) return HID_KEY_F13 + (n - 13);
        }
    }
    for (const auto &k : kKeys)
        if (strcasecmp(name, k.name) == 0) return k.code;
    return 0;
}

struct Combo {
    uint8_t modifiers = 0;
    uint8_t key = 0;      // 0 = modifiers only
    bool ok = false;
};

// Parses "ctrl+shift+Escape", "Enter", "Win", "alt+F4", ...
inline Combo parseCombo(const std::string &s) {
    Combo out;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t plus = s.find('+', start);
        const std::string tok = s.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        if (tok.empty()) return {};                       // "ctrl++" or trailing '+'
        if (const uint8_t m = modifier(tok.c_str())) {
            out.modifiers |= m;
        } else if (const uint8_t k = keycode(tok.c_str()); k && !out.key) {
            out.key = k;                                  // only one normal key per report
        } else {
            return {};                                    // unknown name or two normal keys
        }
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    out.ok = out.modifiers || out.key;
    return out;
}

} // namespace keymap