# Open-UV5R-Mini build. Needs only the open pi32v2 LLVM toolchain
# (https://github.com/jvitkauskas/pi32v2-llvm/releases).
#
#   make TOOLCHAIN=/path/to/pi32v2-llvm/bin
#
# Output: build/fw/firmware.elf and build/fw/firmware.bin (raw image for the app.bin slot at 0x01E00100).
#
# This is the fully open build, without Bluetooth. The optional Bluetooth edition is built inside your own
# JieLi SDK copy instead; see docs/BLUETOOTH.md.

TOOLCHAIN ?=
CC      := $(if $(TOOLCHAIN),$(TOOLCHAIN)/,)clang
LD      := $(if $(TOOLCHAIN),$(TOOLCHAIN)/,)ld.lld
OBJCOPY := $(if $(TOOLCHAIN),$(TOOLCHAIN)/,)llvm-objcopy
SIZE    := $(if $(TOOLCHAIN),$(TOOLCHAIN)/,)llvm-size

# Which kind of radio (src/variant.h; AGENTS.md rule 4): nrf (stock V0.27, the default) or nrfb (stock V0.04). Not a
# features.mk switch, so the web builder (NRF only) never offers it. Each kind builds in its own directory.
RADIO ?= nrf
ifeq ($(RADIO),nrfb)
BUILD := build/fw-nrfb
VARIANT_FLAGS := -DRADIO_NRFB=1
else ifeq ($(RADIO),nrf)
BUILD := build/fw
VARIANT_FLAGS :=
else
$(error RADIO must be nrf or nrfb)
endif
TARGET := $(BUILD)/firmware

