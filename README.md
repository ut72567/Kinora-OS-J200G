# Kinora-OS J200G

**An independent, lightweight Linux mobile operating system engineered for the Samsung Galaxy J2 (`SM-J200G` / `j2elte` / `Exynos 3475`).**

> **Hardware Warning:** Target exclusively `SM-J200G` (`SM-J200G/DS`, Samsung Exynos 3475, `j2elte`/`j2lte`). **NEVER** flash these images onto `SM-J200H` (`j23g`, Spreadtrum SC8830)—doing so will hard-brick the device.

> **Current Status:** Early implementation (`v0.1.0` foundation & host/QEMU-tested userspace). **Zero physical device flashing or kernel boot has been executed yet.**

---

## Architectural Direction

Recorded in [ADR-0001](docs/architecture/ADR-0001-kernel-and-ui-architecture.md):

- **Userspace Base:** Alpine Linux `armv7` (`ARMv7-A` hard-float, `musl` libc, BusyBox) + **OpenRC** + `eudev`/`seatd` + `zram` + `earlyoom`.
- **Graphics & UI Stack:** Renderer-independent, software-first 2D UI library (`libkinora-ui`) using `540×960` damage-tracked rendering (`~1.98 MB` per 32-bit frame), supporting pluggable **DRM/KMS**, **`fbdev`**, and **headless/test** backends.
- **Kernel Strategy (3-Stage Convergence):**
  1. **Stage A:** Downstream Samsung `3.10.x` strictly as a hardware oracle & rootfs proving ground.
  2. **Stage B:** Mainline Linux `6.x` (`ivoszbg/exynos3475` + `uniLoader`) feasibility gate (`SM5703`/`S2MPU03` battery safety, USB gadget, AMOLED DPMS/backlight).
  3. **Stage C:** Single production kernel hard lock before `v0.4.0` (preferring `6.x` if gates pass; hardened `3.10.x` `musl`/`fbdev` fallback if critical safety/hardware gates block).

---

## Verification Discipline

Kinora-OS strictly separates implementation from hardware validation:

| Label | Meaning |
| :--- | :--- |
| `IMPLEMENTED` | Source code / scripts written in repository |
| `BUILD SUCCESSFUL` | Cleanly compiled or packaged on host/CI |
| `EMULATOR TESTED` | Executed and verified under `qemu-arm-static` / host test harness |
| `HARDWARE TESTED` | Booted or executed on physical `SM-J200G` hardware |
| `VERIFIED` | Measured and confirmed stable with logs/telemetry on `SM-J200G` |

---

## Repository Structure

```text
├── docs/
│   ├── assessment/       # 10 preserved pre-implementation technical assessments
│   └── architecture/     # Architecture Decision Records (ADR-0001+)
├── board/samsung-j200g/  # SM-J200G specs, partition safety rules, sysfs maps, extraction scripts
├── boot/                 # Samsung boot.img + SEANDROIDENFORCE packer, initramfs skeleton
├── kernel/               # Reference kernel configs & convergence gate checklist
├── rootfs/               # Alpine armv7 base overlay, OpenRC services, sysctl, zram config
├── system/               # Core daemons (kinora-powerd, kinora-netd)
├── ui/libkinora-ui/      # Renderer-independent pure-C 2D UI & damage-tracking engine
├── compositor/           # kinora-shell (status bar, launcher, quick settings, OSK, gestures)
├── applications/         # Native lightweight core apps (sysinfo, settings, terminal, files, editor, storage)
├── scripts/              # Host verification, cross-build, initramfs & rootfs assembly scripts
├── tests/                # Unit tests, headless UI render tests, QEMU armv7 smoke tests
└── .github/workflows/    # Reproducible CI workflow
```

---

## Pre-Flash Safety Rules

Before **any** future physical `SM-J200G` testing:
1. Verify exact model `SM-J200G` (not `SM-J200H`) and `FRP LOCK: OFF` / `OEM LOCK: OFF`.
2. Back up `EFS`, `BOOT`, `RECOVERY`, `RADIO`, and `PARAM` off-device via TWRP.
3. Obtain official `SM-J200G` stock firmware + `.pit` for Odin/Heimdall recovery.
4. Never run unattended USB/battery charging on an experimental kernel lacking verified `SM5703`/`S2MPU03` monitoring.

---

## Documentation Index

- [ADR-0001: Kernel, Userspace & UI Architecture](docs/architecture/ADR-0001-kernel-and-ui-architecture.md)
- [Project Overview](docs/assessment/PROJECT_OVERVIEW.md)
- [Hardware Assessment](docs/assessment/HARDWARE_ASSESSMENT.md)
- [Linux Architecture](docs/assessment/LINUX_ARCHITECTURE.md)
- [Boot Feasibility](docs/assessment/BOOT_FEASIBILITY.md)
- [Graphics Assessment](docs/assessment/GRAPHICS_ASSESSMENT.md)
- [UI/UX Plan](docs/assessment/UI_UX_PLAN.md)
- [Performance Plan](docs/assessment/PERFORMANCE_PLAN.md)
- [Build Infrastructure](docs/assessment/BUILD_INFRASTRUCTURE.md)
- [Development Roadmap](docs/assessment/DEVELOPMENT_ROADMAP.md)
- [Risks & Limitations](docs/assessment/RISKS_AND_LIMITATIONS.md)
