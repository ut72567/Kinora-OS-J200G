# Kinora-OS J200G Top-Level Build System

MAKE_JOBS ?= 2
CC ?= gcc
ARM_CC ?= arm-linux-gnueabihf-gcc
ARM_STRIP ?= arm-linux-gnueabihf-strip
QEMU_ARM ?= qemu-arm-static

OUT_DIR ?= out
HOST_DIR ?= $(OUT_DIR)/host
TARGET_DIR ?= $(OUT_DIR)/target-armv7

CFLAGS_COMMON := -std=c99 -O2 -Wall -Wextra -Werror -pipe
ARM_ARCH_FLAGS := -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -static

SYS_SRCS := system/common/kinora_sysfs.c
UI_SRCS := ui/libkinora-ui/src/kinora_draw.c ui/libkinora-ui/src/kinora_backend.c
APP_SRCS := \
	applications/sysinfo/kinora-sysinfo.c \
	applications/settings/kinora-settings.c \
	applications/storage/kinora-storage.c \
	applications/files/kinora-files.c \
	applications/terminal/kinora-term.c \
	applications/editor/kinora-edit.c

.PHONY: all test host-all host-test armv7-all qemu-test alpine-musl-all alpine-musl-test clean

all: host-all
test: host-test

$(HOST_DIR)/bin $(TARGET_DIR)/bin $(OUT_DIR)/target-alpine-armv7/bin:
	mkdir -p $@

host-all: $(HOST_DIR)/bin
	$(CC) $(CFLAGS_COMMON) $(SYS_SRCS) system/powerd/kinora-powerd.c -o $(HOST_DIR)/bin/kinora-powerd
	$(CC) $(CFLAGS_COMMON) $(SYS_SRCS) system/netd/kinora-netd.c -o $(HOST_DIR)/bin/kinora-netd
	$(CC) $(CFLAGS_COMMON) $(SYS_SRCS) $(UI_SRCS) $(APP_SRCS) compositor/kinora-shell.c -o $(HOST_DIR)/bin/kinora-shell
	$(CC) $(CFLAGS_COMMON) $(SYS_SRCS) $(UI_SRCS) tests/test_kinora.c -o $(HOST_DIR)/bin/test_kinora

host-test: host-all
	$(HOST_DIR)/bin/test_kinora
	./tests/run-smoke.sh $(HOST_DIR)/bin ""
	python3 tests/test_ipc.py $(HOST_DIR)/bin
	python3 tests/test_packaging.py
	python3 tests/check_musl_portability.py

alpine-musl-all: $(OUT_DIR)/target-alpine-armv7/bin
	$(CC) $(CFLAGS_COMMON) -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $(SYS_SRCS) system/powerd/kinora-powerd.c -o $(OUT_DIR)/target-alpine-armv7/bin/kinora-powerd
	$(CC) $(CFLAGS_COMMON) -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $(SYS_SRCS) system/netd/kinora-netd.c -o $(OUT_DIR)/target-alpine-armv7/bin/kinora-netd
	$(CC) $(CFLAGS_COMMON) -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $(SYS_SRCS) $(UI_SRCS) $(APP_SRCS) compositor/kinora-shell.c -o $(OUT_DIR)/target-alpine-armv7/bin/kinora-shell
	$(CC) $(CFLAGS_COMMON) -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $(SYS_SRCS) $(UI_SRCS) tests/test_kinora.c -o $(OUT_DIR)/target-alpine-armv7/bin/test_kinora
	strip --strip-unneeded $(OUT_DIR)/target-alpine-armv7/bin/kinora-powerd $(OUT_DIR)/target-alpine-armv7/bin/kinora-netd $(OUT_DIR)/target-alpine-armv7/bin/kinora-shell

alpine-musl-test: alpine-musl-all
	$(OUT_DIR)/target-alpine-armv7/bin/test_kinora
	./tests/run-smoke.sh $(OUT_DIR)/target-alpine-armv7/bin ""
	python3 tests/test_ipc.py $(OUT_DIR)/target-alpine-armv7/bin

armv7-all: $(TARGET_DIR)/bin
	$(ARM_CC) $(CFLAGS_COMMON) $(ARM_ARCH_FLAGS) $(SYS_SRCS) system/powerd/kinora-powerd.c -o $(TARGET_DIR)/bin/kinora-powerd
	$(ARM_CC) $(CFLAGS_COMMON) $(ARM_ARCH_FLAGS) $(SYS_SRCS) system/netd/kinora-netd.c -o $(TARGET_DIR)/bin/kinora-netd
	$(ARM_CC) $(CFLAGS_COMMON) $(ARM_ARCH_FLAGS) $(SYS_SRCS) $(UI_SRCS) $(APP_SRCS) compositor/kinora-shell.c -o $(TARGET_DIR)/bin/kinora-shell
	$(ARM_CC) $(CFLAGS_COMMON) $(ARM_ARCH_FLAGS) $(SYS_SRCS) $(UI_SRCS) tests/test_kinora.c -o $(TARGET_DIR)/bin/test_kinora
	$(ARM_STRIP) --strip-unneeded $(TARGET_DIR)/bin/kinora-powerd $(TARGET_DIR)/bin/kinora-netd $(TARGET_DIR)/bin/kinora-shell

qemu-test: armv7-all
	$(QEMU_ARM) $(TARGET_DIR)/bin/test_kinora
	./tests/run-smoke.sh $(TARGET_DIR)/bin "$(QEMU_ARM)"
	python3 tests/test_ipc.py $(TARGET_DIR)/bin "$(QEMU_ARM)"

clean:
	rm -rf $(OUT_DIR)
