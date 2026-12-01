#pragma once

// --- Debug --- //
#define DISABLE_USB_HID 0 // Disable USB HID for debugging. By setting it to 1, JTAG/Serial work again but USB HID gets disabled

// --- Wi-Fi --- //
#define AP_SSID "CHANGE_ME"
#define AP_PASS "CHANGE_ME_TOO"

// --- HID --- //
#define HID_MANUFACTURER "Espressif"
#define HID_PRODUCT "USB Controller"
#define HID_SERIAL "000001"
#define HID_INTERFACE_NAME "Wireless HID"
#define HID_BCD_DEVICE_VERSION 0x0101
#define HID_PRODUCT_ID 0x4002
#define HID_VENDOR_ID 0x303A // Espressif VID, fine for testing

// --- WebSocket --- //
#define WS_STACK_SIZE 8192 // Stack size of the HTTP server task
#define WS_MAX_MESSAGE_SIZE 1024 // Larger incoming messages close the connection
#define WS_MAX_CLIENTS 4 // Simultaneous sockets (must fit LWIP's socket limit)
#define WS_PATH "/ws"
#define WS_PORT 80

// --- OTA --- //
#define OTA_ENABLED 1 // Set 1 to enable, 0 to disable OTA
#define OTA_TOKEN "32_CHARACTER_TOKEN_IN_HEX" // Used for OTA updater authorization, better to change it if OTA is enabled
#define OTA_PATH "/ota" // OTA path for firmware
#define OTA_WWW_PATH "/ota/www" // OTA path for updating web interface

// --- Partition --- //
#define WWW_PARTITION_LABEL "www" // Must match partitions.csv
#define WWW_VFS_MOUNT_POINT "/www" // Must match partitions.csv