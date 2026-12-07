# Target Hardware Assessment — Samsung Galaxy J2 (`SM-J200G`)

**Document Status:** `RESEARCH IN PROGRESS`  
**Target Model:** Samsung Galaxy J2 `SM-J200G` / `SM-J200G/DS`  
**Verified Codenames:** `j2elte` (Samsung OSRC/TWRP), `j2lte` / `j2ltedd` (LineageOS / Device Info HW), `universal3475` (SoC board platform)  

> **Verification Policy:** Every component below separates **verified evidence** from **unverified details** that require physical inspection (`/proc/device-tree`, `/sys`, `dmesg`, stock `boot.img`/PIT extraction) on the developer's actual `SM-J200G` unit.

---

## 1. Executive Hardware Summary

| Attribute | Verified Specification | Source / Confidence |
| :--- | :--- | :--- |
| **SoC** | Samsung Exynos 3 Quad (`Exynos 3475`, 28nm, `universal3475`) | Wikipedia, DeviceSpecifications, `deviceinfohw.ru` (`j2ltedd`) — **HIGH** |
| **CPU** | 4x ARM Cortex-A7 (`r0p3`), ARMv7-A (32-bit) with VFPv4 + NEON, 403 MHz – 1.3 GHz | `deviceinfohw.ru` (`SM-J200G`), Wikipedia — **HIGH** |
| **GPU** | ARM Mali-T720 MP1 (Midgard v4), 160 – 667 MHz, OpenGL ES 3.1 (vendor blob) | `deviceinfohw.ru` (`SM-J200G`), Notebookcheck — **HIGH** |
| **RAM** | 1 GB LPDDR3 (exact kernel-usable total after reserved regions: **UNVERIFIED**) | PhoneArena, `deviceinfohw.ru` — **HIGH (nominal)** |
| **Internal Storage** | 8 GB eMMC (observed `Samsung FN62MB` on `SM-J200G`, `13540000.dwmmc0`) + MicroSDXC | `deviceinfohw.ru`, XDA/GitHub `universal3475` — **HIGH** |
| **Display** | 4.7-inch Super AMOLED, 540 x 960 (qHD, ~234 ppi), Exynos DECON + DSIM (`14800000.dsim`), LCM `SDC_410002` | `deviceinfohw.ru`, GitHub `exynos3475` — **HIGH** |
| **Touchscreen** | Zinitix `bt532_ts_device` (`zinitix,bt532` over I²C) | `deviceinfohw.ru` (`SM-J200G`) — **HIGH** (batch variants possible, verify on unit) |
| **Stock Kernel** | Linux `3.10.9` (Android 5.1.1 TouchWiz, OSRC `SM-J200G_SWA_LL_Opensource`) | `deviceinfohw.ru`, Samsung OSRC — **HIGH** |
| **PMIC / Charging** | Silicon Mitus `SM5703` (charger/MFD/fuelgauge) + Samsung `S2MPU03` PMIC | `deviceinfohw.ru` (`SM5703`), schematic/board references (`S2MPU03`) — **MEDIUM-HIGH** |
| **Connectivity** | Broadcom `BCM43xx` (`BCM4343x` / `bcmdhd`) Wi-Fi 802.11 b/g/n + BT 4.1 | `deviceinfohw.ru`, `exynos3475` device trees — **MEDIUM-HIGH** |
| **Audio** | `Universal3475I2` (`cod3022x` / `s2801x` codec family referenced in Exynos 3475 trees) | `deviceinfohw.ru` (`Universal3475I2`), search references — **MEDIUM** |
| **Cameras** | Rear 5 MP AF + LED flash, Front 2 MP (`s5k4ec`, `db8221a_soc`, `sr200_soc`) | `deviceinfohw.ru` (`SM-J200G`) — **HIGH** |
| **Sensors** | Accelerometer (`k2hh-i2c`), ALS/Proximity (`cm36672p`). **No gyroscope or magnetometer.** | `deviceinfohw.ru`, PhoneArena/Wikipedia — **HIGH** |

