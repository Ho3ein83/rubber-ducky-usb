#!/usr/bin/env python3
"""
Connects to the ESP32's WebSocket and prints live firmware logs.

Usage:
    python3 log_viewer.py [--host 192.168.4.1] [--port 80] [--path /ws]
"""

import argparse
import asyncio
import sys
from datetime import datetime

import websockets

async def stream_logs(uri: str):
    print(f"Connecting to {uri} ...")
    async with websockets.connect(uri) as ws:
        print("Connected. Streaming logs (Ctrl+C to stop).\n")
        async for message in ws:
            if message.startswith("LOG:"):
                ts = datetime.now().strftime("%H:%M:%S")
                print(f"[{ts}] {message[4:]}")
            # non-LOG messages (command acks, etc.) are ignored here

def main():
    parser = argparse.ArgumentParser(description="Stream ESP32 firmware logs over WiFi.")
    parser.add_argument("--host", default="192.168.4.1")
    parser.add_argument("--port", type=int, default=80)
    parser.add_argument("--path", default="/ws")
    args = parser.parse_args()

    uri = f"ws://{args.host}:{args.port}{args.path}"
    try:
        asyncio.run(stream_logs(uri))
    except KeyboardInterrupt:
        print("\nStopped.")
    except OSError as e:
        sys.exit(f"could not connect: {e}\n(check you're joined to the device's WiFi)")

if __name__ == "__main__":
    main()