LIBRETRO_A5200_VERSION = 5ebcb901d46b49cee77bae03f047c72b9441c39b
LIBRETRO_A5200_SITE = https://github.com/libretro/a5200/archive
LIBRETRO_A5200_SOURCE = $(LIBRETRO_A5200_VERSION).tar.gz
LIBRETRO_A5200_LICENSE = GPL-2.0+

define LIBRETRO_A5200_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_A5200_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./a5200_libretro.so $(TARGET_DIR)/usr/lib/libretro/a5200_libretro.so
endef

$(eval $(generic-package))
