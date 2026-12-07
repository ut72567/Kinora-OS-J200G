# Contributing to Kinora-OS J200G

## Engineering Principles

1. **Device Safety First:** Never commit auto-flashing scripts or hardcode unverified eMMC partition numbers (`mmcblk0p*`). Always reference `/dev/block/platform/13540000.dwmmc0/by-name/` or require explicit operator confirmation.
2. **Zero Proprietary Blobs:** Never commit Broadcom Wi-Fi/BT firmware, Samsung `EFS` data, or Android binary blobs to this repository.
3. **Honest Status Reporting:** Every feature must explicitly document whether it is `IMPLEMENTED`, `BUILD SUCCESSFUL`, `EMULATOR TESTED`, `HARDWARE TESTED`, or `VERIFIED`.
4. **1 GB RAM Discipline:** Keep C/C++ code lean, statically bounded where practical, free of heavy runtime dependencies (no Python/Node/Electron/GTK4), and event-driven (`0%` idle CPU).
5. **Code Quality:** Compile cleanly with `-Wall -Wextra -Werror` on both host `gcc` and `arm-linux-gnueabihf-gcc`.
