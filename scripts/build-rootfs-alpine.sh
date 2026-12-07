#!/usr/bin/env bash
# build-rootfs-alpine.sh — Assemble Kinora-OS Alpine armv7 rootfs tree and optional ext4 image.
# Usage: build-rootfs-alpine.sh [out_dir] [alpine_minirootfs.tar.gz] [--ext4 [size_mb]]
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT_DIR/board/samsung-j200g/board.conf"

OUT_DIR_RAW="${1:-$ROOT_DIR/out}"
mkdir -p "$OUT_DIR_RAW"
OUT_DIR="$(cd "$OUT_DIR_RAW" && pwd)"

ALPINE_TAR=""
MAKE_EXT4=0
EXT4_MB=64

shift || true
while [ "$#" -gt 0 ]; do
    case "$1" in
        --ext4)
            MAKE_EXT4=1
            if [ "${2:-}" != "" ] && printf '%s' "${2:-}" | grep -qE '^[0-9]+$'; then
                EXT4_MB="$2"
                shift
            fi
            ;;
        *)
            if [ -z "$ALPINE_TAR" ]; then
                ALPINE_TAR="$1"
            fi
            ;;
    esac
    shift || true
done

ROOTFS_DIR="$OUT_DIR/rootfs"
if [ -d "$OUT_DIR/target-alpine-armv7/bin" ]; then
    BIN_DIR="$OUT_DIR/target-alpine-armv7/bin"
else
    BIN_DIR="$OUT_DIR/target-armv7/bin"
fi

rm -rf "$ROOTFS_DIR"
mkdir -p "$ROOTFS_DIR"

if [ -n "$ALPINE_TAR" ] && [ -f "$ALPINE_TAR" ]; then
    echo "[*] Extracting Alpine $ALPINE_ARCH minirootfs: $ALPINE_TAR"
    tar -xzf "$ALPINE_TAR" -C "$ROOTFS_DIR"
else
    echo "[!] No Alpine armv7 minirootfs tarball supplied; building Kinora rootfs overlay skeleton only."
    mkdir -p "$ROOTFS_DIR"/{bin,sbin,etc/init.d,etc/runlevels/boot,etc/runlevels/default,etc/sysctl.d,usr/bin,usr/sbin,var/log,tmp,run,home/kinora}
fi

echo "[*] Applying Kinora-OS rootfs overlay..."
cp -a "$ROOT_DIR/rootfs/overlay/." "$ROOTFS_DIR/"
chmod 0755 "$ROOTFS_DIR"/etc/init.d/* 2>/dev/null || true

if [ -d "$BIN_DIR" ]; then
    echo "[*] Installing Kinora binaries from $BIN_DIR..."
    mkdir -p "$ROOTFS_DIR/usr/bin"
    cp -a "$BIN_DIR/." "$ROOTFS_DIR/usr/bin/"
    chmod 0755 "$ROOTFS_DIR/usr/bin/"*
fi

mkdir -p "$ROOTFS_DIR/etc/runlevels/sysinit" "$ROOTFS_DIR/etc/runlevels/boot" "$ROOTFS_DIR/etc/runlevels/default"
for svc in kinora-zram; do
    [ -f "$ROOTFS_DIR/etc/init.d/$svc" ] && ln -sf "/etc/init.d/$svc" "$ROOTFS_DIR/etc/runlevels/boot/$svc"
done
for svc in kinora-powerd kinora-netd kinora-shell; do
    [ -f "$ROOTFS_DIR/etc/init.d/$svc" ] && ln -sf "/etc/init.d/$svc" "$ROOTFS_DIR/etc/runlevels/default/$svc"
done

echo "[+] Rootfs assembled at $ROOTFS_DIR"

if [ "$MAKE_EXT4" -eq 1 ]; then
    EXT4_IMG="$OUT_DIR/kinora-rootfs.ext4"
    rm -f "$EXT4_IMG"
    truncate -s "${EXT4_MB}M" "$EXT4_IMG"
    mkfs.ext4 -q -F -L KINORA_ROOT -d "$ROOTFS_DIR" "$EXT4_IMG"
    echo "[+] Built ext4 rootfs image at $EXT4_IMG (${EXT4_MB} MiB)"
fi
