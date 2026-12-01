#!/usr/bin/env python3

import os
import subprocess
import sys

"""
1. First, find PlatformIO executable path, it's usually in your home:
~/.platformio/penv/bin/pio

Copy its path and paste it into PIO_PATH below

===============================================================================

2. Look for any MKSPIFFS package installed by running:
find ~/.platformio/packages -iname "mkspiffs*" -type f

The output looks like:
/home/hossein/.platformio/packages/tool-mkspiffs/mkspiffs_espressif32_arduino
/home/hossein/.platformio/packages/tool-mkspiffs/mkspiffs_espressif8266_arduino
/home/hossein/.platformio/packages/tool-mkspiffs/mkspiffs_espressif32_espidf
/home/hossein/.platformio/packages/tool-mkspiffs@1.200.0/mkspiffs

If MKSPIFFS is not installed, install it with:
~/.platformio/penv/bin/pio pkg install -g -t "platformio/tool-mkspiffs"

Copy the path one:
/home/hossein/.platformio/packages/tool-mkspiffs@1.200.0/mkspiffs

And paste it into PIO_MKSPIFFS_PATH below
"""

PIO_PATH = "/home/hossein/.platformio/penv/bin/pio"
PIO_MKSPIFFS_PATH = "/home/hossein/.platformio/packages/tool-mkspiffs@1.200.0/mkspiffs"

# Block size (match CONFIG_WL_SECTOR_SIZE/flash sector size, 4096 is standard for ESP32)
WWW_BLOCK_SIZE = "4096"

# Page size (SPIFFS’ internal page size, 256 is the ESP-IDF default)
WWW_PAGE_SIZE = "256"

# Must exactly match your www partition’s size from partitions.csv
WWW_PARTITION_SIZE = "0x10E000"

DEFAULT_WWW_PATH = ".pio/build/esp32-s3-devkitm-1/www.bin"

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    ota_script = os.path.join(script_dir, "ota_upload.py")

    if not os.path.isfile(PIO_PATH):
        sys.exit(f"error: pio not found at {PIO_PATH}\n"
                 f"(check your PlatformIO install path)")
    if not os.path.isfile(ota_script):
        sys.exit(f"error: ota_upload.py not found next to this script ({ota_script})")

    print("=== Building www image ===")
    build = subprocess.run([PIO_MKSPIFFS_PATH, "-c", "data", "-b", WWW_BLOCK_SIZE, "-p", WWW_PAGE_SIZE, "-s", WWW_PARTITION_SIZE, os.path.join(script_dir, DEFAULT_WWW_PATH)], cwd=script_dir)
    if build.returncode != 0:
        sys.exit(f"\nBuild failed (exit code {build.returncode}). Not uploading.")

    print("\n=== Build succeeded, starting partition update ===")
    extra_args = sys.argv[1:]  # pass through any --host/--port/etc. the user gave
    upload = subprocess.run([sys.executable, ota_script] + extra_args + ["--www"], cwd=script_dir)
    if upload.returncode != 0:
        sys.exit(f"\nPartition update failed (exit code {upload.returncode}).")

    print("\n=== Done ===")


if __name__ == "__main__":
    main()