---

## 2. Detailed Subsystem Audit

### 2.1 SoC, CPU, and Instruction Set
- **What is known:** Samsung Exynos 3475 (`S5CP444` / `universal3475`), 28nm fabrication, quad-core 32-bit ARM Cortex-A7 (`ARMv7-A`, `r0p3`) clocked from `403 MHz` to `1.3 GHz` with hardware VFPv4 floating point and NEON SIMD.
- **Evidence & Source:** `deviceinfohw.ru` dump for `SM-J200G (j2ltedd)`; Wikipedia/DeviceSpecifications; `Exynos3475/android_device_samsung_universal3475-common` (`TARGET_ARCH := arm`, `TARGET_ARCH_VARIANT := armv7-a-neon`, `TARGET_CPU_VARIANT := cortex-a7`).
- **Current Linux support:**
  - *Downstream 3.10.x:* Full SMP, cpufreq, and power domains via Samsung BSP (`Exynos3475/android_kernel_samsung_exynos3475`, `TeamWin/android_kernel_samsung_j2lte`).
  - *Mainline Linux (`git.kernel.org`):* **Not mainlined upstream** (`site:git.kernel.org "exynos3475"` returns 0 matches). Community out-of-tree mainline branch by Ivaylo Ivanov (`ivoszbg`, e.g., `v6.10-rc7-exynos3475`, tracked on `nura.eco`) brings up SMP, clocks (partial), pinctrl/GPIO, UART, and I²C.
- **Required implementation work:** Validate CPUfreq opp tables and idle states (`cpuidle`) on chosen kernel track; compile all userspace for `armv7-a` hard-float (`arm-linux-gnueabihf` / Alpine `armv7`, **not** Alpine `armhf` which targets ARMv6).
- **Technical limitations:** 32-bit address space (no 64-bit `aarch64` support); modest single-thread IPC; thermal/power throttling under sustained 4-core load.
- **Testing requirements:** Verify all 4 cores online (`nproc`, `/sys/devices/system/cpu/`), cpufreq transitions (`403 MHz`–`1.3 GHz`), and stability under `stress-ng`.

### 2.2 Memory (RAM)
- **What is known:** 1 GB LPDDR3 SDRAM.
- **Evidence & Source:** PhoneArena, Wikipedia, `deviceinfohw.ru` (`1 GB`).
- **Unverified details:** Exact Linux-visible `MemTotal` (typically ~850–920 MB after bootloader, baseband/Shannon modem carveouts, and framebuffer/DMA reservations) must be read from `/proc/meminfo` on a booted kernel.
- **Current Linux support:** Supported once bootloader passes memory DT nodes (`/memory`).
- **Required implementation work:** Configure CMA (Contiguous Memory Allocator) carefully so graphics/framebuffer reservations do not starve userspace; enable `zRAM` (`lz4` or `zstd`) in kernel and userspace init.
- **Technical limitations:** Severe OOM risk with modern browsers, Electron, GTK4/WebKitGTK, or bloated desktop environments.
- **Testing requirements:** Measure `MemTotal`, `MemAvailable`, kernel slab footprint, and OOM threshold under UI + multi-app load.

### 2.3 Internal Storage & MicroSD
- **What is known:** 8 GB eMMC internal flash (Samsung `FN62MB` observed on `SM-J200G`), connected via Synopsys DesignWare MMC controller (`13540000.dwmmc0` -> `/dev/block/mmcblk0`). Dedicated MicroSDXC slot (up to 128 GB, secondary `dwmmc` controller).
- **Evidence & Source:** `deviceinfohw.ru` (`Samsung FN62MB`), `universal3475` `fstab`/XDA paths (`/dev/block/platform/13540000.dwmmc0/by-name/`).
- **Current Linux support:**
  - *Downstream 3.10:* Full eMMC and MicroSD support via `dw_mmc-exynos`.
  - *Mainline (`ivoszbg` / `nura.eco`):* Storage (MMC/SD) reported working (`Y`).
