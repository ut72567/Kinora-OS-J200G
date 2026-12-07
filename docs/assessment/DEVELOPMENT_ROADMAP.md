# Development Roadmap & Verification Plan — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Current Overall Project Status:** `RESEARCH IN PROGRESS` (Pre-implementation Technical Assessment Phase)  

> **Release Discipline:** Version numbers (`v0.1.0`–`v1.0.0`) represent **gated engineering milestones**, never automatic releases. No milestone may advance or be labeled `VERIFIED` without empirical evidence (logs, photos/screenshots from real hardware, or reproducible CI artifacts).

---

## 1. Staged Status Labels

All components and milestones strictly use these status tags:
- `NOT STARTED`
- `RESEARCH IN PROGRESS`
- `NOT TESTED YET`
- `BUILD SUCCESSFUL`
- `BOOT TESTED`
- `DISPLAY TESTED`
- `TOUCHSCREEN TESTED`
- `EXPERIMENTAL`
- `VERIFIED`

---

## 2. Phase-by-Phase Roadmap

### Phase 0: Hardware Dump & Feasibility Gate (`PRE-v0.1.0`) — `RESEARCH IN PROGRESS`
- **Objectives:**
  - Verify `Kinora-OS-J200G` GitHub repo authorization & initialize clean repo structure.
  - Run non-destructive inspection on physical `SM-J200G` (stock `/proc/meminfo`, `/proc/cmdline`, `/proc/partitions`, PIT extraction, `SDC_410002` panel type, touchkey IC, Broadcom Wi-Fi chip ID, full TWRP backup of `EFS`/`BOOT`/`RECOVERY`/`RADIO`).
  - **Kernel Track Gate:** Attempt compilation & early boot of both Track B (`3.10.x` reference initramfs) and Track A (`ivoszbg` 6.x + `uniLoader` + `simpledrm`). Decide primary kernel track based on real USB/display/charging test results.
- **Exit Criteria:** Physical hardware parameters verified; kernel track locked with documented evidence.

### `v0.1.0` — Initial Linux Foundation (`NOT STARTED`)
- **Scope:** Reproducible Alpine `armv7` rootfs build script, OpenRC service layout, `zram` config, `libkinora-ui` skeleton, and host-side QEMU/CI build verification.
- **Status Gate:** `BUILD SUCCESSFUL` in CI; zero device boot claim yet (`NOT TESTED YET`).

### `v0.2.0` — Kernel & Boot Integration (`NOT STARTED`)
- **Scope:** Working `boot.img` / `recovery.img` packaging (`SEANDROIDENFORCE`, `uniLoader` or `dt.img`), minimal `initramfs` booting rootfs from MicroSD (or safe partition), working USB/serial debug shell (`SSH` or UART).
- **Exit Criteria:** `BOOT TESTED` — Linux kernel boots reliably on `SM-J200G` and yields an interactive root shell (`dmesg` captured).

### `v0.3.0` — Display, Touchscreen & Input (`NOT STARTED`)
- **Scope:** Display pipeline active (`simpledrm` or `exynos-drm` or `fbdev`), Zinitix `bt532` touchscreen calibrated at `540 x 960`, `gpio_keys` (Power/Vol+/Vol-/Home), capacitive touchkey support or software gesture bar, backlight brightness control.
- **Exit Criteria:** `DISPLAY TESTED` + `TOUCHSCREEN TESTED` — `evtest`/`libinput` confirms clean multi-touch and hardware key events; test pattern renders cleanly without tearing/hangs.

### `v0.4.0` — Mobile Compositor & Shell (`NOT STARTED`)
- **Scope:** Kinora compositor (`wlroots`/Pixman or abstracted `kinora-shell`), `seatd` integration, on-screen keyboard (`OSK`), status bar, basic lock/home screen, gesture/button navigation.
- **Exit Criteria:** `EXPERIMENTAL` — Interactive shell launches on boot, responds to touch + OSK, switches screens cleanly.

### `v0.5.0` — Core UI & Navigation (`NOT STARTED`)
- **Scope:** Full Kinora Visual Language implementation (AMOLED `#000000` theme, `1.5x` dp scaling), Quick Settings shade, Notification Center, App Switcher, Power Menu, lightweight cubic animations + Reduced Motion toggle.
- **Exit Criteria:** UI ergonomics and frame-time profiling recorded on device.

### `v0.6.0` — Essential System Applications (`NOT STARTED`)
- **Scope:** Native implementations of all 8 core apps: Settings, File Manager, Terminal, System Info, Basic Text Editor, Storage Manager, App Launcher, Power Menu.
- **Exit Criteria:** All 8 apps launch within RAM budget (`< 220 MB` idle system + 1 app) without OOM or UI lockups.

### `v0.7.0` — Hardware Integration Improvements (`NOT STARTED`)
- **Scope:** Broadcom Wi-Fi (`bcmdhd`/`brcmfmac` + user-extracted firmware), Bluetooth (`bluez`), battery fuelgauge & charging safety (`SM5703`), deep suspend/wake (`mem`), `k2hh` auto-rotation, audio (`ALSA` playback) if codec drivers are viable.
- **Exit Criteria:** Wi-Fi, battery percentage, sleep/wake, and brightness controls `VERIFIED` over 24-hour soak test.

### `v0.8.0` — Performance & Stability (`NOT STARTED`)
- **Scope:** RAM/zRAM tuning, `earlyoom` tuning, boot-time optimization, frame-time optimization, `Panfrost` GPU enablement (if mainline `exynos-drm` + Mali power domains are stable), crash recovery & safe-mode boot fallback.
- **Exit Criteria:** Multi-day stability soak test passed; published real-world benchmarks (boot time, RAM, battery drain, p95 frame time).

### `v0.9.0` — Release Candidate (`NOT STARTED`)
- **Scope:** Clean Odin/Heimdall flashable image + MicroSD installer, complete user documentation, security hardening review, reproducible CI release pipeline.
- **Exit Criteria:** Independent install test from stock/TWRP cleanly succeeds with documented recovery-to-stock path.

### `v1.0.0` — Initial Stable Release (`NOT STARTED`)
- **Strict Gate:** Published **only** if display, touch, power/charging, Wi-Fi, sleep/wake, core shell, all 8 core apps, and 72-hour stability criteria are `VERIFIED` on physical `SM-J200G` hardware. If critical hardware (e.g., audio/camera/modem) remains unsupported, document those as permanent `v1.0` hardware exclusions honestly.
