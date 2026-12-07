# Performance & Resource Optimization Plan — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Hardware Envelope:** 4x Cortex-A7 (1.3 GHz max), 1 GB LPDDR3 RAM, 8 GB eMMC, Mali-T720 MP1, 2000 mAh Li-Ion  

> **Measurement Policy:** Initial targets below are **engineering budgets**, not verified runtime measurements. Final performance claims (FPS, boot time, battery standby) may only be published after live hardware profiling on `SM-J200G`.

---

## 1. Memory Budget (`1 GB LPDDR3` Nominal)

Nominal hardware RAM is `1024 MB`. Kernel/bootloader/modem/DMA carveouts typically reduce Linux `MemTotal` to **~850–920 MB** (*exact `MemTotal` on `SM-J200G` is UNVERIFIED until booted*).

### Target Idle RAM Allocation Budget
| Layer | Target Budget (RSS/Reserved) | Optimization Mechanism |
| :--- | :--- | :--- |
| **Linux Kernel + Buffers/Slab** | `~60–90 MB` | Strip unused desktop/server drivers, keep minimal CMA reservation (`~16–32 MB` if `fbdev`/DRM only) |
| **Init (`OpenRC`) + `eudev` + `seatd` + `dbus` + `syslogd`** | `< 20 MB` | BusyBox applets, `musl` libc, zero Python/Node/JVM daemons |
| **Networking (`wpa_supplicant` + `dhcpcd` / `bluez` on demand)** | `< 12 MB` | Start Bluetooth lazily only when toggled ON |
| **Compositor + `kinora-shell` + OSK** | `< 45 MB` | Shared font cache, single-atlas icons, zero blur buffers |
| **Core Foreground App (1–2 active)** | `< 40 MB` | Shared `libkinora-ui` `.so` text pages |
| **Total OS + Active UI Target** | **`< 210 MB`** | Leaves **`> 600 MB`** headroom for user apps & page cache |

---

## 2. Swap & `zRAM` Strategy

- **Recommended:** **`zram` compressed RAM swap (`384 MB`–`512 MB`) using `lz4` (or `zstd` if CPU overhead is acceptable)**.
  - *Why `lz4` on Cortex-A7:* Quad Cortex-A7 has modest single-thread CPU speed and no hardware compression engine. `lz4` gives ~2x–2.5x compression with negligible decompression latency compared to `zstd`.
  - *Kernel requirement:* Enable `CONFIG_ZRAM=y` and `CONFIG_LZ4_COMPRESS=y`. Note: `3.10.9` OSRC kernels may lack `lz4`/`zstd` zram backend (`lzo` only)—check before configuring.
- **No eMMC Swapfile:** Never create a swap partition/file on the 8 GB Samsung `FN62MB` eMMC; slow random writes will stall the UI and degrade eMMC lifespan.
- **VM Tuning (`sysctl`):**
  - `vm.swappiness=100` (recommended when using `zram`, prioritizing anonymous page compression over dropping hot executable page cache).
  - `vm.vfs_cache_pressure=100`
  - `vm.page-cluster=0` (single-page zRAM read-ahead avoids wasted decompression).
- **OOM Protection:** Run `earlyoom` (`< 2 MB` RSS) configured to protect `kinora-shell` and `seatd` while terminating runaway background apps cleanly before kernel OOM-killer freezes the UI.

---

## 3. Startup Services & Boot Time Optimization

### Minimal Service Graph (`default` runlevel)
Only start services required for a mobile shell:
1. `devfs` / `eudev` (minimal ruleset for input, block, DRM/fb, net, power_supply).
2. `zram` setup + `sysctl`.
3. `dbus` + `seatd`.
4. `kinora-powerd` (battery/cpufreq/suspend).
5. `kinora-shell` (launches launcher immediately; networking/SSH start asynchronously in parallel).

### Boot Optimization Rules
- Avoid slow udev settle timeouts (`udevadm settle` can block for seconds); launch compositor as soon as `/dev/fb0` or `/dev/dri/card0` and input nodes appear.
- Compress initramfs with **`lz4` or `xz` (evaluate decompression CPU time vs flash read time on Cortex-A7)**—on slow eMMC + 4x A7, `lz4` or `lzo` is typically faster to boot than `xz`.

---

## 4. Storage Footprint (`8 GB eMMC`)

- **Target Base OS Rootfs Size:** **`< 600 MB`** (Core system + UI shell + 8 core apps), leaving `> 5 GB` user space (assuming standard partition layout or MicroSD offload).
- **Build Stripping:** Strip debug symbols from target images (`strip --strip-unneeded`, keep unstripped symbols on build host for `gdb` crash analysis), omit docs/manpages/headers from runtime rootfs, cap `/var/log` in `tmpfs` (`4 MB`).
- **Write Amplification Reduction:** Mount `/tmp` and `/run` on `tmpfs`, use `noatime` on `ext4`, schedule weekly/idle `fstrim`.

---

## 5. CPU, Graphics Memory & Power Management

### CPU Frequency & Idle Policy
- **Verified CPU Range:** `403 MHz` – `1.3 GHz` (4x Cortex-A7).
- **Profiles:**
  - *Screen On (Balanced):* `ondemand` or `schedutil` (on 6.x) scaling across all 4 cores; boost briefly on touch/app launch if `boost` interface exists.
  - *Screen Off / Idle:* Aggressive screen-off -> `mem` (S2R) deep suspend after configurable idle timeout (e.g., 30s–2m), with wake triggers strictly limited to `Power` button, `Home` button, and USB plug-in.
  - *Low Battery (`<= 15%`):* Reduce max CPU cap (e.g., `1000 MHz`), disable animations, lower max backlight brightness.

### Graphics Memory & Rendering Discipline
- **Single-buffer UI assets:** Keep pre-decoded icons and font glyph atlases capped under `16 MB`.
- **Event-Driven Frame Loop:** Zero-polling compositor loop (`epoll` on `libinput`, Wayland sockets, timers). When the screen is static, CPU usage by the compositor must drop to **`0%`**.
- **Damage Tracking:** Only redraw dirty screen regions (`540x960` full redraws only during transitions).

---

## 6. Verification & Benchmarking Protocol (To Be Run on Hardware)

No performance targets are claimed as achieved until measured on `SM-J200G`:

| Metric | Measurement Tool | Acceptance Threshold (Provisional) | Status |
| :--- | :--- | :--- | :--- |
| **Boot-to-Shell Time** | Bootchart / `dmesg` + timestamped log | `< 20 s` cold boot to interactive Launcher | `NOT TESTED YET` |
| **Idle RAM Usage** | `free -m` / `smem` after boot | `< 220 MB` RSS | `NOT TESTED YET` |
| **Idle Power / Wakeups** | `powertop` / `/sys/class/power_supply/.../current_now` | Zero spurious wakeups when screen static | `NOT TESTED YET` |
| **App Cold Launch** | Shell timestamp -> first frame | `< 1.0 s` for Terminal / Settings / Files | `NOT TESTED YET` |
| **UI Frame Pacing** | Compositor frame-time histogram (p50 / p95 / p99 ms) | Smooth interactive response; **no unverified 60 FPS claim** | `NOT TESTED YET` |
