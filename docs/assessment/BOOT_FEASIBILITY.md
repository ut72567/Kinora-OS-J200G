# Boot Feasibility & Hardware Integration — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Target Device:** Samsung Galaxy J2 `SM-J200G` (`j2elte` / `j2lte`, Exynos 3475)  
**Safety Policy:** **Zero automatic flashing. Zero bootloader modification. Never reuse Whyred (`SDM636`) or Spreadtrum (`SM-J200H`) boot configs.**

---

## 1. Samsung `SM-J200G` Boot Chain Overview

Samsung Exynos devices do **not** use Android `fastboot` or standard U-Boot out of the box. The verified boot sequence on `SM-J200G` is:

1. **BL1 / iROM (SoC Mask ROM)** -> initializes SRAM and loads `S-Boot` (`BOTA0`/`BOTA1` / `BL` partitions).
2. **S-Boot (Samsung Proprietary Bootloader)** -> initializes LPDDR3 DRAM, `S2MPU03` PMIC rails, eMMC (`13540000.dwmmc0`), and the MIPI-DSI AMOLED display (`14800000.dsim`) for splash/Download Mode.
   - **Download Mode (Odin Mode):** Entered via `Volume Down + Home + Power`, confirmed with `Volume Up`. Accepts firmware via Samsung Odin (Windows) or open-source **Heimdall** (Linux USB protocol).
   - **Recovery Boot:** `Volume Up + Home + Power` loads the `RECOVERY` partition.
   - **Normal Boot:** Loads the `BOOT` partition (`boot.img`), verifies trailing `SEANDROIDENFORCE` marker, parses the Device Tree (`dt.img` via `dtbhtoolExynos`), injects bootloader ATAGs/DT nodes (memory, cmdline, serial, LCD type), and jumps to the kernel image.

---

## 2. Boot Image Format & Memory Layout

From `Exynos3475/android_device_samsung_universal3475-common` / `j2lte` `BoardConfig.mk` and Samsung `mkbootimg` documentation:

| Parameter | Observed Value (Exynos 3475 / `j2lte`) | Verification Status |
| :--- | :--- | :--- |
| **Boot Header Format** | Legacy Android `boot.img` v0 (`ANDROID!` magic) | **VERIFIED** (Samsung Lollipop / LineageOS `j2lte`) |
| **Page Size** | `2048` bytes (`BOARD_KERNEL_PAGESIZE := 2048`) | **VERIFIED** (`BoardConfig.mk`) |
| **Kernel Base** | `0x10000000` (`BOARD_KERNEL_BASE := 0x10000000`) | **VERIFIED** (`BoardConfig.mk`) |
| **Kernel Offset** | `0x00008000` (`0x10008000` load addr) | **VERIFIED** (`BoardConfig.mk`) |
| **Ramdisk Offset** | `0x01000000` (`0x11000000` load addr) | **VERIFIED** (`BoardConfig.mk`) |
| **Tags / DTB Offset** | `0x00000100` (`0x10000100`) | **VERIFIED** (`BoardConfig.mk`) |
| **Device Tree Format** | Separate `dt.img` packed with `dtbTool` / `dtbhtoolExynos` (for stock S-Boot) | **VERIFIED** (Samsung Exynos 3475 trees) |
| **Security Trailer** | Mandatory 16-byte ASCII `SEANDROIDENFORCE` appended at EOF of `boot.img`/`recovery.img` | **VERIFIED** (missing trailer triggers S-Boot rejection / bootloop) |
| **Kernel Cmdline** | *Must be extracted from physical `SM-J200G` stock `boot.img` or `/proc/cmdline`* | **UNVERIFIED** (do not invent) |

---

## 3. Booting Strategy by Kernel Track

### Track A: Mainline Linux 6.x via `uniLoader` (Recommended Primary)
- **Why S-Boot Breaks Mainline Directly:** Samsung S-Boot expects a vendor `dt.img` table and dynamically patches legacy downstream DT nodes (`/chosen`, `/memory`, panel/board revision properties) that conflict with upstream Linux 6.x Device Trees.
- **How `uniLoader` (`ivoszbg/uniLoader`) Solves This:**
  - `uniLoader` is a minimal ARM second-stage shim compiled as a fake `zImage` inside a standard `SEANDROIDENFORCE`-signed `boot.img`.
  - S-Boot loads `uniLoader` normally using its stock `dt.img` stub.
  - `uniLoader` cleans CPU/MMU/cache state, embeds the real mainline `zImage` + clean `exynos3475-j2lte.dtb` + `initramfs`, and boots the Linux 6.x kernel cleanly without S-Boot mangling the mainline DTB.
