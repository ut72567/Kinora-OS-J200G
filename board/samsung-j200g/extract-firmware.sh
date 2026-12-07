#!/bin/sh
# User-run proprietary Broadcom Wi-Fi/BT firmware extractor.
# Kinora-OS never ships Samsung/Broadcom firmware binaries in git.
# Usage: ./extract-firmware.sh <path-to-mounted-stock-system> <output-dir> [efs-dir]
set -eu

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <stock_system_mount> <out_firmware_dir> [efs_mount]" >&2
    exit 1
fi

SYS_DIR="$1"
OUT_DIR="$2"
EFS_DIR="${3:-}"

mkdir -p "$OUT_DIR/brcm" "$OUT_DIR/samsung-wifi"

copy_if_exists() {
    src="$1"
    dst="$2"
    if [ -f "$src" ]; then
        cp -v "$src" "$dst"
    fi
}

echo "[*] Searching $SYS_DIR/etc/wifi and vendor firmware..."
for dir in "$SYS_DIR/etc/wifi" "$SYS_DIR/vendor/firmware" "$SYS_DIR/etc/firmware"; do
    [ -d "$dir" ] || continue
    for f in "$dir"/*; do
        [ -f "$f" ] || continue
        base="$(basename "$f")"
        case "$base" in
            *bcmdhd*|*bcm4343*|*nvram*|*.hcd)
                copy_if_exists "$f" "$OUT_DIR/samsung-wifi/$base"
                ;;
        esac
    done
done

# Map standard bcmdhd names to mainline brcmfmac conventions when present
for fw in "$OUT_DIR/samsung-wifi"/bcmdhd_sta.bin "$OUT_DIR/samsung-wifi"/fw_bcmdhd.bin; do
    if [ -f "$fw" ] && [ ! -f "$OUT_DIR/brcm/brcmfmac43430-sdio.bin" ]; then
        cp -v "$fw" "$OUT_DIR/brcm/brcmfmac43430-sdio.bin"
    fi
done

for nv in "$OUT_DIR/samsung-wifi"/nvram_net.txt*; do
    if [ -f "$nv" ] && [ ! -f "$OUT_DIR/brcm/brcmfmac43430-sdio.txt" ]; then
        cp -v "$nv" "$OUT_DIR/brcm/brcmfmac43430-sdio.txt"
    fi
done

if [ -n "$EFS_DIR" ] && [ -f "$EFS_DIR/wifi/.mac.info" ]; then
    cp -v "$EFS_DIR/wifi/.mac.info" "$OUT_DIR/samsung-wifi/mac.info"
fi

echo "[+] Firmware extraction complete under $OUT_DIR"
echo "    Note: Do not commit extracted proprietary files to Git."
