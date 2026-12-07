#!/usr/bin/env bash
# build-initramfs.sh — Assemble a minimal Kinora-OS initramfs cpio.gz archive.
# Accepts optional prebuilt static busybox binary; always embeds boot/initramfs/init.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR_RAW="${1:-$ROOT_DIR/out}"
mkdir -p "$OUT_DIR_RAW"
OUT_DIR="$(cd "$OUT_DIR_RAW" && pwd)"
STAGE_DIR="$OUT_DIR/initramfs-root"
BUSYBOX_BIN="${2:-}"

rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"/{bin,sbin,etc,proc,sys,dev,run,tmp,newroot,usr/bin,usr/sbin}

cp "$ROOT_DIR/boot/initramfs/init" "$STAGE_DIR/init"
chmod 0755 "$STAGE_DIR/init"

if [ -n "$BUSYBOX_BIN" ] && [ -f "$BUSYBOX_BIN" ]; then
    cp "$BUSYBOX_BIN" "$STAGE_DIR/bin/busybox"
    chmod 0755 "$STAGE_DIR/bin/busybox"
    for cmd in sh mount umount switch_root mkdir sleep cat ls tr ip ifconfig; do
        ln -sf busybox "$STAGE_DIR/bin/$cmd"
    done
    echo "[+] Embedded static busybox from $BUSYBOX_BIN"
else
    echo "[!] No busybox binary supplied; generated initramfs skeleton for CI/packaging tests."
fi

mkdir -p "$OUT_DIR"
(
    cd "$STAGE_DIR"
    find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "$OUT_DIR/initramfs.cpio.gz"
)

echo "[+] Built $OUT_DIR/initramfs.cpio.gz ($(stat -c%s "$OUT_DIR/initramfs.cpio.gz") bytes)"