# The sources, and which ones each feature switch leaves out: sources.mk, shared with the Bluetooth edition's build
# inside JieLi's SDK (tools/sdk/open_uv5r.mk).
include features.mk
include sources.mk
SRC := $(FW_SRC)
ASM := $(FW_ASM)
# FM: our files, then JieLi's libraries at link time (link-time optimised: they are LLVM bitcode) and the
# compiler's helper library for their 64-bit and float arithmetic
ifeq ($(ENABLE_APP_FM),1)
LIBS := --start-group build/sdk/cpu.a build/sdk/media.a $(if $(filter 1,$(ENABLE_BT_LE)),build/sdk/btctrler.a,) --end-group \
        $(wildcard $(if $(TOOLCHAIN),$(TOOLCHAIN)/../lib/clang/*/lib/pi32v2/libclang_rt.builtins.a,))
else
LIBS :=
endif

CFLAGS := --target=pi32v2 -Os -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
          -std=c11 -Wall -Wextra -Isrc $(FEATURE_FLAGS) $(VARIANT_FLAGS)
LDFLAGS := -T src/firmware.ld --gc-sections

OBJ := $(addprefix $(BUILD)/,$(SRC:.c=.o) $(ASM:.S=.o))

all: $(TARGET).bin

# The build id in MENU -> ABOUT: the git commit, "-dirty" with uncommitted changes. version.o is always rebuilt.
FW_BUILD := $(shell git describe --always --dirty --abbrev=7 2>/dev/null || echo dev)
$(BUILD)/src/app/version.o: CFLAGS += -DFW_BUILD='"$(FW_BUILD)"'
$(BUILD)/src/app/version.o: FORCE
FORCE:

# -MMD -MP: each object also depends on the headers it includes, so changing a switch in a header (such as
# PROGRAM_ENABLE in app/program.h) rebuilds every file that uses it. Without this a stale app.o was linked.
# A switch changed in features.mk or on the command line: the flags file changes and everything is rebuilt.
FLAGS_FILE := $(BUILD)/flags.txt
$(shell mkdir -p $(BUILD); echo '$(FEATURE_FLAGS) $(VARIANT_FLAGS)' | cmp -s - $(FLAGS_FILE) || echo '$(FEATURE_FLAGS) $(VARIANT_FLAGS)' > $(FLAGS_FILE))

# The Bluetooth controller's settings as LLVM bitcode, so link-time optimisation sees their values with JieLi's
# (bitcode) library and drops the parts they switch off (classic Bluetooth, TWS, test modes)
$(BUILD)/src/platform/jl_sdk/bt_glue.o: CFLAGS += -flto
$(BUILD)/%.o: %.c $(FLAGS_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJ:.o=.d)

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) --target=pi32v2 -c $< -o $@

$(TARGET).elf: $(OBJ) src/firmware.ld
	$(LD) $(LDFLAGS) $(OBJ) $(LIBS) -o $@
	$(SIZE) $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

# The update file: our app in the app slot of the stock .ufw with the stock loader added (docs/BUILDING.md).
# The base is made once from the two downloaded files in firmware/ (kept outside git):
#   the stock file                 firmware/stock-nrf-v0.27.ufw
#   MM9PDY's to-stock patch        firmware/uv5rmini-fw-to-stock-nrf-v0.27-hw1.7-1.1.0.patch.json (adds the loader)
# NRFB (RADIO=nrfb): firmware/stock-nrfb-v0.04.ufw and MM9PDY's NRFB to-stock patch 1.0.0 (his NRFB layout loader,
# L1-v2), giving build/open-uv5r-mini-nrfb.ufw.
PYTHON ?= python
ifeq ($(RADIO),nrfb)
STOCK_UFW ?= firmware/stock-nrfb-v0.04.ufw
TO_STOCK_PATCH ?= firmware/uv5rmini-fw-to-stock-nrfb-v0.04-hw1.7-1.0.0.patch.json
REF_UFW := build/stock-nrfb-flashable-reference.ufw
UFW := build/open-uv5r-mini-nrfb.ufw
else
STOCK_UFW ?= firmware/stock-nrf-v0.27.ufw
TO_STOCK_PATCH ?= firmware/uv5rmini-fw-to-stock-nrf-v0.27-hw1.7-1.1.0.patch.json
REF_UFW := build/stock-flashable-reference.ufw
UFW := build/open-uv5r-mini.ufw
endif
BASE_UFW ?= $(REF_UFW)

# Icons: assets/icons/*.txt -> src/ui/icons.c / icons.h (generated, committed; docs/LAYOUT.md).
assets:
	$(PYTHON) tools/mkassets.py

$(REF_UFW): $(STOCK_UFW) $(TO_STOCK_PATCH)
	@mkdir -p build
	$(PYTHON) tools/ufwpatch.py apply $(TO_STOCK_PATCH) $(STOCK_UFW) -o $@

ufw: $(TARGET).bin $(BASE_UFW)
	$(PYTHON) tools/mkufw.py --base $(BASE_UFW) --app $(TARGET).bin -o $(UFW)
	$(PYTHON) tools/ufwcheck.py $(UFW) --app $(TARGET).bin

# The whole-flash image for the rescue route (uv5r_flash_ours.ps1): your own backup with our app put in.
#   make flashimg BACKUP=firmware/backups/internal-....bin TOOLCHAIN=...
flashimg: ufw
	@test -n "$(BACKUP)" || { echo 'flashimg needs BACKUP=firmware/backups/internal-....bin'; exit 1; }
	$(PYTHON) tools/mkflashimg.py --backup $(BACKUP) --ufw $(UFW) -o build/open-uv5r-mini-flash.bin

# Host syntax check with any GCC/Clang (no pi32v2 toolchain needed).
check:
	$(PYTHON) tools/mkassets.py --check
	gcc -fsyntax-only -std=c11 -Wall -Wextra -Isrc $(FEATURE_FLAGS) $(VARIANT_FLAGS) $(SRC)

clean:
	rm -rf $(BUILD)

# Stock v0.27 rebuilt from source byte for byte, plus a flashable image and flasher patch (docs/MATCHING.md).
ISA ?= ../pi32v2-isa
matching:
	$(PYTHON) tools/build_matching.py --toolchain $(TOOLCHAIN) --isa $(ISA)

.PHONY: all assets check clean ufw flashimg matching FORCE
