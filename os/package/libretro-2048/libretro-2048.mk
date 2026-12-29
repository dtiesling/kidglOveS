LIBRETRO_2048_VERSION = 39333f7b13dc4daea7c151d9c38d22b961246343
LIBRETRO_2048_SITE = https://github.com/libretro/libretro-2048/archive
LIBRETRO_2048_SOURCE = $(LIBRETRO_2048_VERSION).tar.gz
LIBRETRO_2048_LICENSE = Public domain

define LIBRETRO_2048_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile.libretro \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_2048_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./2048_libretro.so $(TARGET_DIR)/usr/lib/libretro/2048_libretro.so
endef

$(eval $(generic-package))
