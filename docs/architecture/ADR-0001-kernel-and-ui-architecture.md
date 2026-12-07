# ADR-0001: Foundational Kernel Strategy, Userspace Base, and Renderer-Independent UI Architecture

- **Status:** `APPROVED` (Architecture Approved in Principle; Hardware Verification Pending)
- **Date:** 2026-12-07
- **Target Device:** Samsung Galaxy J2 (`SM-J200G` / `SM-J200G/DS`, `j2elte` / `j2lte`, `Exynos 3475`)
- **Supersedes:** Pre-decision open options in [LINUX_ARCHITECTURE.md](../assessment/LINUX_ARCHITECTURE.md) and [GRAPHICS_ASSESSMENT.md](../assessment/GRAPHICS_ASSESSMENT.md)

---

## 1. Context

The Samsung Galaxy J2 (`SM-J200G`) runs on an `Exynos 3475` SoC (4× ARMv7-A Cortex-A7 @ 1.3 GHz, Mali-T720 MP1, 1 GB LPDDR3 RAM, 8 GB eMMC, `540×960` Super AMOLED `SDC_410002`, Zinitix `bt532` touch, `SM5703` charger/fuelgauge/MFD, `S2MPU03` PMIC, Broadcom `BCM4343x` Wi-Fi/BT).

The core architectural tension is:
1. **Mainline Linux 6.x** (`ivoszbg/exynos3475` + `uniLoader`) provides modern Linux ABIs (`musl`/`glibc`, `eudev`, `seatd`, `DRM/KMS`, `Wayland`, `Mesa Panfrost`, `cgroups v2`, `zram lz4`), **but** Exynos 3475 is not upstream in `git.kernel.org`, USB is broken (`N`), native DECON/DSI panel power control is incomplete (`P`), and `SM5703`/`S2MPU03` battery charging/PMIC drivers are missing or removed upstream.
2. **Downstream Samsung 3.10.x** has working display DPMS/backlight, `SM5703` charging safety, USB gadget, `bcmdhd` Wi-Fi, BT, and audio, **but** is a 2013 EOL kernel incompatible with `systemd`, modern `wlroots`/`Panfrost`, `cgroups v2`, and modern `glibc`.

---

## 2. Decisions

### 2.1 Userspace Foundation: Alpine Linux `armv7` + OpenRC + `zram`
- **Target ABI:** `ARMv7-A` hard-float (`armv7`, **not** Alpine `armhf` which targets ARMv6), `musl` libc.
- **Init & Service Manager:** `OpenRC` + BusyBox (`< 5 MB` RSS overhead; works cleanly on both 3.10.x and 6.x).
- **Device & Seat Management:** `eudev` (minimal ruleset) + `seatd` (for DRM/Wayland) with clean fallback to direct `/dev/input/event*` + `/dev/fb0` access when running on `fbdev`.
- **Memory Management:** `zram` (`384–512 MB`, `lz4` on 6.x or `lzo` fallback on 3.10.x), `vm.swappiness=100`, `vm.page-cluster=0`, and `earlyoom` protecting `kinora-shell`.

### 2.2 Renderer-Independent, Software-First 2D UI (`libkinora-ui`)
- All Kinora-OS UI (`kinora-shell` + core apps) is built on a **pure-C, zero-bloat, renderer-independent 2D UI library (`libkinora-ui`)** using:
  - **Software-First 2D Rendering:** `540×960` 32-bit XRGB/ARGB framebuffer (`~1.98 MB` per frame) with **dirty-rectangle damage tracking**, event-driven redraws (`0%` idle CPU), and zero real-time blur or heavy particle effects.
  - **Pluggable Display/Input Backends (`kinora_backend_t`):**
    1. `drm` / `wayland` backend (Primary for Mainline 6.x: `simpledrm` or `exynos-drm` + `libinput`/`evdev`).
    2. `fbdev` backend (Fallback/Oracle for Downstream 3.10.x: `/dev/fb0` or `/dev/graphics/fb0` + `/dev/input/event*` + `FBIOPAN_DISPLAY`/`FBIO_WAITFORVSYNC`).
    3. `headless` / PPM-PNG dump + virtual input backend (for deterministic CI and QEMU host testing without physical display hardware).
  - **Hardware Navigation + Gesture Fallback:** Physical `gpio_keys` (`Home`, `Power`, `Vol+`, `Vol-`) + capacitive `sec_touchkey` when available, paired with a first-class bottom touch gesture bar (`Back` / `Home` / `Recents`) in `kinora-shell` so navigation works even if `sec_touchkey` is unmapped on 6.x.

