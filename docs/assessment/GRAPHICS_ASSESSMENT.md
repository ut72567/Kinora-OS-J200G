# Graphics & Display Architecture Assessment — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Target Display:** 4.7-inch Super AMOLED, `540 x 960` (qHD, 234 ppi), `SDC_410002`, Exynos DECON + DSIM (`14800000.dsim`)  
**Target GPU:** ARM Mali-T720 MP1 (Midgard v4, 160–667 MHz)  

> **Honesty Policy:** Kinora-OS **does not promise Vulkan, guaranteed 3D hardware acceleration, or 60 FPS** until verified by live benchmarks on physical `SM-J200G` hardware.

---

## 1. Hardware Capabilities & Driver Reality

### 1.1 GPU: ARM Mali-T720 MP1
- **Architecture:** ARM Midgard (1st/2nd-gen Midgard v4), single shader core (`MP1`).
- **API Ceiling:** OpenGL ES 3.1 (via proprietary ARM blob) / OpenGL ES 3.0–3.1 (via upstream Mesa **Panfrost**). **Vulkan is NOT supported** (hardware lacks Vulkan-capable architecture/driver support in PanVK for Midgard T720).
- **Driver Options:**
  - **Mainline Linux 6.x:** Upstream `panfrost` kernel DRM driver + Mesa `panfrost` + `kmsro` Gallium driver. *Condition:* Requires Exynos 3475 GPU clock/regulator/power-domain DT bindings AND a KMS display scanout driver (`exynos-drm` or compatible render/display pairing).
  - **Downstream Linux 3.10.x:** Proprietary `mali_kbase` kernel module only supports Android `gralloc` / `libEGL_mali.so` blobs. Using it in pure Linux requires `libhybris` + extracted Android 5.1/7.1 blobs (fragile, closed-source, incompatible with modern Wayland `wlroots`/`gbm` without heavy patching).

### 1.2 Display Controller: Exynos DECON & MIPI-DSI (`14800000.dsim`)
- **Downstream 3.10.x:** Full `fbdev` (`/dev/graphics/fb0` or `/dev/fb0`) support, panel init (`SDC_410002`), brightness sysfs (`/sys/devices/14800000.dsim/backlight/panel/brightness`), and screen blanking/DPMS.
- **Mainline 6.x (`nura.eco` status: Partial `P`):**
  - *Immediate path:* `simple-framebuffer` (`simpledrm`) inheriting the linear framebuffer already initialized by S-Boot (`540x960`). Works out of the box for early boot, splash, and software rendering, **but** loses panel power-off/on (DPMS) and hardware vsync/page-flipping unless DECON/DSIM + panel driver are ported.
  - *Full path:* Port Exynos 3475 DECON + DSIM bindings to `exynos-drm` and write a DRM panel driver for `SDC_410002` (extracting DCS init commands from Samsung OSRC 3.10 kernel).

---

## 2. Graphics & Compositor Architecture Options

| Architecture Option | Kernel Dependency | GPU Accel? | Memory Overhead | Compatibility & Risk | Verdict |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Option 1: Wayland (`wlroots` / custom `wlroots`-based shell) on DRM/KMS (`exynos-drm` + `panfrost` or `simpledrm` + `pixman`)** | Mainline `6.x` | Yes if `panfrost` + `exynos-drm` work; falls back cleanly to `pixman` software on `simpledrm` | ~25–45 MB | **Best modern architecture.** `wlroots` supports both GLES2/Panfrost and Pixman software renderer seamlessly via `WLR_RENDERER=pixman`. | **RECOMMENDED (Primary for Kernel 6.x)** |
| **Option 2: Lightweight Custom DRM/fbdev Compositor or Qt6/SDL2 (`LinuxFB`/DRM) Shell** | Works on **BOTH** `6.x` AND `3.10.x` | Software (2D NEON-accelerated) | **Lowest (~12–25 MB)** | Zero dependency on `panfrost`, `exynos-drm`, or `libhybris`. Guarantees 100% UI bring-up even on `3.10.x` `fbdev`! | **RECOMMENDED FALLBACK (Mandatory Backup)** |
| **Option 3: `libhybris` + Proprietary Mali Blob + `hwcomposer` Wayland (`phoc`/`lipstick`/`mir`)** | Downstream `3.10.x` | Yes (proprietary GLES) | ~40–60 MB | High maintenance burden, tied to 2015 Android 5.1 bionic blobs, breaks easily, poor security/upkeep. | **NOT RECOMMENDED** |
| **Option 4: X11 (`Xorg`) + Desktop WM (`XFCE`/`i3`/`Openbox`)** | Either | Software/modesetting | ~40–80 MB | Desktop UX, poor touch/gesture support, screen tearing on fbdev, violates Kinora-OS identity. | **REJECTED** |

