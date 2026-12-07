# Linux System Architecture — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Target Architecture:** `ARMv7-A` hard-float (`arm-linux-gnueabihf` / Alpine `armv7`)  

This document evaluates and selects the foundational Linux distribution, kernel strategy, init system, and core system services for Kinora-OS J200G. Every major decision includes alternatives, evidence, risks, and rationale.

---

## 1. Critical Architectural Fork: Kernel Track Selection

Before choosing userspace components, Kinora-OS must resolve the **single highest-impact engineering trade-off** on the Exynos 3475:

### Decision 1: Linux Kernel Strategy

| Attribute | Option A: Mainline Linux 6.x (`ivoszbg/exynos3475` + `uniLoader`) — **RECOMMENDED LONG-TERM / STRATEGIC** | Option B: Downstream Samsung/LineageOS `3.10.x` (`Exynos3475` BSP) — **FALLBACK / HARDWARE-BRINGUP TRACK** |
| :--- | :--- | :--- |
| **Overview** | Adapt Ivaylo Ivanov's (`ivoszbg`) experimental Linux 6.10+ Exynos 3475 tree via `uniLoader` shim. | Fork Samsung OSRC `3.10.9` or `Exynos3475/android_kernel_samsung_exynos3475` (`3.10.x`). |
| **Advantages** | Native compatibility with modern `musl`/`glibc`, `udev`, `DRM/KMS`, `Wayland`, `Mesa Panfrost`, `cgroups v2`, `zram`, modern `iwd`/Wi-Fi, and security patches. Zero Android HAL/`libhybris` hacks needed for pure Linux graphics. | All board hardware (DECON display, Zinitix BT532, `sm5703` charging/fuelgauge, `s2mpu03` PMIC, `bcmdhd` Wi-Fi, `dwc2`/USB gadget, audio) **already works** in the kernel tree. Zero hardware reverse-engineering to reach framebuffer + USB + Wi-Fi. |
| **Disadvantages** | Exynos 3475 is **not** upstreamed to `git.kernel.org`. Per `nura.eco`, USB (`N`), audio (`N`), modem (`N`), and native DECON display (`P`) are incomplete; `s2mpu03`/`sm5703` PMIC/charging lack mainline drivers. | Linux `3.10` (released 2013, EOL 2017) is **severely obsolete**: modern `systemd`, modern `udev`/`eudev` netlink rules, modern `seatd`/`wlroots`/Mesa **will not run** unmodified. Modern `glibc` (`>=2.34`) requires `--enable-kernel=3.10` or breaks. Proprietary Mali `mali_kbase` only speaks Android `gralloc` (requires `libhybris` for GLES) or forces pure `fbdev` software rendering. |
| **Compatibility Evidence** | `nura.eco` confirms UART, eMMC/SD, pinctrl, I²C work (`Y`) on `ivoszbg` 6.10-rc7; display/GPU partial (`P`); USB/audio missing (`N`). | `Exynos3475/android_kernel_samsung_exynos3475` & `TeamWin/android_kernel_samsung_j2lte` actively boot Android 7–12 / TWRP on `j2lte`. |
| **Risks** | Risk of stalling for months on USB gadget, charging safety (`SM5703`), and DECON/DSIM display bring-up before a usable UI ever boots. | Risk of getting stuck on an unmaintained 2013 kernel where modern Wayland/compositors cannot run and GPU acceleration requires fragile `libhybris` + Android blobs. |