- **Required implementation work:** Inspect exact GPT/PIT partition table on `SM-J200G` (do not assume partition indices); test MicroSD boot/rootfs mounting so early Kinora-OS testing can keep stock partitions intact if desired.
- **Technical limitations:** Old eMMC 4.5/5.0 sequential/random write speeds and finite flash wear; 8 GB total capacity leaves limited space after Android partitions unless repartitioned or running rootfs on `USERDATA`/MicroSD.
- **Testing requirements:** `lsblk`, `parted -l` (read-only), `hdparm`/`fio` read-write throughput, `fstrim` support check.

### 2.4 GPU & Display Pipeline
- **What is known:**
  - **Display Panel:** 4.7-inch Super AMOLED, `540 x 960` (qHD, ~234 ppi). `deviceinfohw.ru` reports LCM `SDC_410002` (Samsung Display Co. panel). Exynos DECON (Display and Enhancement Controller) + MIPI-DSI (`14800000.dsim`). Backlight sysfs path observed in Exynos 3475 trees: `/sys/devices/14800000.dsim/backlight/panel/brightness`. Panel driver IC candidates in Samsung Exynos 3475 trees include `s6e88a0`, `ea8061`, `ea8064`, `s6d7aa0` — **exact panel IC string for `SDC_410002` on `SM-J200G` must be verified in Samsung OSRC kernel source**.
  - **GPU:** ARM Mali-T720 MP1 (single shader core, Midgard v4), clocked `160–667 MHz`.
- **Evidence & Source:** `deviceinfohw.ru`, GitHub `exynos3475` backlight/panel commits, `nura.eco` Exynos 3475 status, Mesa Panfrost documentation.
- **Current Linux support:**
  - *Downstream 3.10:* Uses Samsung legacy `fbdev`/DECON (`drivers/video/fbdev/exynos/`) and proprietary `mali_kbase` kernel driver. No mainline DRM/KMS (`exynos-drm`) or Panfrost support on 3.10.
  - *Mainline (`ivoszbg` / `nura.eco`):* Display and GPU marked **Partial (`P`)** on Exynos 3475. Typically boots with `simple-framebuffer` (`simpledrm`) inherited from S-Boot initialization; native `exynos-drm` DECON + DSIM + panel driver (`SDC_410002`) requires custom DT/driver plumbing. GPU (Mali-T720) is supported by upstream `panfrost` in Linux + Mesa (`kmsro`), but **requires a working DRM/KMS display driver (or `panfrost` + `simpledrm` render-only pairing, if configured) and proper Exynos 3475 GPU clocks/power domains/IOMMU**.
- **Required implementation work:** Extract exact panel init sequence from Samsung OSRC 3.10 kernel (`drivers/video/exynos/decon_3475/` or `panels/`); decide between `simpledrm`/`fbdev` software path vs porting DECON+DSIM+Panfrost to 6.x.
- **Technical limitations:** Single-core Mali-T720 MP1 has low fill-rate and NO Vulkan support. On `simpledrm`/`fbdev`, panel sleep/wake (DPMS/blanking) and brightness control may not work without DSIM panel driver hooks.
- **Testing requirements:** Verify framebuffer format (ARGB8888/XRGB8888, stride, refresh rate), backlight brightness sysfs control, and blank/unblank cycle without panel lockup.

### 2.5 Touchscreen & Hardware Input
- **What is known:**
  - **Touchscreen:** `bt532_ts_device` — Zinitix BT532 capacitive touch controller over I²C (`deviceinfohw.ru` on `SM-J200G`).
  - **Physical Buttons:** Power, Volume Up, Volume Down, physical Home button (`gpio_keys` driver).
  - **Capacitive Touch Keys:** Back and Recents keys flanking Home (`sec_touchkey_driver` on `SM-J200G`; Samsung Exynos 3475 trees reference Coreriver `tc300k` / ABOV touchkey ICs — exact IC on `SM-J200G` **UNVERIFIED** until `i2cdetect` / OSRC inspection).
