# Packs the bootloader the way ROCKNIX does (projects/ROCKNIX/bootloader/rkhelper).
R36S_BOOTLOADER_VERSION = 3e288fe814e059dd06833495f845cab04ac20a5c
R36S_BOOTLOADER_SITE = https://raw.githubusercontent.com/rockchip-linux/rkbin/$(R36S_BOOTLOADER_VERSION)
R36S_BOOTLOADER_SOURCE = LICENSE
R36S_BOOTLOADER_DDR = rk3326_ddr_333MHz_v2.12.bin
R36S_BOOTLOADER_MINILOADER = rk3326_miniloader_v1.40.bin
R36S_BOOTLOADER_BL31 = rk3326_bl31_v1.37.elf
R36S_BOOTLOADER_EXTRA_DOWNLOADS = \
	$(R36S_BOOTLOADER_SITE)/bin/rk33/$(R36S_BOOTLOADER_DDR) \
	$(R36S_BOOTLOADER_SITE)/bin/rk33/$(R36S_BOOTLOADER_MINILOADER) \
	$(R36S_BOOTLOADER_SITE)/bin/rk33/$(R36S_BOOTLOADER_BL31) \
	$(R36S_BOOTLOADER_SITE)/tools/loaderimage \
	$(R36S_BOOTLOADER_SITE)/tools/trust_merger
R36S_BOOTLOADER_LICENSE = PROPRIETARY
R36S_BOOTLOADER_LICENSE_FILES = LICENSE
R36S_BOOTLOADER_DEPENDENCIES = uboot
R36S_BOOTLOADER_INSTALL_TARGET = NO
R36S_BOOTLOADER_INSTALL_IMAGES = YES

define R36S_BOOTLOADER_EXTRACT_CMDS
	cp $(addprefix $(R36S_BOOTLOADER_DL_DIR)/,$(R36S_BOOTLOADER_SOURCE) $(notdir $(R36S_BOOTLOADER_EXTRA_DOWNLOADS))) $(@D)/
	chmod +x $(@D)/loaderimage $(@D)/trust_merger
endef

# All of it goes to sector 64 of the card, where the first loader has to be. That one looks for
# uboot.img in sector 16384 and for trust.img in sector 24576.
define R36S_BOOTLOADER_BUILD_CMDS
	cd $(@D) && \
	$(UBOOT_BUILDDIR)/tools/mkimage -n px30 -T rksd -d $(R36S_BOOTLOADER_DDR) r36s-bootloader.bin && \
	cat $(R36S_BOOTLOADER_MINILOADER) >> r36s-bootloader.bin && \
	./loaderimage --pack --uboot $(BINARIES_DIR)/u-boot-dtb.bin uboot.img 0x00200000 && \
	printf '%s\n' '[BL30_OPTION]' SEC=0 '[BL31_OPTION]' SEC=1 PATH=$(R36S_BOOTLOADER_BL31) ADDR=0x00010000 \
		'[BL32_OPTION]' SEC=0 '[BL33_OPTION]' SEC=0 '[OUTPUT]' PATH=trust.img > trust.ini && \
	./trust_merger trust.ini && \
	test $$(stat -c %s uboot.img) -le 4194304 && test $$(stat -c %s trust.img) -le 4194304 && \
	dd if=uboot.img of=r36s-bootloader.bin bs=512 seek=16320 conv=notrunc && \
	dd if=trust.img of=r36s-bootloader.bin bs=512 seek=24512 conv=notrunc
endef

define R36S_BOOTLOADER_INSTALL_IMAGES_CMDS
	$(INSTALL) -D -m 0644 $(@D)/r36s-bootloader.bin $(BINARIES_DIR)/r36s-bootloader.bin
endef

$(eval $(generic-package))
