#!/usr/bin/env bash
# verify-env.sh — Non-destructive host & toolchain audit for Kinora-OS J200G
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT_DIR/board/samsung-j200g/board.conf"

echo "=== Kinora-OS J200G Build Environment Check ==="
echo "Board: $BOARD_MODEL ($BOARD_CODENAME / $BOARD_SOC)"
echo "Host OS: $(uname -srm)"

check_tool() {
    local tool="$1"
    local required="${2:-optional}"
    if command -v "$tool" >/dev/null 2>&1; then
        printf "  [OK]      %-28s -> %s\n" "$tool" "$(command -v "$tool")"
        return 0
    else
        printf "  [%-7s] %-28s -> not found\n" "$required" "$tool"
        [ "$required" = "REQ" ] && return 1 || return 0
    fi
}

FAIL=0
check_tool gcc REQ || FAIL=1
check_tool make REQ || FAIL=1
check_tool python3 REQ || FAIL=1
check_tool git REQ || FAIL=1
check_tool cpio REQ || FAIL=1
check_tool gzip REQ || FAIL=1
check_tool arm-linux-gnueabihf-gcc OPT
check_tool arm-linux-musleabihf-gcc OPT
check_tool qemu-arm-static OPT
check_tool dtc OPT
check_tool mkfs.ext4 OPT
check_tool gh OPT

echo ""
echo "=== Memory & Disk Headroom ==="
free -h || true
df -h "$ROOT_DIR" || true

AVAIL_KB="$(awk '/MemAvailable:/ {print $2}' /proc/meminfo 2>/dev/null || echo 0)"
if [ "$AVAIL_KB" -gt 0 ] && [ "$AVAIL_KB" -lt 1500000 ]; then
    echo "[WARN] MemAvailable < 1.5 GiB; enforce MAKE_JOBS=2 to prevent host OOM."
fi

exit "$FAIL"
