# ESP32 DuckyUSB

<img src="images/photo_1_2026-12-01_14-04-45.jpg" alt="Final Product" />

A WiFi-controlled USB HID injection device ("rubber ducky") built on a bare **ESP32-S3**, with a custom PCB, a 3D-printed case, and a React web interface for live control.

Unlike a traditional rubber ducky that runs a fixed script from storage, this device exposes keyboard, mouse, media-key and pre-built payload actions over a **WebSocket**, controlled from a **web UI served directly by the device itself**. You connect to its WiFi access point, open a browser, and drive the target computer in real time — or trigger one-shot payloads.

> ⚠️ **For authorized security testing, red-teaming, and educational use only.** This device emulates a USB keyboard/mouse and can execute arbitrary keystrokes on any computer it's plugged into. Only use it on systems you own or have explicit written permission to test. The author and contributors are not responsible for misuse.

---

## Table of Contents

- [How It Works](#how-it-works)
- [Hardware](#hardware)
- [Features](#features)
- [Project Structure](#project-structure)
- [Getting Started](#getting-started)
  - [Prerequisites](#prerequisites)
  - [Configuration](#configuration)
  - [Building & Flashing (first time, over USB)](#building--flashing-first-time-over-usb)
  - [Building the Web UI](#building-the-web-ui)
- [Using the Device](#using-the-device)
- [Adding Custom Payloads](#adding-custom-payloads)
- [Scripts Reference](#scripts-reference)
- [OTA Updates](#ota-updates)
- [Components & Partitions](#components--partitions)
- [SDK Config](#sdkconfig-notes)
- [Screenshots](#web-ui-screenshots)
- [License](#license)

---

## How It Works

1. On boot, the ESP32-S3 starts a **WiFi access point** (SSID/password set in `config.h`).
2. It initializes **USB HID** (TinyUSB) and enumerates to the host computer it's physically plugged into, as a standard keyboard + mouse. Unless `DISABLE_USB_HID` is set, no drivers are needed on the target — it just looks like a USB input device.
3. It starts an HTTP server on port 80 that serves:
   - The **web control UI** (static files, from a dedicated LittleFS partition).
   - A **WebSocket endpoint** (`/ws`) that accepts JSON commands and streams firmware logs back.
4. You connect your phone/laptop to the device's WiFi AP, open `http://192.168.4.1/` in a browser, and the web UI connects to the WebSocket.
5. Commands sent over the WebSocket (keystrokes, text to type, mouse movement/clicks, media keys, or a payload index) are queued and executed by a dedicated HID worker task, which then drives the USB HID interface on the target machine.
6. Optionally, firmware and the web UI itself can be updated **over WiFi (OTA)** instead of needing to unplug the device and reflash over USB.

```
[Target PC] <--USB HID-- [ESP32-S3 Ducky] <--WiFi (AP)-- [Your phone/laptop]
                                |                                |
                        Serves web UI  <----- WebSocket (/ws) ---+
                        from LittleFS         JSON commands
```

## Hardware

![Final PCB](images/photo_5_2026-12-01_14-04-45.jpg)

- **MCU:** Bare ESP32-S3 (no devkit) on a custom PCB
- **Case:** 3D-printed enclosure

|                           |                                              |                                                |
|---------------------------|----------------------------------------------|:-----------------------------------------------|
| PCB (KiCAD)               | `hardware/pcb/` *(schematics and PCB)*       | <img src="images/urd_PCB.png" alt="PCB" />     |
| 3D-printed case (STL/CAD) | `hardware/case/` *(CAD and STL files)*       | <img src="images/case_3d.png" alt="3D case" /> |

![Back View](images/photo_2_2026-12-01_14-04-45.jpg)
![Schematic](images/urd_schematic.png)

## Features

- Live keyboard input: single keys, modifier combinations (`Ctrl+Alt+T` style), and arbitrary text typing
- Live mouse control: relative movement, scroll, left/right/middle click, press/release
- Media key support (volume, play/pause, etc.)
- A library of pre-built **payloads** (one-shot automated sequences) triggerable by index
- Live firmware log streaming over WebSocket
- OTA firmware **and** web UI updates over WiFi, with bearer-token authorization
- Debug mode that disables USB HID so JTAG/serial remain available

## Project Structure

```
.
├── src/                    # Firmware source (PlatformIO/ESP-IDF, C++)
│   ├── main.cpp            # Entry point: WiFi AP, HID, WebSocket, OTA, static server
│   ├── config.h            # User configuration (WiFi, HID identity, OTA, ports)
│   ├── payloads.h           # Payload definitions — edit this to add your own
│   └── engine/              # HidController, WebSocketServer, WifiAccessPoint, etc.
├── data/                   # Built web UI, flashed to the "www" LittleFS partition
├── web-app/                # React + TypeScript source for the web control UI
├── hardware/               # PCB + 3D case files (placeholder)
├── docs/                   # Images / diagrams (placeholder)
├── build_and_deploy.py        # Build firmware + upload over USB
├── build_and_deploy_partition.py # Build www partition image + upload over USB
├── ota_upload.py               # Upload firmware or www image over WiFi (OTA)
├── wifi_monitor.py             # Stream live firmware logs over WebSocket
├── partitions.csv
└── platformio.ini
```

## Getting Started

### Prerequisites

- [PlatformIO](https://platformio.org/) (CLI or IDE extension) — this project targets `esp32-s3-devkitm-1`
- Python 3 with `websockets` installed (`pip install websockets`) for `wifi_monitor.py`
- Node.js + npm, if you want to modify the web UI
- The `mkspiffs` PlatformIO tool, for building the www partition image (see [Scripts Reference](#scripts-reference))

### Configuration

All device configuration lives in [`src/config.h`](src/config.h). Before your first build, at minimum change:

```c
#define AP_SSID "CHANGE_ME"
#define AP_PASS "CHANGE_ME_TOO"     // do not ship/deploy with a default password
...
#define OTA_TOKEN "32_CHARACTER_TOKEN_IN_HEX"  // generate a real random token (if you intend to use OTA), e.g.:
                                                 // openssl rand -hex 16
```

Other relevant options:

| Option | Purpose |
|---|---|
| `DISABLE_USB_HID` | Set to `1` to disable USB HID during development, which frees up JTAG/serial for debugging (enabling HID normally takes over those lines). Set back to `0` for normal use. |
| `HID_MANUFACTURER` / `HID_PRODUCT` / `HID_SERIAL` / `HID_VENDOR_ID` / `HID_PRODUCT_ID` | USB HID device identity as it appears to the host OS. The default VID is Espressif's, which is fine for personal/test builds but not for commercial redistribution. |
| `WS_PORT` / `WS_PATH` | Where the WebSocket (and web UI) is served — defaults to `ws://<device-ip>/ws` on port 80. |
| `OTA_ENABLED` | Enables the `/ota` and `/ota/www` HTTP endpoints for wireless updates. |
| `WWW_PARTITION_LABEL` / `WWW_VFS_MOUNT_POINT` | Must match the `www` entry in `partitions.csv`. |

### Building & Flashing (first time, over USB)

The device has no OTA capability until a first firmware is flashed over USB.

1. Open the project in PlatformIO and connect the ESP32-S3 over USB.
2. Edit `build_and_deploy.py` and set `PIO_PATH` to your local `pio` executable (usually `~/.platformio/penv/bin/pio`).
3. Flash the firmware:
   ```bash
   pio run --target upload
   ```
   (or use `pio run` + your preferred upload method — the helper scripts here are for OTA, not initial USB flashing of the app image itself.)
4. Flash the web UI partition — see [Building the Web UI](#building-the-web-ui) below.

### Building the Web UI

> **Note:** the firmware is already shipped with a compiled web UI and you don't need to recompile it unless you want to make any changes to it, otherwise you can skip this section.

The web UI (`web-app/`) is a separate React + TypeScript project built with Vite.

```bash
cd web-app
npm install
npm run build
```

This produces `web-app/dist/`. Copy its contents into the top-level `data/` directory (which is what gets packed into the `www` LittleFS partition):

```bash
cp -r web-app/dist/* ../data/
```

Then build and upload the `www` partition image:

- **Over USB** (first time, or if OTA isn't set up yet): use `build_and_deploy_partition.py` (see below).
- **Over WiFi**, once the device is running and OTA is enabled: use `ota_upload.py --www` (see [OTA Updates](#ota-updates)).

> You don't need to edit anything in `web-app/` to add payloads — the payload list is fetched live over the WebSocket from the firmware, so the UI always reflects whatever is currently flashed.

## Using the Device

1. Power the ESP32-S3 Ducky and plug its USB connector into the target computer (this is the HID link — the device will enumerate as a keyboard/mouse).
2. On your phone or laptop, join the WiFi network named by `AP_SSID` in `config.h`, using `AP_PASS`.
3. Open `http://192.168.4.1/` in a browser. The web UI loads and connects to the device's WebSocket automatically.
4. From the UI you can:
   - Send individual keystrokes or key combinations
   - Type arbitrary text
   - Control the mouse (move, scroll, click, press/release)
   - Send media keys
   - Trigger a payload by selecting it from the list (populated live from the firmware)
   - Watch live firmware logs

## Adding Custom Payloads

Payloads are defined in [`src/payloads.h`](src/payloads.h) as C++ functions using the `HidController` API (`type()`, `eval()` for shortcuts/keys, etc.).

To add a new payload:

1. Write a function following the existing pattern, e.g.:
   ```cpp
   inline void payload_my_custom_thing(HidController& hid) {
   #if !DISABLE_USB_HID
       qr_linux_terminal(hid);
       (void) hid.type("echo custom payload");
       vTaskDelay(10);
       (void) hid.eval("Enter");
   #endif
   }
   ```
2. Add it to both arrays, keeping the indices in the same order:
   ```cpp
   inline PayloadFn payloads[] = {
       ...,
       payload_my_custom_thing,
   };

   inline std::string payloadsName[] = {
       ...,
       "My Custom Thing",
   };
   ```
3. Rebuild and reflash the **firmware** (not the www partition — the payload list is sent to the UI live over the WebSocket, so there's nothing to change in `web-app/`):
   ```bash
   python3 build_and_deploy.py            # over USB
   # or, once OTA is set up:
   pio run && python3 ota_upload.py       # over WiFi
   ```

> Always wrap HID calls in `#if !DISABLE_USB_HID` as in the existing payloads, so builds with HID disabled for debugging still compile.
>
> Be deliberate with destructive payloads (shutdown/reboot/fork-bomb examples are included) — they execute immediately when triggered, with no confirmation step on the device side.

## Scripts Reference

All scripts live at the project root and are run with Python 3.

| Script | What it does |
|---|---|
| **`build_and_deploy.py`** | Builds the firmware with PlatformIO, then uploads it via `ota_upload.py`. Set `PIO_PATH` at the top of the file to your local `pio` binary first. Use `python3 build_and_deploy.py [--host IP] [--port PORT]` to pass through OTA connection args. |
| **`build_and_deploy_partition.py`** | Builds the `www` partition image from the `data/` directory using `mkspiffs`, then uploads it via `ota_upload.py --www`. Set `PIO_PATH` and `PIO_MKSPIFFS_PATH` at the top of the file first (see in-file instructions for locating `mkspiffs`). The block size, page size, and partition size constants must match `partitions.csv` — update `WWW_PARTITION_SIZE` if you resize the `www` partition. |
| **`ota_upload.py`** | Uploads a firmware or www image to the device over WiFi via the `/ota` or `/ota/www` HTTP endpoint, authenticated with `OTA_TOKEN`. Reads the token directly out of `src/config.h` (fails if it still looks like the placeholder). Run standalone with `python3 ota_upload.py [firmware.bin] [--www] [--host IP] [--port PORT] [--config path/to/config.h]`. |
| **`wifi_monitor.py`** | Connects to the device's WebSocket and prints live firmware log lines (anything the firmware logs with `ESP_LOG*`) with timestamps. Run with `python3 wifi_monitor.py [--host IP] [--port PORT] [--path /ws]`. Requires `pip install websockets`. |

## OTA Updates

OTA is gated by `OTA_ENABLED` in `config.h` and authorized with `OTA_TOKEN` (sent as `Authorization: Bearer <token>`).

- `POST /ota` — uploads new **firmware**. The device verifies and reboots into it; on next boot it must mark itself valid (handled automatically in `main.cpp`) or it will be considered a failed update.
- `POST /ota/www` — uploads a new **www image** (the LittleFS partition backing the web UI), without touching the firmware.

Typical OTA workflow once the device is already running your initial USB-flashed firmware:

```bash
# Firmware update
pio run
python3 ota_upload.py --host 192.168.4.1

# Web UI update
cd web-app && npm run build && cd ..
cp -r web-app/dist/* data/
python3 build_and_deploy_partition.py --host 192.168.4.1
```

**Security note:** anyone on the device's WiFi network with the correct `OTA_TOKEN` can push new firmware. Use a strong, random token (`openssl rand -hex 16`) and don't commit a real token to version control.

## Components & Partitions

Managed ESP-IDF components (resolved via `src/idf_component.yml`, pinned in `dependencies.lock`):

| Component | Version | Used for |
|---|---|---|
| `espressif/esp_tinyusb` | `^1.7.0` | USB HID (keyboard + mouse) stack |
| `joltwallet/littlefs` | `^1.14.8` | Filesystem backing the `www` partition (serves the web UI) |
| `espressif/cjson` | `^1.7.19` | Parsing JSON commands received over the WebSocket |

Partition layout is defined in [`partitions.csv`](partitions.csv); the `www` partition's size and offset must stay in sync with `WWW_PARTITION_SIZE` in `build_and_deploy_partition.py` and `WWW_PARTITION_LABEL`/`WWW_VFS_MOUNT_POINT` in `config.h`.

## `sdkconfig` Notes

`sdkconfig.esp32-s3-devkitm-1` is auto-generated (don't hand-edit it — see [Configuration](#configuration) above). Comparing it against stock ESP-IDF/PlatformIO defaults, these are the settings that were deliberately changed and matter if you're regenerating this file from scratch (e.g. via `pio run -t menuconfig`) or auditing a fresh board bring-up:

| Setting                                                                                          | Why it's changed                                                                                                                                                                                                                                                                                                                                                                         |
|--------------------------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `CONFIG_ESPTOOLPY_FLASHSIZE_16MB`                                                                | Flash size is set to **16MB** to match the actual flash chip on this custom PCB. **If you're building your own PCB with a different flash chip size, this must match it exactly** — a mismatch here causes boot failures or corrupted partitions, since the partition table and OTA offsets are laid out assuming the full 16MB is present. Having at least 4MB of flash is recommended. |
| `CONFIG_TINYUSB_HID_COUNT=1`                                                                     | Enables exactly one TinyUSB HID interface — this is what lets a single USB interface carry both the keyboard and mouse reports used by `HidController`. Required for USB HID to work at all.                                                                                                                                                                                             |
| `CONFIG_HTTPD_WS_SUPPORT=y`                                                                      | Enables WebSocket support in ESP-IDF's `esp_http_server` component. This is required — without it, `WebSocketServer` (and therefore the entire control protocol and live log streaming) won't compile/function.                                                                                                                                                                          |
| `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`                                                        | Enables app rollback, so a new OTA image that fails to self-validate is automatically rolled back to the last known-good firmware on next boot. This pairs directly with the `OtaUpdater::isPendingVerify()` / `markAppValid()` calls in `main.cpp` — **required for OTA to be safe to use**.                                                                                            |
| (Optional) `CONFIG_BT_ENABLED=y`, `CONFIG_BT_NIMBLE_ENABLED=y`, `CONFIG_BT_NIMBLE_NVS_PERSIST=y` | You only need this if you want to use OTA over Bluetooth. BLE OTA updater is implemented but not used so you can update the code to use BLE for OTA firmware upload instead of WiFi.                                                                                                                                                                                                     |

Everything else in the file reflects ESP-IDF's stock defaults for the `esp32-s3-devkitm-1` target and doesn't need to be reproduced manually — running `pio run -t menuconfig` on a clean checkout and applying only the table above will get you back to an equivalent configuration.

> If you ever want a smaller, more maintainable alternative to committing the full `sdkconfig.esp32-s3-devkitm-1`, generate a minimal diff-only file with `idf.py save-defconfig` (it will capture exactly the rows in the table above) and commit `sdkconfig.defaults` instead — see the `.gitignore` note in the earlier part of this conversation.

## Web UI screenshots
![Screenshot 1](images/screenshot_1.png)
![Screenshot 2](images/screenshot_2.png)

## License

*(placeholder — add a `LICENSE` file; MIT/Apache-2.0 are common choices for the firmware and web app, CERN-OHL or CC-BY-SA are common for the PCB/case hardware files)*
