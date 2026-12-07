# Kernel Convergence Gate Checklist — Kinora-OS J200G

Per [ADR-0001](../docs/architecture/ADR-0001-kernel-and-ui-architecture.md), Kinora-OS executes a **3-Stage Kernel Convergence** and locks **one production kernel** before `v0.4.0`.

## Stage A — Downstream `3.10.x` Hardware Oracle (Phase 0 -> `v0.2.0`)
- [ ] Stock `SM-J200G` verified (`FRP LOCK: OFF`, `OEM LOCK: OFF`, TWRP off-device backup of `EFS`, `BOOT`, `RECOVERY`, `RADIO`, `PARAM`).
- [ ] `board/samsung-j200g/inspect-stock.sh` executed read-only; `MemTotal`, `cmdline`, PIT, `SDC_410002` panel ID, `bt532` + `sec_touchkey` I²C details, and Broadcom Wi-Fi chip ID documented.
- [ ] Reference `3.10.x` `initramfs` booted on `RECOVERY` + MicroSD rootfs (`/dev/mmcblk1p2`), confirming Alpine `armv7` OpenRC + `libkinora-ui` `fbdev` rendering.

## Stage B — Mainline `6.x` (`ivoszbg/exynos3475` + `uniLoader`) Gate (`v0.2.0` -> `v0.3.0`)
Mainline `6.x` is locked as the production kernel **if and only if** all three mandatory gates pass:

1. **Observability / Debug Gate:** Interactive root shell accessible over USB gadget (`g_ether`/`ecm`) or verified Wi-Fi/UART.
2. **Battery Safety Gate (NON-NEGOTIABLE):** `/sys/class/power_supply/*` reports valid voltage, percentage/fuelgauge, temperature, and safe USB charge-current control (`SM5703` + `S2MPU03` verified).
3. **AMOLED Display Power Gate:** Working backlight brightness control and MIPI-DSI panel blank/sleep/wake (`SDC_410002` DPMS) without panel lockup or burn-in drain.

## Stage C — Hard Lock Decision (Before `v0.4.0`)
- **All 3 gates pass:** Lock **Mainline Linux 6.x**; move `kinora-shell` to DRM/Wayland primary.
- **Any gate blocks beyond bring-up window:** Lock **Hardened Downstream `3.10.x`** (`musl` + OpenRC + `fbdev`, zero `libhybris`, zero `systemd`) for `v1.0.0`, and defer `6.x` to a separate `v2.0` R&D branch.