- **Evidence & Source:** `deviceinfohw.ru` (`bt532_ts_device`, `sec_touchkey_driver`), mainline Linux `drivers/input/touchscreen/zinitix.c` (`zinitix,bt532` binding), `Exynos3475` `gpio_keys.kl` / `sec_touchkey.kl`.
- **Current Linux support:**
  - *Touchscreen:* **Excellent upstream potential!** Mainline Linux already contains `drivers/input/touchscreen/zinitix.c` with explicit `zinitix,bt532` compatible string; only DT node (I²C bus, interrupt GPIO, reset GPIO, VDD/AVDD regulators, X/Y resolution `540x960`) is needed once I²C works.
  - *GPIO Keys:* Standard mainline `gpio-keys` driver.
  - *Touchkeys:* `sec_touchkey` (`tc300k` / ABOV) has **no mainline driver**; requires downstream port or custom simple I²C input driver (or software gesture navigation fallback).
- **Required implementation work:** Extract I²C addresses, IRQ pins, and regulator bindings from stock DT/OSRC; verify whether `SM-J200G` shipped with any second-source touch IC besides BT532.
- **Technical limitations:** Incorrect touchkey mapping or missing touch regulator power-down during suspend wastes battery.
- **Testing requirements:** `evtest` / `libinput debug-events` verifying 5-point multi-touch coordinates (`0..539`, `0..959`), wake/sleep behavior, and all physical + capacitive buttons.

### 2.6 Battery, PMIC, and Charging
- **What is known:** 2000 mAh removable Li-Ion battery. `deviceinfohw.ru` detects `SM5703` (Silicon Mitus MFD / charger / fuelgauge / flash LED driver). Board/schematic references for Exynos 3475 also identify `S2MPU03` as the main Samsung SoC PMIC (buck/LDO voltage rails).
- **Evidence & Source:** `deviceinfohw.ru` (`SM5703`), Samsung Exynos 3475 schematic/parts sources (`S2MPU03`).
- **Current Linux support:**
  - *Downstream 3.10:* Full `s2mpu03` PMIC + `sm5703` MFD/charger/fuelgauge support.
  - *Mainline Linux:* **Major gap.** `S2MPU03` and `SM5703` lack complete upstream mainline Linux drivers (`S2MPS11`/`S2MPS14` exist upstream, not `S2MPU03`/`SM5703`). Without PMIC/charger drivers, mainline kernels rely on S-Boot pre-configured rails and cannot dynamically scale voltages, cleanly read battery percentage (`power_supply`), or control USB charging safely!
- **Required implementation work:** Either port/write minimal `s2mpu03` regulator + `sm5703` fuelgauge/charger drivers for mainline, or use downstream 3.10 kernel where power management works out of the box.
- **Technical limitations:** **Safety critical:** Running without thermal/charge monitoring can cause inaccurate battery reporting or unsafe charging states.
- **Testing requirements:** Verify `/sys/class/power_supply/*` (`capacity`, `voltage_now`, `current_now`, `status`, `temp`) and USB plug/unplug charging current.

### 2.7 Wi-Fi, Bluetooth, USB, and Cellular Modem
- **What is known:**
  - **Wi-Fi & Bluetooth:** Broadcom `BCM43xx` (`deviceinfohw.ru`), referenced in `universal3475` trees as `BCM4343x` (e.g., `BCM43430`/`BCM43438`, 802.11 b/g/n + BT 4.1) using SDIO (`bcmdhd` downstream / `brcmfmac` mainline) + HCI UART (`hci_bcm`). Exact Broadcom chip ID and `/efs/wifi/.mac.info` / NVRAM path **UNVERIFIED** on unit.
  - **USB:** Micro-USB 2.0 OTG/Device (likely `dwc2` or `s3c-hsotg` + `sm5703` MUIC). On `nura.eco`, Exynos 3475 mainline USB is explicitly listed as **Not working (`N`)**.
  - **Cellular Modem:** Integrated Samsung **Shannon** LTE modem (Exynos ModAP 3475).
