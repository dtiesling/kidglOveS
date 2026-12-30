LIBRETRO_PICODRIVE_VERSION = dbdec263599e9aed2a845899ee7e2c32ee74ef0c
LIBRETRO_PICODRIVE_SITE = https://github.com/libretro/picodrive/archive
LIBRETRO_PICODRIVE_SOURCE = $(LIBRETRO_PICODRIVE_VERSION).tar.gz
LIBRETRO_PICODRIVE_LICENSE = Non-commercial

# Its submodules, which are not in the archive
LIBRETRO_PICODRIVE_LIBPICOFE_VERSION = 9ed5822606dd7ff20a782a882e8fd611cb53ba88
LIBRETRO_PICODRIVE_LIBCHDR_VERSION = e62ac5995b1c7ef65ece35293914843b8ee57d49
LIBRETRO_PICODRIVE_EMU2413_VERSION = a2dfc20ff507e4fd075cd325620bcea655e2c1f7
LIBRETRO_PICODRIVE_DR_LIBS_VERSION = dd762b861ecadf5ddd5fb03e9ca1db6707b54fbb
LIBRETRO_PICODRIVE_EXTRA_DOWNLOADS = \
	https://github.com/irixxxx/libpicofe/archive/$(LIBRETRO_PICODRIVE_LIBPICOFE_VERSION).tar.gz \
	https://github.com/irixxxx/libchdr/archive/$(LIBRETRO_PICODRIVE_LIBCHDR_VERSION).tar.gz \
	https://github.com/digital-sound-antiques/emu2413/archive/$(LIBRETRO_PICODRIVE_EMU2413_VERSION).tar.gz \
	https://github.com/mackron/dr_libs/archive/$(LIBRETRO_PICODRIVE_DR_LIBS_VERSION).tar.gz

define LIBRETRO_PICODRIVE_EXTRACT_SUBMODULES
	mkdir -p $(@D)/platform/libpicofe
	$(TAR) xzf $(LIBRETRO_PICODRIVE_DL_DIR)/$(LIBRETRO_PICODRIVE_LIBPICOFE_VERSION).tar.gz --strip-components=1 -C $(@D)/platform/libpicofe
	mkdir -p $(@D)/pico/cd/libchdr
	$(TAR) xzf $(LIBRETRO_PICODRIVE_DL_DIR)/$(LIBRETRO_PICODRIVE_LIBCHDR_VERSION).tar.gz --strip-components=1 -C $(@D)/pico/cd/libchdr
	mkdir -p $(@D)/pico/sound/emu2413
	$(TAR) xzf $(LIBRETRO_PICODRIVE_DL_DIR)/$(LIBRETRO_PICODRIVE_EMU2413_VERSION).tar.gz --strip-components=1 -C $(@D)/pico/sound/emu2413
	mkdir -p $(@D)/platform/common/dr_libs
	$(TAR) xzf $(LIBRETRO_PICODRIVE_DL_DIR)/$(LIBRETRO_PICODRIVE_DR_LIBS_VERSION).tar.gz --strip-components=1 -C $(@D)/platform/common/dr_libs
endef
LIBRETRO_PICODRIVE_POST_EXTRACT_HOOKS += LIBRETRO_PICODRIVE_EXTRACT_SUBMODULES

define LIBRETRO_PICODRIVE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile.libretro \
		platform=aarch64 GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_PICODRIVE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./picodrive_libretro.so $(TARGET_DIR)/usr/lib/libretro/picodrive_libretro.so
endef

$(eval $(generic-package))
