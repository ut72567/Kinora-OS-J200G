# Build Infrastructure & Repository Architecture — Kinora-OS J200G

**Document Status:** `RESEARCH IN PROGRESS`  
**Target Artifact Architecture:** `armv7` (`arm-linux-gnueabihf`, Cortex-A7 NEON)  

---

## 1. Inspected Build Environment Audit

The current host workspace (`/workspace/kinora-os-j2elte-complete`) was directly inspected via shell commands on `2026-12-07`:

### 1.1 Host Hardware & OS
| Component | Observed Value | Assessment |
| :--- | :--- | :--- |
| **Host OS** | Ubuntu `20.04.6 LTS` (Focal Fossa) in containerized/proot environment (`Linux kali 4.14.256` host kernel) | Functional for cross-compilation, but Ubuntu 20.04 packages are aging (`gcc 9.4.0`). |
| **Host Architecture** | `aarch64` (64-bit ARM) | Cross-compiles to 32-bit ARM (`arm-linux-gnueabihf-gcc`) and can execute/chroot `armv7` via `qemu-arm-static` (or native 32-bit compat if host kernel allows). |
| **CPU Cores** | `8` cores (`nproc = 8`) | Good parallelism, **subject to RAM constraints below**. |
| **RAM & Swap** | **`3.6 GiB` total RAM** (`~489 MiB` available at check time) + `2.0 GiB` swap (`467 MiB` free) | **CRITICAL CONSTRAINT:** Low available RAM (`< 1 GB` headroom) prohibits `-j8` C++ / Mesa / Qt builds (will OOM). Cap build jobs at **`-j2` or `-j3`**! |
| **Disk Space** | `49 GiB` total, **`15 GiB` available** on `/workspace/kinora-os-j2elte-complete` | Sufficient for kernel + Alpine `armv7` rootfs + custom C/SDL2 UI (~3–5 GB), **insufficient** for full AOSP/Yocto/Chromium/Qt6 full-from-source builds! |

### 1.2 Installed vs Missing Build Tools
- **Present (`which` verified):**
  - Compilers & Binutils: `gcc (9.4.0)`, `arm-linux-gnueabihf-gcc (9.4.0)`, `aarch64-linux-gnu-gcc`
  - Kernel & Build Tools: `make`, `flex`, `bison`, `bc`, `dtc` (Device Tree Compiler), `python3`
  - Image & Rootfs Tools: `cpio`, `xz`, `zstd`, `mkfs.ext4`, `qemu-arm-static`, `git`