- **Evidence & Source:** `deviceinfohw.ru`, `nura.eco` Exynos 3475 status table, `Exynos3475` device trees.
- **Current Linux support:**
  - *Downstream 3.10:* Wi-Fi (`bcmdhd`), BT, and USB gadget (ADB/MTP/RNDIS) work with proprietary Broadcom firmware blobs (`nvram_net.txt`, `fw_bcmdhd.bin`, `.hcd`).
  - *Mainline:* Wi-Fi via `brcmfmac` + `brcm` firmware blobs is feasible *if* SDIO controller + PMIC clocks + GPIO wake pins are wired in DT; USB currently missing (`N`) in `nura.eco` Exynos 3475 status; **Cellular modem is effectively unsupported** on pure open-source Linux (closed Shannon protocol/firmware + Android RIL dependency).
- **Required implementation work:** Extract Wi-Fi/BT firmware and NVRAM calibration from stock `SYSTEM`/`EFS` partition (never distribute proprietary firmware illegally in public repos—provide an extraction script); bring up USB gadget (`g_ether`/CDC-ECM) for developer SSH access.
- **Technical limitations:** No cellular calls/SMS/LTE data in initial Kinora-OS releases; USB debugging blocked on mainline until USB PHY/controller driver is fixed.
- **Testing requirements:** SSH over USB RNDIS/ECM, Wi-Fi scan/association (`iw`/`iwd`), Bluetooth scan (`bluetoothctl`), MAC address persistence.

### 2.8 Audio, Cameras, and Sensors
- **What is known:**
  - **Audio:** `Universal3475I2` (`deviceinfohw.ru`); Exynos 3475 references `cod3022x` / `s2801x` audio blocks. Exact codec/routing **UNVERIFIED** on unit.
  - **Cameras:** Rear 5 MP AF (`s5k4ec` / `db8221a_soc`?), Front 2 MP (`sr200_soc`) (`deviceinfohw.ru`).
  - **Sensors:** Accelerometer `k2hh-i2c` (STMicro K2HH), Proximity/ALS `cm36672p` (Capella CM36672P). **No gyroscope, no compass/magnetometer.**
- **Current Linux support:**
  - *Downstream 3.10:* ALSA/TinyALSA audio, V4L2/FIMC proprietary Samsung camera HAL, and Samsung sensor sysfs/IIO drivers exist.
  - *Mainline:* Audio and camera marked **Not working (`N`)** on `nura.eco`. Sensors (`k2hh`, `cm36672p`) would need IIO/input drivers + DT wiring.
- **Required implementation work:** Defer camera and full audio routing to later milestones (`v0.7.0+`); evaluate `k2hh` orientation support for screen rotation.
- **Technical limitations:** Without Android camera blobs/HAL, V4L2 camera bring-up on Exynos 3475 ISPs is extremely complex and low-priority for initial OS bring-up.

---

## 3. Summary of Missing / Unverified Hardware Data

Before writing device-specific code, inspect a physical `SM-J200G` (via stock Android/TWRP `adb shell`) to verify:
1. Exact `MemTotal` in `/proc/meminfo`.
2. Exact partition table (`cat /proc/partitions` and `ls -la /dev/block/platform/13540000.dwmmc0/by-name/`).
3. Exact display panel IC (`cat /sys/class/lcd/panel/lcd_type` or `dmesg | grep -i decon`).
4. Exact touchkey IC & touchscreen firmware/IRQ (`cat /proc/bus/input/devices` and `/sys/class/sec/`).
5. Exact Broadcom Wi-Fi/BT chip revision (`dmesg | grep -i bcm` / `/system/etc/wifi/`).
6. Exact audio codec (`cat /proc/asound/cards`).
7. Exact stock kernel command line (`cat /proc/cmdline`) and `boot.img` offsets.
