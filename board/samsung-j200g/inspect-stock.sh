#!/bin/sh
# Non-destructive stock hardware inspection script for SM-J200G.
# Intended to be run READ-ONLY via `adb shell` on stock Android or TWRP
# by the developer before any Phase 0 kernel experiment.
set -eu

OUT_DIR="${1:-/sdcard/kinora-j200g-inspect}"
mkdir -p "$OUT_DIR"

echo "[*] Inspecting device identity..."
{
    echo "=== getprop model/board/hardware ==="
    getprop ro.product.model 2>/dev/null || true
    getprop ro.product.device 2>/dev/null || true
    getprop ro.product.board 2>/dev/null || true
    getprop ro.hardware 2>/dev/null || true
    getprop ro.bootloader 2>/dev/null || true
    echo "=== /proc/cpuinfo ==="
    cat /proc/cpuinfo 2>/dev/null || true
    echo "=== /proc/cmdline ==="
    cat /proc/cmdline 2>/dev/null || true
    echo "=== /proc/meminfo ==="
    cat /proc/meminfo 2>/dev/null || true
} > "$OUT_DIR/01-identity-mem-cmdline.txt"

echo "[*] Inspecting storage partitions (read-only)..."
{
    echo "=== /proc/partitions ==="
    cat /proc/partitions 2>/dev/null || true
    echo "=== by-name symlinks ==="
    ls -la /dev/block/platform/13540000.dwmmc0/by-name/ 2>/dev/null || true
} > "$OUT_DIR/02-partitions.txt"

echo "[*] Inspecting display, touch, power, Wi-Fi, audio..."
{
    echo "=== LCD panel ==="
    cat /sys/class/lcd/panel/lcd_type 2>/dev/null || true
    ls -la /sys/devices/14800000.dsim/backlight/panel/ 2>/dev/null || true
    cat /sys/devices/14800000.dsim/backlight/panel/max_brightness 2>/dev/null || true
    echo "=== Input devices ==="
    cat /proc/bus/input/devices 2>/dev/null || true
    echo "=== Power supplies ==="
    for ps in /sys/class/power_supply/*; do
        [ -d "$ps" ] || continue
        echo "--- $ps ---"
        for k in type status capacity voltage_now current_now temp health; do
            [ -r "$ps/$k" ] && echo "$k=$(cat "$ps/$k" 2>/dev/null || true)"
        done
    done
    echo "=== Audio cards ==="
    cat /proc/asound/cards 2>/dev/null || true
    echo "=== Wi-Fi firmware listing ==="
    ls -la /system/etc/wifi/ /etc/wifi/ /efs/wifi/ 2>/dev/null || true
} > "$OUT_DIR/03-subsystems.txt"

echo "[*] Saving dmesg..."
dmesg > "$OUT_DIR/04-dmesg.txt" 2>/dev/null || true

echo "[+] Read-only hardware report saved to: $OUT_DIR"
