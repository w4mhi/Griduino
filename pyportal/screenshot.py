#!/usr/bin/env python3
"""Save pictures of the PyPortal's screen (needs pyserial and Pillow).

  python3 screenshot.py /dev/cu.usbmodem101 home.png
  python3 screenshot.py /dev/cu.usbmodem101 home.png "tap 160 215" settings.png

Every name that ends in .png saves a picture. Anything else is sent to Griduino as a command.
"""
import sys
import time
import serial
from PIL import Image

port = serial.Serial(sys.argv[1], 115200, timeout=0.2)
for item in sys.argv[2:]:
    if not item.endswith(".png"):
        port.write(item.encode() + b"\n")
        time.sleep(1.5)
        continue
    port.reset_input_buffer()
    port.write(b"screenshot\n")
    data, header, start = b"", b"SCREENSHOT 320 240\n", time.time()
    while time.time() - start < 10:
        data += port.read(65536)
        at = data.find(header)
        if at >= 0 and len(data) >= at + len(header) + 320 * 240 * 2:
            break
    else:
        sys.exit(f"no picture received for {item}")
    raw = data[at + len(header):][:320 * 240 * 2]
    picture = Image.new("RGB", (320, 240))
    pixels = [raw[i] | raw[i + 1] << 8 for i in range(0, len(raw), 2)]
    picture.putdata([((p >> 11) * 255 // 31, (p >> 5 & 63) * 255 // 63, (p & 31) * 255 // 31) for p in pixels])
    picture.save(item)
    print("saved", item)
