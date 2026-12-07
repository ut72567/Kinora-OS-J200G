# Kinora-OS J200G — UI/UX & Application Architecture Plan

**Document Status:** `RESEARCH IN PROGRESS`  
**Display Target:** 4.7-inch Super AMOLED, `540 x 960` (`9:16`), `234 ppi`, Touch + 3 Bottom Hardware/Capacitive Keys  

---

## 1. Design Identity: Kinora Visual Language

Kinora-OS must feel **purpose-built, futuristic, minimal, and calm**—never like a scaled-down X11/Wayland desktop.

### Visual System Foundations
- **AMOLED-First Palette:**
  - Primary Canvas: True OLED Black (`#000000`) for maximum power savings and seamless bezel blending.
  - Elevated Surface: Obsidian Graphite (`#0E1116`) & Slate Card (`#161B24`) with crisp `1px` hairline borders (`#232B38`) instead of heavy drop shadows or expensive real-time blur.
  - Accent / Active State: **Kinora Cyan-Teal** (`#2EE6D6`) & Electric Cobalt (`#3B82F6`) for high legibility on AMOLED.
  - Semantic Colors: Emerald (`#22C55E`), Amber (`#F59E0B`), Crimson (`#EF4444`).
- **Typography & Scaling (`540 x 960` at `234 ppi`):**
  - **Logical Scale Factor:** `1.5x` (`360 x 640` dp logical grid) — matches standard mobile dp proportions cleanly (`18 dp = 27 px`, `48 dp` minimum touch target = `72 px` physical!).
  - **Font Stack:** Clean geometric sans-serif (`Inter` or `IBM Plex Sans`) + monospace (`JetBrains Mono`) for Terminal/System Info, with integer-snapped hinting for crisp subpixel legibility at `234 ppi`.
  - **Minimum Readable Sizes:** `12 dp` (`18 px`) metadata, `14–15 dp` (`21–23 px`) body, `20–24 dp` (`30–36 px`) headers.

---

## 2. Core System Shell Components

### 2.1 Status Bar (`28 dp` / `42 px` height)
- Left: Time (24h/12h), subtle active indicator dot.
- Right: Wi-Fi signal icon, Bluetooth indicator (when enabled), Battery percentage + compact pill icon, Notification count badge.
- Touch interaction: Swipe down from top edge opens **Quick Settings + Notification Shade**.

### 2.2 Home Screen & Launcher
- **Top Hero Widget:** Minimal Kinora clock, date, and compact live system pill (Battery %, RAM/CPU quick glance, toggleable).
- **Application Grid:** `4 x 5` touch-friendly grid (`72–84 px` icon hits), single-page or horizontal paged swipe with crisp page indicator dots.
- **Pinned Dock (4 slots):** Terminal, Files, Settings, Text Editor (customizable).
- **Wallpaper Support:** Static dark/vector/AMOLED-tuned wallpapers cached as pre-scaled `540x960` raw/BMP surfaces in RAM/tmpfs for instant draw.

### 2.3 Quick Settings & Notification Center
- **Quick Settings Grid (2x3 or 3x2 tiles):**
  - Wi-Fi toggle (gated on `bcmdhd`/`brcmfmac` driver readiness; shows "Unavailable" cleanly if driver inactive).
  - Bluetooth toggle (gated on BlueZ readiness).
  - Brightness slider (bound to `/sys/devices/14800000.dsim/backlight/panel/brightness` when available).
  - Reduced Motion / Performance Mode toggle.
  - Rotation lock (when `k2hh` accelerometer integration is active).
  - Power Menu shortcut.
- **Notification Center:**
  - Compact grouped cards below Quick Settings; tap to expand/act, horizontal swipe to dismiss, "Clear All" button.
  - Backed by a lightweight D-Bus `org.freedesktop.Notifications`-compatible daemon inside `kinora-shell`.

### 2.4 Navigation System (Hardware + Gesture Hybrid)
The `SM-J200G` has **physical Home** + **capacitive Back (right) & Recents (left)** keys (`gpio_keys` + `sec_touchkey`).
- **Dual-Mode Support:**
  1. **Hardware Key Navigation:** Physical `Home` -> Home Screen; `Back` -> close active dialog/view or pop app page; `Recents` -> App Switcher.
  2. **Touch Gesture Fallback (CRITICAL):** Because `sec_touchkey` (`tc300k`/ABOV) has no mainline driver initially, include an optional slim **Bottom Gesture Pill (`20 dp`)** (tap = Back, swipe up = Home, swipe up & hold = Recents) so the OS remains 100% navigable even if capacitive touchkeys are unmapped.

