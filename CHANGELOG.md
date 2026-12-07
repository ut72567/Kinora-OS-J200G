# Changelog — Kinora-OS J200G

All milestones follow strict verification discipline:
`IMPLEMENTED` -> `BUILD SUCCESSFUL` -> `EMULATOR TESTED` -> `HARDWARE TESTED` -> `VERIFIED`.

## [0.1.0] — Initial Linux Foundation (`2026-12-07`, Pre-Release)

> **Milestone Gate (`DEVELOPMENT_ROADMAP.md`):** `BUILD SUCCESSFUL` in CI & `EMULATOR TESTED` (`qemu-arm-static` + `alpine:3.21` `linux/arm/v7` `musl`). Physical `SM-J200G` device boot and flashing: `NOT TESTED YET`.

### Added
- **Documentation & Architecture:**
  - Preserved all 10 pre-implementation technical assessment documents under `docs/assessment/`.
  - Recorded `docs/architecture/ADR-0001-kernel-and-ui-architecture.md`, `kernel/GATE_CHECKLIST.md`, `kernel/CONVERGENCE_RESEARCH.md`, and `docs/STATUS_REPORT.md`.
- **Kernel & Board Preparation:**
  - `board/samsung-j200g/` (`board.conf`, read-only `inspect-stock.sh`, `extract-firmware.sh`).
  - `kernel/dts/exynos3475-j2lte-kinora.dtsi` (`dtc`-validated reference Stage B overlay), `kernel/configs/` fragments, and `kernel/scripts/prepare-kernel-tree.sh`.
- **Boot, Packaging & CI:**
  - `boot/mkbootimg/kinora_mkbootimg.py`, `boot/initramfs/init`, `scripts/` (`verify-env.sh`, `build-initramfs.sh`, `build-bootimg.sh`, `build-rootfs-alpine.sh` with `--ext4` + `e2fsck`, `publish-github.sh` with `--dry-run`, `Kinora-OS` protection, and git bundle export).
  - `.github/workflows/ci.yml` with host, `qemu-arm-static`, packaging, and `alpine:3.21` (`linux/arm/v7`) `alpine-musl-test` jobs.
- **Userspace, System Daemons & Mobile UI:**
  - `rootfs/overlay/` (`os-release`, `fstab`, `sysctl.d/90-kinora-mobile.conf`, `udev/rules.d/80-kinora-input.rules`, OpenRC services `kinora-zram`, `kinora-powerd`, `kinora-netd`, `kinora-shell`).
  - `system/` (`kinora_sysfs.c`, `kinora-powerd`, `kinora-netd`), `ui/libkinora-ui/`, `compositor/kinora-shell.c`, and 6 native app modules (`sysinfo`, `settings`, `files`, `terminal`, `editor`, `storage`).
- **Automated Tests & Visual Inspection (`EMULATOR TESTED`):**
  - `tests/test_kinora.c`, `tests/run-smoke.sh` (10 screens), `tests/ppm_to_png.py` (visually inspected all 10 `540×960` PNG screens), `tests/test_ipc.py` (live `AF_UNIX` IPC & battery safety gate), `tests/test_packaging.py`, and `tests/check_musl_portability.py`.
  - Fixed header `Back` button clipping, `8 px` Terminal/Editor OSK clear strip, Quick Settings nav-bar highlight, and daemon socket cleanup discovered during inspection and testing.
  - Added `ui/libkinora-ui/src/kinora_drm_uapi.h` fallback header (ARMv7 UAPI ABI parity verified) and `_XOPEN_SOURCE 700` cleanup so `alpine:3.21` (`linux/arm/v7`, `musl 1.2.5`, `gcc 14.2.0`) compiles and passes `alpine-musl-test` and `e2fsck -fn out/kinora-rootfs.ext4` in GitHub Actions CI (run `47926084848`).