---

## 3. Recommended Hybrid Graphics Strategy

To guarantee Kinora-OS never stalls waiting on reverse-engineered GPU/display drivers, design the UI stack around **Renderer Abstraction & Software-First Viability**:

1. **Resolution Advantage (`540 x 960`):**
   - A single `540 x 960` 32-bit RGBA framebuffer is only **`540 × 960 × 4 = 2,073,600` bytes (~1.98 MB)**!
   - Double-buffered software composition with **dirty-rectangle damage tracking** + ARM Cortex-A7 **NEON-optimized blitting** (`pixman` / SDL2 / Skia-CPU / LVGL) pushes only changed pixels, making crisp 2D mobile UI **genuinely viable on CPU alone** while keeping static screens at near-zero CPU usage.
2. **Primary Wayland Target (on Mainline `6.x`):**
   - Use **Wayland** with **`wlroots` (`0.17+` / `0.18+`)** or a purpose-built lightweight C/C++/Rust Wayland compositor (`kinora-shell`) using `libinput` + `seatd`.
   - Start bring-up with **`simpledrm` + `pixman` software renderer** (`WLR_RENDERER=pixman`).
   - Enable **`panfrost` + `exynos-drm` (GLES2)** as an incremental upgrade once DECON/DSIM + Mali power domains are verified stable—zero rewrite of Wayland applications required!
3. **Contingency Target (if Mainline `6.x` Display/Power Blocks Progress and `3.10.x` Fallback is Triggered):**
   - Target **Linux `fbdev` (`/dev/graphics/fb0`)** via a thin backend abstraction (e.g., **SDL2 `kmsdrm`/`fbdev`**, **Qt6 `linuxfb`**, or **LVGL + custom lightweight IPC window manager**).
   - Note: `wlroots` dropped `fbdev` support years ago; therefore, keeping app/UI rendering cleanly separated from the display backend (or using SDL2/Qt6/LVGL which support both Wayland and `linuxfb`) protects UI investment against kernel risk.

---

## 4. Toolkit Evaluation for Kinora-OS Shell & Apps

| Toolkit | RAM per App | Software Rendering Performance | Wayland + `fbdev` Portability | Verdict |
| :--- | :--- | :--- | :--- | :--- |
| **Custom C / LVGL or SDL2 + Cairo/Skia** | **4–12 MB** | **Excellent** (built for 2D embedded/NEON) | Native Wayland, DRM, and `fbdev` | **RECOMMENDED for Shell & Core Embedded Apps** |
| **Qt 6 (Widgets / carefully tuned QML)** | 18–35 MB | Good on `linuxfb`/Wayland-SHM (Widgets great; heavy QML shaders slow without GPU) | Supports Wayland, EGLFS, and `linuxfb` | **Viable Alternative** (prefer C++/Widgets or lean QML without heavy particles/blur) |
| **GTK 4 / Adwaita** | 30–60 MB | Poor without GPU (GL/Vulkan GSK renderers assume modern GPU) | Wayland-only | **NOT RECOMMENDED** |
| **Electron / Chromium / WebView** | 150–400+ MB | Unusable on 1 GB RAM | Heavy | **REJECTED** |

---

## 5. Display Power & AMOLED Considerations

- **Screen Blanking / DPMS:** On AMOLED panels (`SDC_410002`), leaving the panel powered on with black pixels still drains display driver IC power and risks burn-in. Full MIPI-DSI sleep (`LP11` / panel `SLEEP_IN`) and sysfs backlight control (`/sys/devices/14800000.dsim/backlight/panel/brightness`) are **mandatory** before any daily-driver milestone (`v0.7.0+`).
- **True-Black AMOLED Palette:** Designing Kinora-OS around `#000000` / deep charcoal surfaces significantly reduces Super AMOLED emissive power draw and improves perceived contrast on a `234 ppi` PenTile/RGB subpixel matrix.
