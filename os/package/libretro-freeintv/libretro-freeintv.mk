LIBRETRO_FREEINTV_VERSION = 73d7dc863e0cadc798c0cdf110901dd0a0ed8c36
LIBRETRO_FREEINTV_SITE = https://github.com/libretro/FreeIntv/archive
LIBRETRO_FREEINTV_SOURCE = $(LIBRETRO_FREEINTV_VERSION).tar.gz
LIBRETRO_FREEINTV_LICENSE = GPL-2.0+

define LIBRETRO_FREEINTV_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_FREEINTV_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./freeintv_libretro.so $(TARGET_DIR)/usr/lib/libretro/freeintv_libretro.so
endef

$(eval $(generic-package))