### 2.5 Settings Application (Modular Pages)
1. **Display:** Brightness, screen timeout (`30s`–`5m`), Reduced Motion toggle, AMOLED True-Black theme vs Slate Dark.
2. **Network:** Wi-Fi scan/connect/saved networks, Bluetooth pairing (when enabled), USB networking status.
3. **Storage:** `/data` and MicroSD usage breakdown, cache cleanup.
4. **Power & Battery:** Battery voltage/percentage/temperature/charging state, CPU governor profile (`Powersave`, `Balanced`, `Performance`), zRAM status.
5. **Device & System Info:** Model (`SM-J200G`), SoC (`Exynos 3475`), Kernel version, Kinora-OS build version, MAC/IP, live RAM/CPU meters.
6. **Developer Settings:** USB SSH toggle, FPS/frame-time overlay, compositor renderer info (`Panfrost` vs `Software`), log viewer export.

---

## 3. Motion & Interaction Design (Resource-Constrained Engine)

Kinora-OS achieves a modern, fluid feel **without burning CPU/GPU on heavy effects**:

### Allowed vs Forbidden Effects
| Technique | Status | Reason |
| :--- | :--- | :--- |
| **Slide / Translate (`Y`/`X`) & Scale (`0.95 -> 1.0`) with Cubic Ease-Out (`180–220 ms`)** | **USE** | Fast integer/2D blit transforms; feels snappy and intentional. |
| **Discrete Opacity Fades (`150 ms`)** | **USE SPARINGLY** | Keep alpha layers minimal (max 1–2 overlapping planes). |
| **Tactile Press Feedback (`40–60 ms` scale `0.97` or border highlight)** | **USE** | Instant perceived responsiveness on touch down. |
| **Real-time Gaussian Blur / Frosted Glass** | **FORBIDDEN** | Destroys frame times on Mali-T720 MP1 and is prohibitive on CPU Cortex-A7. Use solid/high-opacity `#0E1116` surfaces with `1px` borders instead. |
| **Continuous Idle / Particle / Parallax Background Animations** | **FORBIDDEN** | Wastes CPU wakeups and drains battery. Screen redraws must be **event-driven** (zero redraws when idle!). |

### Accessibility & Fallback
- **Reduced Motion Mode:** Replaces slide/scale transitions with `0 ms` instant cuts or `80 ms` simple opacity switches—automatically suggested if running in software rendering mode.

---

## 4. Core Native Application Ecosystem

All core apps must be **single-process lightweight native binaries** (C/C++/SDL2/LVGL or lean Qt6) sharing one Kinora UI widget toolkit (`libkinora-ui`) to maximize shared memory pages and visual consistency.

| # | Application | Target RAM Budget | Core Scope | Feasibility |
| :--- | :--- | :--- | :--- | :--- |
| 1 | **Kinora Launcher / Shell** (`kinora-shell`) | `< 35 MB` | Home grid, status bar, quick settings, notifications, app switcher | **HIGH** |
| 2 | **Settings** (`kinora-settings`) | `< 18 MB` | Modular system configuration pages listed above | **HIGH** |
| 3 | **Terminal** (`kinora-term`) | `< 15 MB` | Touch-friendly terminal (`vte`-free lightweight PTY + on-screen extra keys: `Ctrl`, `Tab`, `Esc`, arrows) | **HIGH** |
| 4 | **File Manager** (`kinora-files`) | `< 16 MB` | Internal/MicroSD browsing, copy/move/delete/permissions, disk usage | **HIGH** |
| 5 | **System Monitor / Info** (`kinora-sysinfo`) | `< 12 MB` | Live per-core CPU, RAM/zRAM, thermal, battery mV/status, kernel log tail | **HIGH** |
| 6 | **Text Editor** (`kinora-edit`) | `< 12 MB` | Plain-text / config file editor with monospace font and touch-friendly OSK | **HIGH** |
| 7 | **Storage Manager** (`kinora-storage`) | `< 10 MB` | Partition view, MicroSD mount/unmount, cache/log cleaner (or integrated into Settings + Files) | **HIGH** |
| 8 | **Power Menu** (Shell overlay) | `< 2 MB` (in-shell) | Shutdown, Reboot, Reboot to Recovery, Reboot to Download Mode (if supported by kernel reboot arg), Suspend | **HIGH** |

### Additional Application Evaluation
- **On-Screen Keyboard (OSK):** Mandatory system component (e.g., `squeekboard`-inspired lightweight Wayland `zwp_text_input_v3` OSK or built-in toolkit OSK for `fbdev` fallback). Budget `< 15 MB`.
- **Image Viewer / Audio Player:** Feasible later (`v0.7.0+`) using `stb_image`/libjpeg-turbo + ALSA once audio codec works.
- **Web Browser:** **NOT FEASIBLE** for full modern web (`Chromium`/`WebKit`) inside 1 GB RAM; at most a minimal text/Gemini/lightweight reader could be evaluated in `v1.0+`.
