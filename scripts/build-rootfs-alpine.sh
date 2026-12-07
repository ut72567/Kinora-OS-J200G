#!/usr/bin/env bash
# build-rootfs-alpine.sh — Assemble Kinora-OS Alpine armv7 rootfs tree or ext4 image.
# Requires either a pre-downloaded Alpine armv7 minirootfs tarball or network access
# (e.g., in GitHub Actions CI). Also overlays Kinora-OS binaries, OpenRC services, and configs.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT_DIR/board/samsung-j200g/board.conf"

OUT_DIR_RAW="${1:-$ROOT_DIR/out}"
mkdir -p "$OUT_DIR_RAW"
OUT_DIR="$(cd "$OUT_DIR_RAW" && pwd)"
ALPINE_TAR="${2:-}"
ROOTFS_DIR="$OUT_DIR/rootfs"
BIN_DIR="$OUT_DIR/target-armv7/bin"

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
    echo "[*] Installing cross-compiled armv7 Kinora binaries..."
    mkdir -p "$ROOTFS_DIR/usr/bin"
    cp -a "$BIN_DIR/." "$ROOTFS_DIR/usr/bin/"
    chmod 0755 "$ROOTFS_DIR/usr/bin/"*
fi

# Enable OpenRC runlevels via symlinks (works offline without chroot)
mkdir -p "$ROOTFS_DIR/etc/runlevels/sysinit" "$ROOTFS_DIR/etc/runlevels/boot" "$ROOTFS_DIR/etc/runlevels/default"
for svc in kinora-zram; do
    [ -f "$ROOTFS_DIR/etc/init.d/$svc" ] && ln -sf "/etc/init.d/$svc" "$ROOTFS_DIR/etc/runlevels/boot/$svc"
done
for svc in kinora-powerd kinora-netd kinora-shell; do
    [ -f "$ROOTFS_DIR/etc/init.d/$svc" ] && ln -sf "/etc/init.d/$svc" "$ROOTFS_DIR/etc/runlevels/default/$svc"
done

echo "[+] Rootfs assembled at $ROOTFS_DIR"