### 2.3 Three-Stage Kernel Convergence Strategy (Hard Lock Before `v0.4.0`)
Kinora-OS will **not** maintain two production kernels long-term. Instead, it follows a strict three-stage convergence path:

1. **Stage A — Hardware Oracle & Rootfs Proof (`3.10.x` Reference Track, Phase 0–`v0.2.0`):**
   - Use stock/downstream `3.10.x` (booted non-destructively via `RECOVERY` + MicroSD rootfs after full TWRP backup) solely to dump exact hardware truth (`/proc/meminfo`, `/proc/cmdline`, PIT, `SDC_410002` panel init sequence, `S2MPU03`/`SM5703` bindings, `bt532`/touchkey/Wi-Fi IDs) and validate the Alpine `armv7` rootfs + `libkinora-ui` `fbdev` smoke test.
2. **Stage B — Mainline `6.x` Feasibility Gate (`uniLoader` Track, `v0.2.0`–`v0.3.0`):**
   - Test `ivoszbg` Linux `6.x` + `uniLoader` against the same Alpine `armv7` rootfs layout and **three mandatory hardware/safety gates**:
     1. Interactive debug shell (USB gadget or reliable Wi-Fi/UART).
     2. Safe battery telemetry & charge supervision (`SM5703` + `S2MPU03` verified).
     3. AMOLED brightness & MIPI-DSI sleep/wake control (`SDC_410002` DPMS).
3. **Stage C — Single Production Kernel Hard Lock (Before `v0.4.0`):**
   - **Primary Choice:** Lock **Mainline Linux 6.x** if all three gates pass, building `v0.4.0+` on DRM/KMS (and optional `Panfrost` GPU upgrade later).
   - **Contingency Choice:** If `SM5703` charging safety or USB/display power control blocks progress on `6.x` within the Phase 0/bring-up window, lock **Hardened Downstream `3.10.x`** (`musl` + OpenRC + `fbdev`, **strictly zero `libhybris`**, **zero `systemd`**) for `v1.0.0`, and defer `6.x` to a separate `v2.0` kernel R&D branch.

---

## 3. Build & ABI Alignment Note (Local Cross-Compile vs. Alpine `musl`)

During build infrastructure inspection ([BUILD_INFRASTRUCTURE.md](../assessment/BUILD_INFRASTRUCTURE.md)), the local host (`Ubuntu 20.04 aarch64`) provides `arm-linux-gnueabihf-gcc` (`glibc`), while `arm-linux-musleabihf-gcc` is absent locally.
To keep local and CI builds unified without ABI mismatches:
- **CI / Release Pipeline (`.github/workflows/ci.yml`):** Uses Alpine `armv7` / `musl` container builds (`abuild` / `musl` toolchain) to produce dynamically linked `musl` binaries for the rootfs.
- **Local Workspace Cross-Compilation:** Compiles standalone C binaries with `-static` (when producing self-contained `initramfs`/test binaries via `arm-linux-gnueabihf-gcc`, keeping zero runtime `glibc` `.so` dependency in Alpine) **and** compiles/tests natively on host for unit and headless rendering verification, plus `qemu-arm-static` execution tests of the `armv7` binaries.

---

## 4. Consequences & Safety Rules

- **Device Safety First:** No kernel may be run unattended on battery/USB charging on `SM-J200G` without verified `SM5703`/`S2MPU03` thermal and charge-current supervision.
- **Honest Verification Policy:** Every milestone artifact tracks separate statuses (`IMPLEMENTED`, `BUILD SUCCESSFUL`, `EMULATOR TESTED`, `HARDWARE TESTED`, `VERIFIED`).
- **Preservation:** All 10 original assessment documents are preserved verbatim under [docs/assessment/](../assessment/).
