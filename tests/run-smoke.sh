#!/usr/bin/env bash
set -euo pipefail

BIN_DIR="${1:?usage: run-smoke.sh <bin_dir> [qemu_runner]}"
RUNNER="${2:-}"

TMP_ROOT="$(mktemp -d /tmp/kinora-smoke-XXXXXX)"
trap 'rm -rf "$TMP_ROOT"' EXIT

mkdir -p \
    "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge" \
    "$TMP_ROOT/sys/devices/14800000.dsim/backlight/panel" \
    "$TMP_ROOT/sys/class/net/usb0" \
    "$TMP_ROOT/sys/class/net/wlan0/phy80211" \
    "$TMP_ROOT/proc" \
    "$TMP_ROOT/run" \
    "$TMP_ROOT/shots"

echo "Battery" > "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge/type"
echo "Discharging" > "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge/status"
echo "64" > "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge/capacity"
echo "3950000" > "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge/voltage_now"
echo "305" > "$TMP_ROOT/sys/class/power_supply/sm5703-fuelgauge/temp"
echo "255" > "$TMP_ROOT/sys/devices/14800000.dsim/backlight/panel/max_brightness"
echo "160" > "$TMP_ROOT/sys/devices/14800000.dsim/backlight/panel/brightness"
echo "up" > "$TMP_ROOT/sys/class/net/usb0/operstate"
echo "dormant" > "$TMP_ROOT/sys/class/net/wlan0/operstate"
printf "MemTotal: 901120 kB\nMemAvailable: 690000 kB\nSwapTotal: 393216 kB\nSwapFree: 390000 kB\n" > "$TMP_ROOT/proc/meminfo"

export KINORA_SYSFS_ROOT="$TMP_ROOT"
export KINORA_RUN_DIR="$TMP_ROOT/run"
export KINORA_FILES_ROOT="$PWD"

echo "[*] Running kinora-powerd --once ${RUNNER:+(via $RUNNER)}..."
$RUNNER "$BIN_DIR/kinora-powerd" --once | grep -q "safety=OK"

echo "[*] Running kinora-netd --once ${RUNNER:+(via $RUNNER)}..."
$RUNNER "$BIN_DIR/kinora-netd" --once | grep -q "usb_gadget_present=1"

echo "[*] Running kinora-shell --smoke-script ${RUNNER:+(via $RUNNER)}..."
$RUNNER "$BIN_DIR/kinora-shell" --smoke-script "$TMP_ROOT/shots"

for shot in 01-home.ppm 02-sysinfo.ppm 03-settings.ppm 04-terminal-osk.ppm 05-quick-settings.ppm \
            06-files.ppm 07-editor.ppm 08-storage.ppm 09-switcher.ppm 10-power-menu.ppm; do
    f="$TMP_ROOT/shots/$shot"
    [ -s "$f" ] || { echo "[FAIL] Missing $f"; exit 1; }
    head -n 2 "$f" | tr '\n' ' ' | grep -q "P6 540 960" || { echo "[FAIL] Bad PPM header in $f"; exit 1; }
done

echo "[PASS] Smoke tests passed (${RUNNER:-native})"