#### Recommendation: **Staged Dual-Track Feasibility Gate (3.10 Proof-of-Boot -> Mainline 6.x Primary)**
1. **Do not bet the entire OS on unverified drivers.** In Phase 0/1, use the **Downstream `3.10.x` kernel** *strictly as a hardware-verification & reference oracle* (to dump exact DT clocks, GPIOs, regulators, panel init sequences, and validate hardware health with a minimal BusyBox/fbdev initramfs).
2. **Primary OS Target: Modern Mainline-based Linux (`6.x`, starting from `ivoszbg/exynos3475`)**, *conditional* on a **4-week feasibility gate** to verify USB gadget + `simple-framebuffer` + `zinitix,bt532` touch + safe power/charging status.
3. **Contingency Plan:** If `SM5703`/`S2MPU03` charging safety or USB/display cannot be stabilized on `6.x` within reasonable effort, Kinora-OS can target a **custom `fbdev` + software-composited DirectFB/SDL2/Qt-LinuxFB shell on hardened `3.10.x` (with `musl` + BusyBox/OpenRC)**—which eliminates `systemd`/`DRM`/`glibc` incompatibility while keeping all hardware (display, touch, Wi-Fi, BT, audio, charging) operational!

---

## 2. Base Linux Distribution / Userspace Foundation

### Decision 2: Userspace Base Distribution

| Option | ARM32 Support | RAM / Disk Footprint | Maintenance & Packages | Verdict |
| :--- | :--- | :--- | :--- | :--- |
| **Alpine Linux (`armv7`)** | **Native `armv7`** (ARMv7-A + VFPv3/NEON hard-float). *Warning: Alpine `armhf` is ARMv6 and must NOT be used.* | **~5–8 MB base rootfs** (`apk` + `musl` + BusyBox); idle base < 30 MB RAM. | Actively maintained, rolling/LTS releases, Mesa/Wayland/wlroots/SDL2/Qt6/OpenRC packaged for `armv7`. | **RECOMMENDED** |
| **Debian `armhf` (`bookworm`/`trixie`)** | Native ARMv7-A hard-float (`armhf`). | ~150–300 MB minimal rootfs (`glibc` + `apt`); heavier RAM per process. | Very large repo, LTS support, but defaults to `systemd` (incompatible with 3.10 fallback and heavier on 1 GB RAM). | Alternative (Good for dev/debug chroot) |
| **postmarketOS / Nura (`pmaports`)** | Built directly on Alpine `armv7` + OpenRC. | ~150–400 MB image; built-in mobile packaging tooling (`pmbootstrap`). | Purpose-built for phones; ideal reference for packaging, though Kinora-OS must remain an independent OS, not a pmOS spin. | Reference / Tooling Inspiration |
| **Custom Buildroot / Yocto Minimal Rootfs** | Full custom `armv7-a-neon` tuning (`cortex-a7`). | **Smallest possible** (~15–60 MB image, zero unused binaries). | High maintenance burden: no runtime package manager (`apk`/`apt`), every app/lib must be maintained in recipes. | Alternative for `v1.0` appliance builds |

**Reason for Recommendation (Alpine Linux `armv7` base):**
Alpine's `musl` libc and BusyBox userland use dramatically less RAM and flash than `glibc`/Debian, fit comfortably inside 8 GB eMMC (targeting < 1.2 GB full OS install), run cleanly on **both** Linux 6.x and (with minimal adjustments) Linux 3.10.x, provide `apk` for modular updates, and natively package modern graphics/compositor components (`wlroots`, `mesa`, `seatd`, `sdl2`, `qt6`, `lvgl`/custom C/Rust builds) for `armv7`.

---

## 3. Core System Component Decisions

### 3.1 Init System & Service Management
- **Recommended:** **OpenRC** (paired with BusyBox `init` or `openrc-init`).
  - *Alternative:* `systemd` (heavyweight on 1 GB RAM, requires kernel >= 4.15+ features/cgroups v2, breaks on 3.10 fallback), `runit`/`s6` (ultra-light, steeper scripting ergonomics).
  - *Reason:* Native to Alpine `armv7`, fast parallel service startup, < 5 MB RAM overhead, works on both 3.10 and 6.x kernels, clean declarative runlevels (`sysinit`, `boot`, `default`).

### 3.2 Device & Seat Management
- **Recommended:** **`eudev`** (or **`mdevd`** for minimal footprint) + **`seatd`**.
  - *Alternative:* `systemd-udevd` + `systemd-logind` (tied to `systemd`), static `/dev` + `mdev` (poor hotplug/libinput device tagging).
  - *Reason:* `libinput` and Wayland compositors require udev device properties (`ID_INPUT_TOUCHSCREEN`, `ID_INPUT_KEY`). `eudev` + `seatd` provide full `libinput`/DRM seat handoff in < 3 MB RAM without `systemd`.

