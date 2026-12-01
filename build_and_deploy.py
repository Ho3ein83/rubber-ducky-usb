#!/usr/bin/env python3

import os
import subprocess
import sys

"""
1. First, find PlatformIO executable path, it's usually in your home:
~/.platformio/penv/bin/pio

Copy its path and paste it into PIO_PATH below
"""

PIO_PATH = "/home/hossein/.platformio/penv/bin/pio"

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    ota_script = os.path.join(script_dir, "ota_upload.py")

    if not os.path.isfile(PIO_PATH):
        sys.exit(f"error: pio not found at {PIO_PATH}\n"
                 f"(check your PlatformIO install path)")
    if not os.path.isfile(ota_script):
        sys.exit(f"error: ota_upload.py not found next to this script ({ota_script})")

    print("=== Building firmware ===")
    build = subprocess.run([PIO_PATH, "run"], cwd=script_dir)
    if build.returncode != 0:
        sys.exit(f"\nBuild failed (exit code {build.returncode}). Not uploading.")

    print("\n=== Build succeeded, starting OTA upload ===")
    extra_args = sys.argv[1:]  # pass through any --host/--port/etc. the user gave
    upload = subprocess.run([sys.executable, ota_script] + extra_args, cwd=script_dir)
    if upload.returncode != 0:
        sys.exit(f"\nOTA upload failed (exit code {upload.returncode}).")

    print("\n=== Done ===")


if __name__ == "__main__":
    main()