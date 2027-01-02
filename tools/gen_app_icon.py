#!/usr/bin/env python3
"""Generates the HorrorTok launcher icons (PNG) with pure Python.

No Pillow needed: pixels are computed directly and encoded as PNG with
zlib/struct. Design: near-black rounded-square background, a white play
triangle with cyan/magenta chromatic offsets (TikTok-style), generated at
every Android mipmap density into platform/android/res/mipmap-*/.

Run from the repo root: python3 tools/gen_app_icon.py
"""
from __future__ import annotations

import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "platform" / "android" / "res"
SIZES = {  # density -> launcher icon size in px
    "mipmap-mdpi": 48,
    "mipmap-hdpi": 72,
    "mipmap-xhdpi": 96,
    "mipmap-xxhdpi": 144,
    "mipmap-xxxhdpi": 192,
}

BG = (18, 16, 22)          # app background, matches the shell screen
BG_EDGE = (43, 45, 92)     # violet tint toward the corners
CYAN = (37, 244, 238)
MAGENTA = (254, 44, 85)
WHITE = (255, 255, 255)


def blend(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def inside_triangle(x, y, cx, cy, r):
    """Play triangle pointing right, centred at (cx, cy) with radius r."""
    left = cx - r * 0.62
    top = cy - r
    bot = cy + r
    right = cx + r * 0.92
    if x < left or x > right:
        return False
    half = (right - left) * 0.5
    span = r * (1.0 - (x - left) / (2.0 * half)) if half else 0.0
    return top + (r - span) <= y <= bot - (r - span)


def pixel(x, y, size):
    u = x / size
    v = y / size
    # soft diagonal gradient background
    t = min(1.0, max(0.0, (u + v) * 0.5))
    color = blend(BG, BG_EDGE, t * 0.55)
    cx, cy, r = size * 0.5, size * 0.5, size * 0.30
    # chromatic shadows first (cyan left-down, magenta right-up), then white.
    if inside_triangle(x - size * 0.035, y + size * 0.02, cx, cy, r):
        color = CYAN
    if inside_triangle(x + size * 0.035, y - size * 0.02, cx, cy, r):
        color = MAGENTA
    if inside_triangle(x, y, cx, cy, r):
        color = WHITE
    return color


def png_bytes(size):
    raw = bytearray()
    for y in range(size):
        raw.append(0)  # filter: none
        for x in range(size):
            raw.extend(pixel(x, y, size))
            raw.append(255)
    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)  # 8-bit RGBA
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def main():
    for density, size in SIZES.items():
        out = OUT_DIR / density / "ic_launcher.png"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(png_bytes(size))
        print(f"{out.relative_to(ROOT)}: {size}x{size}, {out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
