#!/usr/bin/env python
"""Generate a 320x176 RGB ICON0.PNG using only Python's standard library."""

from __future__ import print_function

import math
import struct
import sys
import zlib


def png_chunk(tag, data):
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def build_icon(path):
    width, height = 320, 176
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            nx = (x - 160.0) / 160.0
            ny = (y - 88.0) / 88.0
            vignette = max(0.0, 1.0 - (nx * nx * 0.65 + ny * ny * 0.85))
            noise = math.sin(x * 0.173 + y * 0.071) * math.sin(y * 0.239 - x * 0.043)
            r = int((5.0 + 12.0 * vignette) + noise * 3.0)
            g = int((14.0 + 25.0 * vignette) + noise * 5.0)
            b = int((20.0 + 31.0 * vignette) + noise * 5.0)

            # Diagonal amber hazard band along the bottom.
            if y > 154 + int((x % 37) * 0.25) and ((x + y) // 11) % 3 != 0:
                r, g, b = 138, 91, 28

            # Octagonal police-style medallion emblem.
            dx, dy = abs(x - 76), abs(y - 88)
            oct_d = max(dx, dy) + min(dx, dy) * 0.42
            if oct_d < 57.0 and oct_d > 50.0:
                r, g, b = 176, 139, 67
            elif oct_d < 48.0:
                shade = int(28 * (1.0 - oct_d / 48.0))
                r, g, b = 22 + shade, 48 + shade, 56 + shade
            if oct_d < 13.0:
                r, g, b = 178, 138, 62
            # Cross cut inside the medallion core.
            if (abs(x - 76) < 4 and abs(y - 88) < 20) or (abs(y - 88) < 4 and abs(x - 76) < 20):
                r, g, b = 228, 201, 132

            # Stylized angular 'N' monogram to the right of the emblem.
            in_left_bar = 142 <= x <= 154 and 50 <= y <= 134
            in_right_bar = 204 <= x <= 216 and 50 <= y <= 134
            t = (y - 50.0) / 84.0
            diag_center = 150.0 + t * 64.0
            in_diag = abs(x - diag_center) <= 6.5 and 46 <= y <= 138
            if in_left_bar or in_right_bar or in_diag:
                r, g, b = 204, 221, 214
            # Small crimson accent slash across the monogram base.
            if abs(y - (138 - (x - 136) * 0.32)) < 2.4 and 136 <= x <= 224:
                r, g, b = 188, 48, 38

            raw.extend((max(0, min(255, r)), max(0, min(255, g)), max(0, min(255, b))))

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    data = b"\x89PNG\r\n\x1a\n"
    data += png_chunk(b"IHDR", ihdr)
    data += png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    data += png_chunk(b"IEND", b"")
    with open(path, "wb") as fp:
        fp.write(data)


if __name__ == "__main__":
    target = sys.argv[1] if len(sys.argv) > 1 else "ICON0.PNG"
    build_icon(target)
    print("Generated " + target + " (320x176)")
