# Kernel Convergence Research & Implementation Plan (`SM-J200G` / `Exynos 3475`)

**Status:** `RESEARCH IN PROGRESS (Pre-Hardware Dump)`  
**Governing ADR:** [ADR-0001](../docs/architecture/ADR-0001-kernel-and-ui-architecture.md)  
**Gate Criteria:** [GATE_CHECKLIST.md](GATE_CHECKLIST.md)

---

## 1. Subsystem Implementation Blueprint Across Stage A -> Stage B

### 1.1 Display & AMOLED Power (`SDC_410002` / DECON + `14800000.dsim`)
- **Stage A (`3.10.x` Oracle):** Extract the exact panel driver (`ea8061` / `s6e88a0` / `s6d7aa0` candidate matching `SDC_410002`) from Samsung OSRC (`drivers/video/exynos/decon_3475/`), including:
  - Power-on regulator sequence (`VDD3` 1.8V / `VCI` 3.0V) and reset GPIO timing (`msleep`).
  - Exact MIPI-DSI DCS init packets, `SLEEP_IN` (`0x10`) / `DISPLAY_OFF` (`0x28`) / `DISPLAY_ON` (`0x29`) / `SLEEP_OUT` (`0x11`), and `ELVSS`/`ACL` brightness LUT (`0..255`).
- **Stage B (`6.x` Mainline):**
  - Initial boot uses `simple-framebuffer` (`simpledrm`) inherited from `S-Boot` via `uniLoader` — sufficient for `libkinora-ui` DRM dumb-buffer scanout (`540×960` confirmed), **but lacks DPMS sleep & backlight**.
  - Daily-driver requirement: implement a `drm_panel` driver (`drivers/gpu/drm/panel/panel-samsung-j2lte-amoled.c`) bound to Exynos MIPI-DSI (`exynos-drm` DSIM) + `backlight_device` so `kinora-powerd` `SCREEN_OFF` truly puts `SDC_410002` into MIPI-DSI sleep.

### 1.2 Battery Safety & PMIC (`SM5703` + `S2MPU03`)
- **Verified Mainline Status:**
  - `SM5703` MFD/regulator patches (`Markuss Broks`) appeared around Linux 5.19 and were later **reverted/removed** ahead of Linux 6.12 due to unresolved subsystem dependencies.
  - `S2MPU03` PMIC lacks full upstream MFD/regulator support in mainline `git.kernel.org`.
- **Stage B Minimal Safety Implementation Requirement:**
  - Before any battery-powered or USB-charging test on `6.x`, forward-port from `3.10.x` / out-of-tree patches:
    1. Minimal `sm5703` I²C fuelgauge + charger telemetry (`power_supply` properties: `status`, `capacity`, `voltage_now`, `current_now`, `temp`).
    2. Hardware charge-current / thermal guard (`>= 45.0 °C` throttle).
  - Until verified, `kinora-powerd` enforces `safety=UNVERIFIED_TELEMETRY` and blocks `performance` CPU profiles.

### 1.3 Touchscreen (`zinitix,bt532`) & Keys
- **Mainline Advantage:** `drivers/input/touchscreen/zinitix.c` already exists in Linux 6.x with `compatible = "zinitix,bt532"`.
- **Action Required After Stock Dump:** Fill exact I²C controller node, `reg`, `interrupts` GPIO, and supply phandles in [kernel/dts/exynos3475-j2lte-kinora.dtsi](dts/exynos3475-j2lte-kinora.dtsi).
- **Capacitive Touchkeys (`sec_touchkey`):** Unmapped on `6.x`; `kinora-shell` already provides a permanent touch navigation bar (`Back` / `Home` / `Apps`) at `y=912..960`.

### 1.4 USB Gadget & Wi-Fi (`dwc2`, `brcmfmac`)
- **USB (`N` on `nura.eco`):** Verify Exynos 3475 USB2 PHY clock/regulator bindings and `SM5703` MUIC cable detection so `usb_gadget` ConfigFS (`ecm.usb0`) works on `6.x`.
- **Wi-Fi (`BCM4343x`):** Requires `dwmmc` SDIO slot + `S2MPU03` 32.768 kHz sleep clock + `WL_REG_ON` GPIO + user-extracted firmware (`board/samsung-j200g/extract-firmware.sh`).

---

## 2. Hard-Lock Decision Timeline

- If Stage B (`6.x` + `uniLoader`) passes all 3 gates in [GATE_CHECKLIST.md](GATE_CHECKLIST.md) (Debug shell, `SM5703` battery safety, AMOLED DPMS/backlight), lock **Linux 6.x** before `v0.4.0`.
- If `SM5703` charging safety or USB/DECON stalls beyond the bring-up window, lock **Hardened Downstream `3.10.x`** (`musl` + OpenRC + `libkinora-ui` `fbdev` backend, zero `libhybris`, zero `systemd`).
