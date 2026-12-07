#!/usr/bin/env python3
"""
kinora_mkbootimg.py — Samsung Exynos 3475 (SM-J200G) Android boot.img v0 packer & inspector.

Implements legacy Android boot.img v0 layout with verified SM-J200G defaults:
  pagesize = 2048
  base     = 0x10000000
  kernel   = base + 0x00008000 (0x10008000)
  ramdisk  = base + 0x01000000 (0x11000000)
  second   = base + 0x00f00000 (0x10f00000)
  tags     = base + 0x00000100 (0x10000100)
  trailer  = b"SEANDROIDENFORCE" (16 bytes)
"""

import argparse
import hashlib
import os
import struct
import sys

BOOT_MAGIC = b"ANDROID!"
HEADER_FMT = "<8s10I16s512s32s1024s"
HEADER_SIZE = struct.calcsize(HEADER_FMT)
SEANDROID_MAGIC = b"SEANDROIDENFORCE"


def pad_to_page(data: bytes, pagesize: int) -> bytes:
    if not data:
        return b""
    rem = len(data) % pagesize
    if rem == 0:
        return data
    return data + (b"\x00" * (pagesize - rem))


def compute_boot_id(kernel: bytes, ramdisk: bytes, second: bytes, dt: bytes) -> bytes:
    h = hashlib.sha1()
    for blob in (kernel, ramdisk, second, dt):
        h.update(blob)
        h.update(struct.pack("<I", len(blob)))
    return h.digest().ljust(32, b"\x00")


def pack_bootimg(
    kernel_path: str,
    ramdisk_path: str,
    output_path: str,
    dt_path: str = "",
    second_path: str = "",
    cmdline: str = "",
    board: str = "j2elte",
    pagesize: int = 2048,
    base: int = 0x10000000,
    kernel_offset: int = 0x00008000,
    ramdisk_offset: int = 0x01000000,
    second_offset: int = 0x00F00000,
    tags_offset: int = 0x00000100,
    seandroid: bool = True,
) -> int:
    with open(kernel_path, "rb") as f:
        kernel = f.read()
    with open(ramdisk_path, "rb") as f:
        ramdisk = f.read()
    second = b""
    if second_path:
        with open(second_path, "rb") as f:
            second = f.read()
    dt = b""
    if dt_path:
        with open(dt_path, "rb") as f:
            dt = f.read()

    if len(cmdline.encode("ascii", errors="strict")) >= 512:
        raise ValueError("cmdline exceeds 511 ASCII bytes for boot.img v0")
    if len(board.encode("ascii", errors="strict")) >= 16:
        raise ValueError("board name exceeds 15 ASCII bytes")

    kernel_addr = base + kernel_offset
    ramdisk_addr = base + ramdisk_offset
    second_addr = base + second_offset
    tags_addr = base + tags_offset

    boot_id = compute_boot_id(kernel, ramdisk, second, dt)
    header = struct.pack(
        HEADER_FMT,
        BOOT_MAGIC,
        len(kernel),
        kernel_addr,
        len(ramdisk),
        ramdisk_addr,
        len(second),
        second_addr,
        tags_addr,
        pagesize,
        len(dt),
        0,
        board.encode("ascii").ljust(16, b"\x00"),
        cmdline.encode("ascii").ljust(512, b"\x00"),
        boot_id,
        b"\x00" * 1024,
    )

    out_dir = os.path.dirname(os.path.abspath(output_path))
    os.makedirs(out_dir, exist_ok=True)
    with open(output_path, "wb") as out:
        out.write(pad_to_page(header, pagesize))
        out.write(pad_to_page(kernel, pagesize))
        out.write(pad_to_page(ramdisk, pagesize))
        if second:
            out.write(pad_to_page(second, pagesize))
        if dt:
            out.write(pad_to_page(dt, pagesize))
        if seandroid:
            out.write(SEANDROID_MAGIC)

    return os.path.getsize(output_path)


def inspect_bootimg(path: str) -> dict:
    with open(path, "rb") as f:
        data = f.read()

    if len(data) < HEADER_SIZE:
        raise ValueError(f"File too small ({len(data)} bytes) for boot.img header")

    fields = struct.unpack(HEADER_FMT, data[:HEADER_SIZE])
    magic = fields[0]
    if magic != BOOT_MAGIC:
        raise ValueError(f"Invalid boot magic: {magic!r}")

    info = {
        "kernel_size": fields[1],
        "kernel_addr": hex(fields[2]),
        "ramdisk_size": fields[3],
        "ramdisk_addr": hex(fields[4]),
        "second_size": fields[5],
        "second_addr": hex(fields[6]),
        "tags_addr": hex(fields[7]),
        "pagesize": fields[8],
        "dt_size": fields[9],
        "board": fields[11].split(b"\x00", 1)[0].decode("ascii", errors="replace"),
        "cmdline": fields[12].split(b"\x00", 1)[0].decode("ascii", errors="replace"),
        "seandroid_trailer": data.endswith(SEANDROID_MAGIC),
        "total_bytes": len(data),
    }
    return info


def main() -> int:
    parser = argparse.ArgumentParser(description="Kinora-OS Samsung boot.img v0 tool")
    parser.add_argument("--inspect", metavar="IMG", help="Inspect an existing boot.img")
    parser.add_argument("--kernel", help="Path to zImage or uniLoader stub")
    parser.add_argument("--ramdisk", help="Path to compressed initramfs cpio")
    parser.add_argument("--dt", default="", help="Optional path to dt.img")
    parser.add_argument("--second", default="", help="Optional second stage binary")
    parser.add_argument("--cmdline", default="", help="Kernel command line")
    parser.add_argument("--board", default="j2elte", help="Board name (max 15 chars)")
    parser.add_argument("--pagesize", type=lambda x: int(x, 0), default=2048)
    parser.add_argument("--base", type=lambda x: int(x, 0), default=0x10000000)
    parser.add_argument("--kernel_offset", type=lambda x: int(x, 0), default=0x00008000)
    parser.add_argument("--ramdisk_offset", type=lambda x: int(x, 0), default=0x01000000)
    parser.add_argument("--second_offset", type=lambda x: int(x, 0), default=0x00F00000)
    parser.add_argument("--tags_offset", type=lambda x: int(x, 0), default=0x00000100)
    parser.add_argument("--no-seandroid", action="store_true", help="Omit SEANDROIDENFORCE trailer")
    parser.add_argument("-o", "--output", help="Output boot.img path")

    args = parser.parse_args()

    if args.inspect:
        info = inspect_bootimg(args.inspect)
        for k, v in info.items():
            print(f"{k}: {v}")
        return 0

    if not args.kernel or not args.ramdisk or not args.output:
        parser.error("--kernel, --ramdisk, and -o/--output are required unless --inspect is used")

    size = pack_bootimg(
        kernel_path=args.kernel,
        ramdisk_path=args.ramdisk,
        output_path=args.output,
        dt_path=args.dt,
        second_path=args.second,
        cmdline=args.cmdline,
        board=args.board,
        pagesize=args.pagesize,
        base=args.base,
        kernel_offset=args.kernel_offset,
        ramdisk_offset=args.ramdisk_offset,
        second_offset=args.second_offset,
        tags_offset=args.tags_offset,
        seandroid=not args.no_seandroid,
    )
    print(f"[+] Packed {args.output} ({size} bytes, SEANDROIDENFORCE={not args.no_seandroid})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
