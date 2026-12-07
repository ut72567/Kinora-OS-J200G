#!/usr/bin/env bash
# package-release.sh — Assemble reproducible, checksummed Kinora-OS J200G release artifacts.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${1:-v0.1.0}"
OUT_DIR="$ROOT_DIR/out/release-$VERSION"

cd "$ROOT_DIR"
rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR/shots"

echo "[*] Building and verifying native + ARMv7 static binaries..."
make host-test MAKE_JOBS=2
make qemu-test MAKE_JOBS=2

echo "[*] Generating 10 QEMU-rendered UI preview PNGs..."
qemu-arm-static out/target-armv7/bin/kinora-shell --smoke-script "$OUT_DIR/shots"
python3 tests/ppm_to_png.py "$OUT_DIR/shots"
rm -f "$OUT_DIR/shots"/*.ppm

echo "[*] Packaging UI preview screenshots..."
tar -czf "$OUT_DIR/kinora-os-j200g-${VERSION}-ui-previews.tar.gz" -C "$OUT_DIR/shots" .
rm -rf "$OUT_DIR/shots"

echo "[*] Packaging static ARMv7 binaries..."
tar -czf "$OUT_DIR/kinora-os-j200g-${VERSION}-armv7-static.tar.gz" -C out/target-armv7/bin \
    kinora-powerd kinora-netd kinora-shell test_kinora

echo "[*] Packaging Alpine rootfs overlay, board, boot & kernel prep configs..."
tar -czf "$OUT_DIR/kinora-os-j200g-${VERSION}-rootfs-overlay.tar.gz" \
    board/samsung-j200g \
    boot/initramfs \
    boot/mkbootimg \
    kernel/GATE_CHECKLIST.md \
    kernel/CONVERGENCE_RESEARCH.md \
    kernel/configs \
    kernel/dts \
    kernel/scripts \
    rootfs/alpine-armv7 \
    rootfs/overlay \
    scripts

echo "[*] Building initramfs skeleton archive..."
./scripts/build-initramfs.sh "$OUT_DIR/tmp-initramfs" >/dev/null
mv "$OUT_DIR/tmp-initramfs/initramfs.cpio.gz" "$OUT_DIR/kinora-os-j200g-${VERSION}-initramfs-skeleton.cpio.gz"
rm -rf "$OUT_DIR/tmp-initramfs"

(
    cd "$OUT_DIR"
    sha256sum kinora-os-j200g-* > SHA256SUMS.txt
)

echo "[+] Release artifacts packaged under $OUT_DIR:"
ls -lh "$OUT_DIR"
cat "$OUT_DIR/SHA256SUMS.txt"
