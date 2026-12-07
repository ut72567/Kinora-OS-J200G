#!/usr/bin/env python3
"""Packaging integrity tests for kinora_mkbootimg, initramfs, and rootfs overlay."""

import os
import shutil
import subprocess
import sys
import tempfile

ROOT_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT_DIR, "boot", "mkbootimg"))

import kinora_mkbootimg as mk  # noqa: E402


def test_bootimg_packing() -> None:
    with tempfile.TemporaryDirectory() as d:
        k = os.path.join(d, "zImage")
        r = os.path.join(d, "ramdisk.cpio.gz")
        dt = os.path.join(d, "dt.img")
        out = os.path.join(d, "boot.img")

        with open(k, "wb") as f:
            f.write(b"K" * 10000)
        with open(r, "wb") as f:
            f.write(b"R" * 2500)
        with open(dt, "wb") as f:
            f.write(b"D" * 4096)

        sz = mk.pack_bootimg(k, r, out, dt_path=dt, cmdline="console=tty0", board="j2elte")
        # 2048 header + 10240 kernel + 4096 ramdisk + 4096 dt + 16 SEANDROIDENFORCE = 20496
        assert sz == 20496, f"unexpected boot.img size: {sz}"
        info = mk.inspect_bootimg(out)
        assert info["pagesize"] == 2048
        assert info["kernel_addr"] == "0x10008000"
        assert info["ramdisk_addr"] == "0x11000000"
        assert info["tags_addr"] == "0x10000100"
        assert info["dt_size"] == 4096
        assert info["seandroid_trailer"] is True
        assert info["board"] == "j2elte"

        # Negative tests: oversized cmdline & invalid magic
        try:
            mk.pack_bootimg(k, r, out, cmdline="x" * 512)
            raise AssertionError("expected ValueError for oversized cmdline")
        except ValueError:
            pass

        bad = os.path.join(d, "bad.img")
        with open(bad, "wb") as f:
            f.write(b"NOTBOOT!" + b"\x00" * 2048)
        try:
            mk.inspect_bootimg(bad)
            raise AssertionError("expected ValueError for invalid magic")
        except ValueError:
            pass

    print("[PASS] test_bootimg_packing")


def test_initramfs_and_rootfs_overlay() -> None:
    with tempfile.TemporaryDirectory() as d:
        fake_bb = os.path.join(d, "busybox")
        with open(fake_bb, "wb") as f:
            f.write(b"\x7fELFdummy-busybox")
        os.chmod(fake_bb, 0o755)

        out_dir = os.path.join(d, "out")
        subprocess.check_call(
            [os.path.join(ROOT_DIR, "scripts", "build-initramfs.sh"), out_dir, fake_bb],
            stdout=subprocess.DEVNULL,
        )
        cpio_gz = os.path.join(out_dir, "initramfs.cpio.gz")
        assert os.path.isfile(cpio_gz)

        toc = subprocess.check_output(
            f"gzip -dc '{cpio_gz}' | cpio -itv 2>/dev/null", shell=True, text=True
        )
        for required in ("init", "bin/busybox", "bin/sh", "bin/switch_root", "bin/mount", "newroot"):
            assert required in toc, f"missing {required} in initramfs TOC"

        subprocess.check_call(
            [os.path.join(ROOT_DIR, "scripts", "build-rootfs-alpine.sh"), out_dir, "--ext4", "16"],
            stdout=subprocess.DEVNULL,
        )
        rootfs = os.path.join(out_dir, "rootfs")
        ext4_img = os.path.join(out_dir, "kinora-rootfs.ext4")
        assert os.path.isfile(ext4_img) and os.path.getsize(ext4_img) == 16 * 1024 * 1024
        e2fsck_bin = shutil.which("e2fsck") or "/sbin/e2fsck"
        subprocess.check_call([e2fsck_bin, "-fn", ext4_img], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        assert os.path.islink(os.path.join(rootfs, "etc/runlevels/boot/kinora-zram"))
        for svc in ("kinora-powerd", "kinora-netd", "kinora-shell"):
            assert os.path.islink(os.path.join(rootfs, f"etc/runlevels/default/{svc}"))
        assert os.path.isfile(os.path.join(rootfs, "etc/sysctl.d/90-kinora-mobile.conf"))
        assert os.path.isfile(os.path.join(rootfs, "etc/udev/rules.d/80-kinora-input.rules"))

        # Validate DTS reference syntax using dtc
        dtb = os.path.join(d, "j2lte.dtb")
        subprocess.check_call(
            ["dtc", "-I", "dts", "-O", "dtb", "-o", dtb,
             os.path.join(ROOT_DIR, "kernel/dts/exynos3475-j2lte-kinora.dtsi")],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        assert os.path.getsize(dtb) > 0

    print("[PASS] test_initramfs_and_rootfs_overlay")


def main() -> int:
    test_bootimg_packing()
    test_initramfs_and_rootfs_overlay()
    print("All packaging integrity tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
