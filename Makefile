# make          build the SD card image (first time: an hour or so)
# make check    test the launcher on this computer
# make qemu     test the built image in an emulator
# For the R36S instead of the RG35XX Pro: make BOARD=r36s, make BOARD=r36s qemu
BOARD ?= rg35xxpro
BR_VERSION = 2026.08.3
BR_SHA256 = f4ca60492fc974baa8dce2208dc456c91ae7e8a86005034ec5d13fdd16f35fa9
WORK ?= $(CURDIR)/build
BR = $(WORK)/buildroot-$(BR_VERSION)
OUT = $(WORK)/output$(addprefix -,$(filter-out rg35xxpro,$(BOARD)))
DL = $(WORK)/dl
JOBS ?= $(shell nproc)
export BR2_DL_DIR = $(DL)
# What was compiled before is not compiled again, also in a new output folder.
export BR2_CCACHE_DIR = $(WORK)/ccache

image: $(OUT)/.config
	$(MAKE) -C $(OUT) -j$(JOBS)
	@ls -lh $(OUT)/images/kidgloves-$(BOARD).img.gz

$(OUT)/.config: os/configs/kidgloves_$(BOARD)_defconfig | $(BR)
	mkdir -p $(OUT) $(DL)
	$(MAKE) -C $(BR) O=$(OUT) BR2_EXTERNAL=$(CURDIR)/os kidgloves_$(BOARD)_defconfig

$(BR):
	mkdir -p $(WORK)
	curl -fL -o $(WORK)/buildroot.tar.xz https://buildroot.org/downloads/buildroot-$(BR_VERSION).tar.xz
	echo "$(BR_SHA256)  $(WORK)/buildroot.tar.xz" | sha256sum -c
	tar xf $(WORK)/buildroot.tar.xz -C $(WORK)

# Picks up changes to the launcher without rebuilding everything.
launcher: $(OUT)/.config
	$(MAKE) -C $(OUT) kidgloves-rebuild
	$(MAKE) -C $(OUT)

check:
	$(MAKE) -C launcher check

qemu:
	python3 tests/qemu.py $(OUT)/images/kidgloves-$(BOARD).img

.PHONY: image launcher check qemu