- **Missing (Must be installed or handled in CI):**
  - `gh` (GitHub CLI) — **Not installed**
  - `lz4`, `lzop` — **Not installed** (needed if kernel/initramfs uses `lz4`/`lzo`)
  - `mkbootimg` / `abootimg` / `dtbhtoolExynos` — **Not installed** (must be built from source or installed via Python `mkbootimg`)
  - `heimdall` / `fastboot` — **Not installed** (flashing happens on the developer's local workstation with USB access to the phone, not inside the cloud/sandbox workspace)
  - `docker` — **Not installed** (expected in containerized proot environment)
- **Network Observation:** Direct `curl` from the sandbox shell returned empty/timed out; package downloads or CI builds requiring network access will need to happen either in an un-sandboxed build environment or GitHub Actions runners.

---

## 2. Build Strategy Decision

| Strategy | Description | Pros | Cons | Verdict |
| :--- | :--- | :--- | :--- | :--- |
| **Hybrid Cross-Compile + Alpine `armv7` Rootfs Assembly + GitHub Actions CI** | Cross-compile kernel, `uniLoader`, and custom Kinora C/C++ binaries using `arm-linux-gnueabihf-gcc` (or `musl` cross-toolchain); assemble rootfs from Alpine `armv7` minirootfs + `qemu-arm-static`/CI; mirror reproducible workflow in GitHub Actions (`ubuntu-24.04`). | Fits inside `3.6 GiB` RAM / `15 GiB` disk locally; fast incremental builds (`-j2`); offloads heavy builds (Mesa/Wayland/full rootfs images) to free GitHub Actions runners (7 GB RAM, 14+ GB SSD). | Requires maintaining a `musl` cross-toolchain (e.g., `arm-linux-musleabihf` or Alpine SDK container in CI) so binaries don't accidentally link `glibc` against an Alpine `musl` rootfs! | **RECOMMENDED** |
| **Local On-Host Native Build Only** | Compile everything locally inside Ubuntu 20.04 sandbox. | Zero external dependency. | Local `arm-linux-gnueabihf-gcc` targets **`glibc`**, NOT Alpine **`musl`**; `489 MiB` free RAM risks OOM on large C++ links; no outbound shell network observed for `apt`/`apk`. | **NOT SUFFICIENT ALONE** |
| **Full Yocto / Buildroot From-Scratch** | Build entire toolchain + kernel + userspace from source locally. | Total control. | Exceeds `15 GiB` disk & `3.6 GiB` RAM limits (Yocto needs 50–100+ GB disk and 16+ GB RAM). | **REJECTED for this environment** |

### Critical ABI Warning (`glibc` vs `musl`)
If Alpine Linux `armv7` (`musl`) is chosen for the rootfs, **binaries compiled with Ubuntu's `arm-linux-gnueabihf-gcc` (`glibc`) will NOT run on Alpine unless statically linked or compiled with a `musl` cross-toolchain (`arm-linux-musleabihf-gcc` / Alpine `abuild` in CI)!**  
Build scripts must enforce a single unified ABI across kernel initramfs tools and userspace.

---

## 3. Reproducible Build Pipeline & Caching

1. **Docker / Containerized Build Env (for developer PC & GitHub Actions):**
   - `alpine:edge` or `alpine:3.21` (`--platform=linux/arm/v7` via QEMU binfmt or native x86_64 Alpine cross-compile container with `abuild` + `ccache`).
   - Kernel cross-compile container: Debian/Ubuntu + `gcc-arm-linux-gnueabihf` (for Linux 6.x) or compatible legacy GCC (`4.9`–`7.x`) if compiling downstream `3.10.x` (modern GCC 9+ often fails to compile Linux 3.10 without `-Wno-error` and compiler-header patches!).
2. **Artifact Separation & Caching:**
   - Source tree never stores `.o`, `zImage`, `.dtb`, `boot.img`, or `rootfs.img` binaries.
   - All outputs go into an ignored `build/` or `out/` directory (`out/kernel/`, `out/boot.img`, `out/rootfs.ext4`, `out/SHA256SUMS`).
   - Use `ccache` for kernel/UI rebuilds.

---

## 4. Proposed GitHub Repository Structure (`Kinora-OS-J200G`)

*(Pending developer authorization before creation)*

```text
Kinora-OS-J200G/
├── README.md
├── LICENSE
├── CHANGELOG.md
├── CONTRIBUTING.md
├── docs/
│   ├── assessment/          # These 10 technical assessment documents
│   ├── architecture/
│   ├── hardware/
│   ├── boot/
│   ├── graphics/
│   ├── ui/
│   ├── testing/
│   └── releases/
├── board/
│   └── samsung-j200g/       # Board config, PIT/partition docs, DT overlays, firmware extraction guide
├── boot/
│   ├── initramfs/           # Init script, busybox/musl static init, USB debug shell
│   ├── mkbootimg/           # Samsung boot.img + SEANDROIDENFORCE + uniLoader packaging
│   └── uniloader/           # Submodule / config for uniLoader (Mainline track)
├── kernel/
│   ├── configs/             # exynos3475_kinora_defconfig (6.x & 3.10 reference)
│   └── patches/             # Clean patch series (keep large kernel source external/submoduled)
├── rootfs/
│   ├── alpine-armv7/        # Package lists, OpenRC services, sysctl, fstab, udev rules
│   └── overlay/             # /etc/kinora/, themes, fonts
├── system/
│   ├── powerd/              # kinora-powerd
│   └── netd/                # Lightweight network/hardware bridge
├── compositor/              # kinora-shell / Wayland or abstracted display compositor
├── ui/
│   └── libkinora-ui/        # Shared lightweight Kinora widget & motion library
├── applications/
│   ├── settings/
│   ├── files/
│   ├── terminal/
│   ├── sysinfo/
│   ├── editor/
│   └── storage/
├── scripts/
│   ├── build-kernel.sh
│   ├── build-bootimg.sh
│   ├── build-rootfs.sh
│   └── verify-env.sh
├── tests/                   # Host unit tests, headless UI smoke tests, device check scripts
└── .github/
    └── workflows/           # CI build verification (kernel, userspace, shell tests)
```
