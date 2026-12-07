#!/usr/bin/env python3
"""Convert binary P6 PPM images to standard 24-bit RGB PNG using Python stdlib only."""

import os
import struct
import sys
import zlib


def png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def ppm_to_png(ppm_path: str, png_path: str) -> None:
    with open(ppm_path, "rb") as f:
        magic = f.readline().strip()
        if magic != b"P6":
            raise ValueError(f"{ppm_path}: unsupported magic {magic!r}")
        line = f.readline().strip()
        while line.startswith(b"#"):
            line = f.readline().strip()
        w, h = map(int, line.split())
        maxv = int(f.readline().strip())
        if maxv != 255:
            raise ValueError(f"{ppm_path}: unsupported maxval {maxv}")
        rgb = f.read()
    expected = w * h * 3
    if len(rgb) != expected:
        raise ValueError(f"{ppm_path}: expected {expected} RGB bytes, got {len(rgb)}")

    stride = w * 3
    raw = b"".join(b"\x00" + rgb[y * stride : (y + 1) * stride] for y in range(h))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    idat = zlib.compress(raw, level=6)
    png = b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", idat) + png_chunk(b"IEND", b"")

    with open(png_path, "wb") as out:
        out.write(png)


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: ppm_to_png.py <dir_or_ppm_files...>", file=sys.stderr)
        return 1
    targets = []
    for arg in sys.argv[1:]:
        if os.path.isdir(arg):
            for name in sorted(os.listdir(arg)):
                if name.endswith(".ppm"):
                    targets.append(os.path.join(arg, name))
        else:
            targets.append(arg)
    for p in targets:
        out = os.path.splitext(p)[0] + ".png"
        ppm_to_png(p, out)
        print(f"[PNG] {out} ({os.path.getsize(out)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
