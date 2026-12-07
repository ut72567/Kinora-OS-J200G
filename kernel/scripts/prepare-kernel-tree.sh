#!/usr/bin/env bash
# prepare-kernel-tree.sh — Fetch and configure Stage A (3.10.x) or Stage B (6.x + uniLoader)
# kernel trees into gitignored kernel/src/ on an internet-connected build host.
# Does NOT compile automatically unless --build is passed; never flashes anything.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TRACK="${1:-}"
SRC_BASE="$ROOT_DIR/kernel/src"

usage() {
    echo "Usage: $0 <stage-a-310 | stage-b-6x>" >&2
    exit 1
}

[ -n "$TRACK" ] || usage
mkdir -p "$SRC_BASE"

case "$TRACK" in
    stage-a-310)
        DEST="$SRC_BASE/linux-exynos3475-3.10"
        REPO="https://github.com/Exynos3475/android_kernel_samsung_exynos3475.git"
        FRAG="$ROOT_DIR/kernel/configs/exynos3475_kinora_310_fragment.config"
        ;;
    stage-b-6x)
        DEST="$SRC_BASE/linux-exynos3475-6x"
        REPO="https://github.com/ivoszbg/linux.git"
        FRAG="$ROOT_DIR/kernel/configs/exynos3475_kinora_6x_fragment.config"
        ;;
    *)
        usage
        ;;
esac

if [ ! -d "$DEST/.git" ]; then
    echo "[*] Cloning $REPO -> $DEST (depth=1)"
    git clone --depth=1 "$REPO" "$DEST"
else
    echo "[*] Existing kernel tree found at $DEST"
fi

if [ "$TRACK" = "stage-b-6x" ] && [ ! -d "$ROOT_DIR/boot/uniloader/src/.git" ]; then
    mkdir -p "$ROOT_DIR/boot/uniloader"
    echo "[*] Cloning ivoszbg/uniLoader -> boot/uniloader/src"
    git clone --depth=1 https://github.com/ivoszbg/uniLoader.git "$ROOT_DIR/boot/uniloader/src"
fi

echo "[+] Kernel source prepared at $DEST"
echo "    Apply fragment after defconfig via: $DEST/scripts/kconfig/merge_config.sh .config $FRAG"
