#!/usr/bin/env python3
"""
Uploads firmware.bin to the ESP32-S3 ducky over Wi-Fi via OtaUpdater's /ota endpoint.

Usage:
    python3 ota_upload.py [path/to/firmware.bin] [--host 192.168.4.1] [--port 80]
"""

import argparse
import os
import re
import sys
import time
import urllib.request
import urllib.error

DEFAULT_FIRMWARE_PATH = ".pio/build/esp32-s3-devkitm-1/firmware.bin"
DEFAULT_WWW_PATH = ".pio/build/esp32-s3-devkitm-1/www.bin"
DEFAULT_HOST = "192.168.4.1"
DEFAULT_PORT = 80
DEFAULT_OTA_PATH = "/ota"
WWW_OTA_PATH = "/ota/www"

TOKEN_RE = re.compile(r'#define\s+OTA_TOKEN\s+"([^"]+)"')


def read_token(config_path: str) -> str:
    if not os.path.isfile(config_path):
        sys.exit(f"error: {config_path} not found")
    with open(config_path, "r", encoding="utf-8") as f:
        content = f.read()
    match = TOKEN_RE.search(content)
    if not match:
        sys.exit(f'error: could not find #define OTA_TOKEN "..." in {config_path}')
    token = match.group(1)
    if not token or token in ("32_CHARACTER_TOKEN_IN_HEX", ""):
        sys.exit("error: OTA_TOKEN in config.h still looks like a placeholder. Set you token in 'OTA_TOKEN' definition inside 'config.h' file.")
    return token


class ProgressReader:
    """Wraps a file object so reads are reported as upload progress."""

    def __init__(self, path: str):
        self._file = open(path, "rb")
        self.total = os.fstat(self._file.fileno()).st_size
        self.sent = 0
        self._start = time.monotonic()
        self._last_draw = 0.0

    def __len__(self):
        # urllib uses this (via Content-Length) to know the body size
        return self.total

    def read(self, size=-1):
        chunk = self._file.read(size)
        self.sent += len(chunk)
        self._draw()
        return chunk

    def _draw(self):
        now = time.monotonic()
        if chunk_done := (self.sent >= self.total):
            pass
        elif now - self._last_draw < 0.1:
            return  # throttle redraws to ~10/sec
        self._last_draw = now

        pct = (self.sent / self.total * 100) if self.total else 100
        elapsed = max(now - self._start, 0.001)
        rate_kb = (self.sent / 1024) / elapsed
        bar_width = 30
        filled = int(bar_width * self.sent / self.total) if self.total else bar_width
        bar = "#" * filled + "-" * (bar_width - filled)

        sys.stdout.write(
            f"\r[{bar}] {pct:5.1f}%  "
            f"{self.sent // 1024:>6} / {self.total // 1024} KB  "
            f"{rate_kb:6.1f} KB/s"
        )
        sys.stdout.flush()
        if self.sent >= self.total:
            sys.stdout.write("\n")

    def close(self):
        self._file.close()


def upload(firmware_path: str, host: str, port: int, ota_path: str, token: str, is_www: bool):
    if not os.path.isfile(firmware_path):
        sys.exit(f"error: firmware not found at {firmware_path}")

    url = f"http://{host}:{port}{ota_path}"
    print(f"[{"WWW" if is_www else "APP"}] Uploading {firmware_path} -> {url}")

    reader = ProgressReader(firmware_path)
    if reader.total == 0:
        sys.exit("error: firmware file is empty")

    req = urllib.request.Request(
        url,
        data=reader,
        method="POST",
        headers={
            "Authorization": f"Bearer {token}",
            "Content-Type": "application/octet-stream",
            "Content-Length": str(reader.total),
        },
    )

    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            body = resp.read().decode("utf-8", errors="replace")
            print(f"Device response ({resp.status}): {body}")
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", errors="replace")
        sys.exit(f"upload rejected: HTTP {e.code} - {body}")
    except urllib.error.URLError as e:
        sys.exit(f"upload failed: {e.reason}\n"
                 f"(check you're joined to the device's WiFi and the IP/port are correct)")
    finally:
        reader.close()

    print("Done. The device should reboot into the new firmware shortly.")


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    parser = argparse.ArgumentParser(description="Upload firmware to the ESP32-S3 ducky over WiFi OTA.")
    parser.add_argument("firmware", nargs="?", default=None, help=f"path to firmware.bin (default: {DEFAULT_FIRMWARE_PATH})")
    parser.add_argument("--www", help=f"upload www image instead of the firmware", action="store_true")
    parser.add_argument("--host", default=DEFAULT_HOST, help=f"device IP (default: {DEFAULT_HOST})")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help=f"device port (default: {DEFAULT_PORT})")
    parser.add_argument("--path", default=None, help=f"OTA endpoint path")
    parser.add_argument("--config", default=os.path.join(script_dir, "src/config.h"), help="path to config.h containing OTA_TOKEN (default: ./config.h)")
    args = parser.parse_args()

    if args.firmware is None:
        args.firmware = os.path.join(script_dir, DEFAULT_WWW_PATH if args.www else DEFAULT_FIRMWARE_PATH)

    if args.path is None:
        args.path = WWW_OTA_PATH if args.www else DEFAULT_OTA_PATH

    token = read_token(args.config)
    upload(args.firmware, args.host, args.port, args.path, token, args.www)


if __name__ == "__main__":
    main()