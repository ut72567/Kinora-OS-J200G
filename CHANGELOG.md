# Changelog — Kinora-OS J200G

All milestones follow strict verification discipline:
`IMPLEMENTED` -> `BUILD SUCCESSFUL` -> `EMULATOR TESTED` -> `HARDWARE TESTED` -> `VERIFIED`.

## [0.1.0-dev] — Foundation, Core Daemons, Renderer-Independent UI & Mobile Shell (`2026-12-07`)

### Added
- **Documentation & Architecture:**
  - Preserved all 10 pre-implementation technical assessment documents under `docs/assessment/`.
  - Recorded `docs/architecture/ADR-0001-kernel-and-ui-architecture.md` locking Alpine `armv7` + OpenRC, `libkinora-ui`, and the 3-stage kernel convergence strategy (`kernel/GATE_CHECKLIST.md`).
  - Added `docs/STATUS_REPORT.md` tracking per-component implementation vs. emulator vs. hardware verification status.
- **Board, Boot & Packaging Infrastructure:**
  - `board/samsung-j200g/board.conf`, read-only `inspect-stock.sh`, and user-run `extract-firmware.sh` (no proprietary blobs committed).
  - `boot/mkbootimg/kinora_mkbootimg.py` (Android `boot.img` v0 packer/inspector with verified Exynos 3475 offsets and `SEANDROIDENFORCE` trailer) and `boot/initramfs/init` (Spreadtrum `SM-J200H` hardware guard, MicroSD/eMMC by-name rootfs probing, USB ECM debug fallback).
  - `kernel/configs/` reference fragments for Mainline `6.x` and Downstream `3.10.x`.
  - `scripts/` (`verify-env.sh`, `build-initramfs.sh`, `build-bootimg.sh`, `build-rootfs-alpine.sh`, `publish-github.sh`) and `.github/workflows/ci.yml`.
- **Alpine `armv7` Overlay & Core System Daemons:**
  - `rootfs/overlay/` (`os-release`, `fstab`, `sysctl.d/90-kinora-mobile.conf`, `udev/rules.d/80-kinora-input.rules`, OpenRC services `kinora-zram`, `kinora-powerd`, `kinora-netd`, `kinora-shell`).
  - `system/common/kinora_sysfs.c` + `system/powerd/kinora-powerd.c` (battery safety telemetry guard, backlight scaling, CPU governor profiles, UNIX control socket).
  - `system/netd/kinora-netd.c` (USB gadget, Wi-Fi, Bluetooth readiness probe).
- **Renderer-Independent UI & Mobile Shell:**
  - `ui/libkinora-ui/` pure-C 2D damage-tracking renderer (`540×960` AMOLED palette, crisp bitmap font, widgets) with `DRM` dumb-buffer, `fbdev` (32bpp/16bpp), `evdev` multi-touch/key, and `headless` PPM backends.
  - `compositor/kinora-shell.c` (status bar, clock hero, `4×2` launcher grid, dock, quick settings + notifications, power menu, app switcher, QWERTY OSK, bottom touch navigation bar).
  - `applications/` native modules: `sysinfo`, `settings`, `files`, `terminal` (real PTY `/bin/sh`), `editor`, `storage`.
- **Verification (`EMULATOR TESTED`):**
  - Native (`aarch64`) and cross-compiled (`arm-linux-gnueabihf-gcc -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -static`) builds pass with `-Wall -Wextra -Werror`.
  - C unit tests (`test_kinora`) and shell/daemon smoke suite (`tests/run-smoke.sh`) pass natively and under `qemu-arm-static`.
