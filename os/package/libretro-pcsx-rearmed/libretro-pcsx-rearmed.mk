LIBRETRO_PCSX_REARMED_VERSION = e18c57469424764a191275868fa292da5899cb42
LIBRETRO_PCSX_REARMED_SITE = https://github.com/libretro/pcsx_rearmed/archive
LIBRETRO_PCSX_REARMED_SOURCE = $(LIBRETRO_PCSX_REARMED_VERSION).tar.gz
LIBRETRO_PCSX_REARMED_LICENSE = GPL-2.0+
LIBRETRO_PCSX_REARMED_DEPENDENCIES = zlib

define LIBRETRO_PCSX_REARMED_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile.libretro \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_PCSX_REARMED_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./pcsx_rearmed_libretro.so $(TARGET_DIR)/usr/lib/libretro/pcsx_rearmed_libretro.so
endef

$(eval $(generic-package))
