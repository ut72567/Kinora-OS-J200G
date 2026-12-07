# Changelog — Kinora-OS J200G

All milestones follow strict verification discipline (`IMPLEMENTED` -> `BUILD SUCCESSFUL` -> `EMULATOR TESTED` -> `HARDWARE TESTED` -> `VERIFIED`).

## [Unreleased] — `v0.1.0` Foundation & Core Userspace Bring-Up

### Added
- Preserved all 10 technical assessment documents under `docs/assessment/`.
- Recorded `ADR-0001` locking Alpine `armv7` + OpenRC, renderer-independent software-first `libkinora-ui`, and the 3-stage kernel convergence strategy.
- Initialized repository structure (`board/`, `boot/`, `kernel/`, `rootfs/`, `system/`, `ui/`, `compositor/`, `applications/`, `scripts/`, `tests/`, `.github/workflows/`).
- *(In progress)* Packaging/build tooling, core system daemons, `libkinora-ui`, `kinora-shell`, and native core applications.