### 3.3 Networking Stack
- **Recommended:** **`iwd` (iNet Wireless Daemon)** or **`wpa_supplicant`** + **`NetworkManager` (minimal headless profile) or `connman` / custom Kinora NetDaemon** + **`dhcpcd`/`udhcpc`**.
  - *Note on Kernel Track:* `iwd` requires modern `nl80211` / kernel crypto (`CONFIG_CRYPTO_USER_API_*` on 4.14+), so if the 3.10 fallback kernel is used with `bcmdhd` (`WEXT`/older `nl80211`), **`wpa_supplicant` + `connman` (or `wpa_cli` + `udhcpc`)** is far safer and universally compatible.
  - *Bluetooth:* **`bluez`** (`bluetoothd`) over HCI UART once Broadcom `.hcd` firmware loading (`brcm_patchram_plus` or kernel `hci_bcm`) is verified.

### 3.4 Storage & Filesystems
- **Recommended:** **`ext4`** (with `noatime`, `commit=60`, `discard` disabled in favor of periodic `fstrim`) for `/system` (read-only or overlay-protected) and `/data` (`USERDATA`), plus **`zram`** (`lz4`/`zstd`) swap.
  - *Alternative:* `f2fs` for `/data` (better flash wear on eMMC, but `3.10.9` F2FS implementation is immature and risky; avoid `f2fs` on 3.10!). `squashfs` + `overlayfs` for immutable rootfs in future `v0.9+` releases.
  - *Reason:* `ext4` is rock-solid on both `3.10` and `6.x` kernels and matches existing stock partition tooling.

### 3.5 Logging & Diagnostics
- **Recommended:** **BusyBox `syslogd`/`klogd`** with strict ring-buffer or rotated file caps (e.g., max `2 MB` total in `/var/log` or `tmpfs` `/run/log`).
  - *Alternative:* `systemd-journald` (too heavy), `socklog`.
  - *Reason:* Prevents log spam from wearing down the 8 GB eMMC or filling storage on an embedded device.

### 3.6 Power Management
- **Recommended:** **Custom lightweight `kinora-powerd`** (C/Rust daemon reading `/sys/class/power_supply/`, `/sys/class/backlight/`, input idle timers, and `cpufreq` sysfs) + **`upower`** (optional D-Bus standard interface if needed by shell).
  - *Reason:* Desktop power daemons (`power-profiles-daemon`, `tlp`) assume x86 ACPI/PCIe laptops. A dedicated mobile power daemon handles screen-dim -> screen-off -> `mem` suspend -> wake-on-Power/Home GPIO keys cleanly.

### 3.7 User Permissions, Isolation & Security
- **Recommended:**
  - Unprivileged primary user (`kinora`, UID `1000`) in `input`, `video`, `audio`, `netdev`, `seat` groups.
  - **`doas`** (OpenDoas) instead of bloated `sudo` for controlled privilege escalation.
  - **D-Bus session/system policies** restricting hardware control (Wi-Fi, poweroff, brightness) to system daemons.
  - **Honest Security Limitations:**
    - `SM-J200G` lacks verified Linux-usable hardware keystore/TEE integration (Samsung TrustZone/TIMA is proprietary to Android).
    - Full disk encryption (LUKS2) on 1 GB RAM + quad Cortex-A7 without ARMv8 Crypto Extensions (ARMv7 Cortex-A7 lacks AES hardware instructions!) imposes severe CPU/I/O overhead; defer optional home-directory encryption or warn clearly about performance loss.
    - On the 3.10 fallback kernel, modern sandboxing (`landlock`, `cgroups v2`, unprivileged user namespaces) is unavailable; rely on standard UNIX DAC permissions and minimal attack surface (no open listening network ports by default).
