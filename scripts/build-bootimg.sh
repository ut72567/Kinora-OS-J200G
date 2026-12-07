#!/usr/bin/env bash
# build-bootimg.sh — Package Samsung SM-J200G boot.img with SEANDROIDENFORCE.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT_DIR/board/samsung-j200g/board.conf"

if [ "$#" -lt 3 ]; then
    echo "Usage: $0 <zImage_or_uniLoader> <initramfs.cpio.gz> <out_boot.img> [dt.img] [cmdline]" >&2
    exit 1
fi

KERNEL_BIN="$1"
RAMDISK_BIN="$2"
OUT_IMG="$3"
DT_IMG="${4:-}"
CMDLINE="${5:-console=tty0 kinora.board=j2elte}"

ARGS=(
    --kernel "$KERNEL_BIN"
    --ramdisk "$RAMDISK_BIN"
    --board "$BOARD_CODENAME"
    --cmdline "$CMDLINE"
    --pagesize "$BOOTIMG_PAGE_SIZE"
    --base "$BOOTIMG_BASE"
    --kernel_offset "$BOOTIMG_KERNEL_OFFSET"
    --ramdisk_offset "$BOOTIMG_RAMDISK_OFFSET"
    --second_offset "$BOOTIMG_SECOND_OFFSET"
    --tags_offset "$BOOTIMG_TAGS_OFFSET"
    -o "$OUT_IMG"
)

if [ -n "$DT_IMG" ]; then
    ARGS+=(--dt "$DT_IMG")
fi

python3 "$ROOT_DIR/boot/mkbootimg/kinora_mkbootimg.py" "${ARGS[@]}"
python3 "$ROOT_DIR/boot/mkbootimg/kinora_mkbootimg.py" --inspect "$OUT_IMG"