- **Compatibility Evidence:** Actively used by Ivaylo Ivanov (`ivoszbg`) on Exynos 3475 (`j2lte`/`j1xlte`) and documented on `nura.eco`.
- **Risks:** `uniLoader` must match exact DRAM memory layout and UART/framebuffer addresses; debugging early panics before USB works requires either `simple-framebuffer` console output or physical **UART over Micro-USB** (Samsung UART resistor jig, typically 619 kΩ / 523 kΩ ID pin — verify SM-J200G MUIC table before building jig).

### Track B: Downstream `3.10.x` Kernel (Direct S-Boot Boot)
- Compiles `zImage` + `exynos3475-j2lte*.dtb` packed via `dtbhtoolExynos` into `dt.img`, packaged with `mkbootimg` + `SEANDROIDENFORCE`.
- **Advantages:** Native S-Boot compatibility, immediate `adb`/USB RNDIS gadget debug shell in initramfs, guaranteed display/PMIC initialization.
- **Disadvantages:** Locks userspace to Linux `3.10` kernel ABI.

---

## 4. Partition Layout & Safe Installation Architecture

### Verified Storage Path
- Primary eMMC block controller: `/dev/block/platform/13540000.dwmmc0/by-name/` (`mmcblk0`).
- Known Samsung `j2lte` Odin/PIT partition names: `BOOT`, `RECOVERY`, `SYSTEM`, `USERDATA`, `CACHE`, `EFS`, `PARAM`, `RADIO` (exact partition numbers `mmcblk0p*` and byte sizes **MUST NOT be assumed** — extract from the official `SM-J200G` `.pit` inside CSC firmware or `/proc/partitions` on the live phone).

### Safe Dual-Option Rootfs Mounting Strategy
To avoid bricking or destroying the stock OS during early bring-up:

1. **Option 1 — MicroSD Card Rootfs (Recommended for Early Testing `v0.1`–`v0.4`):**
   - Flash Kinora-OS `boot.img` only to `RECOVERY` (leaving `BOOT` and `SYSTEM` 100% untouched stock Android!) or boot via `BOOT` after full TWRP backup.
   - Initramfs probes `/dev/mmcblk1p2` (MicroSD `ext4` rootfs) first; if absent, falls back or drops to an initramfs recovery/USB-SSH shell.
   - **Advantage:** Zero risk of corrupting `SYSTEM`/`EFS`; swap MicroSD cards to test new rootfs builds in seconds.
2. **Option 2 — Internal eMMC (`SYSTEM` + `USERDATA`) for Standalone Releases (`v0.5+`):**
   - Mount `/dev/block/platform/13540000.dwmmc0/by-name/SYSTEM` (or `USERDATA` image loop / dedicated partition) as `/` using `initramfs` (`switch_root`).
   - **Never touch `BOTA0`, `BOTA1`, `PARAM`, `RADIO`, or `EFS`**.

---

## 5. Mandatory Pre-Flash Safety Checklist

Before any physical boot test on `SM-J200G`:
1. Confirm exact device model (`SM-J200G`) in Download Mode / Settings / `getprop ro.product.model` (**not** `SM-J200H`).
2. Verify bootloader unlock state (older 2015 Exynos `SM-J200G` units typically allow custom `boot.img`/`recovery.img` once OEM Unlock / reactivation lock is disabled; verify "FRP LOCK: OFF" and "OEM LOCK: OFF" in Download Mode).
3. Download official stock 4-file firmware + PIT for exact `SM-J200G` region so Odin/Heimdall recovery is guaranteed.
4. Boot TWRP and take an off-device backup of **`EFS`**, **`BOOT`**, **`RECOVERY`**, **`RADIO`**, and **`PARAM`** before writing any partition.
5. Test early Kinora-OS kernels on the **`RECOVERY` partition** first (preserving stock Android `BOOT` + `SYSTEM` as an instant fallback).

---

## 6. Boot Feasibility Verdict

**Verdict: FEASIBLE (HIGH CONFIDENCE for kernel boot; MEDIUM CONFIDENCE for mainline `6.x` early debug without UART/USB).**  
Booting a custom Linux `initramfs` on `SM-J200G` via Odin/Heimdall is well-proven by TWRP and LineageOS ports (`Exynos3475/android_device_samsung_j2lte`). Booting mainline `6.x` via `uniLoader` is proven in principle by `ivoszbg`, with the primary operational risk being blind debugging if `simple-framebuffer` or USB gadget fails on first attempt.
