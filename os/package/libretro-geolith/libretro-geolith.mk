LIBRETRO_GEOLITH_VERSION = b165a0dfbfcb3b048f6da3f61cbeab2cc57f9a43
LIBRETRO_GEOLITH_SITE = https://github.com/libretro/geolith-libretro/archive
LIBRETRO_GEOLITH_SOURCE = $(LIBRETRO_GEOLITH_VERSION).tar.gz
LIBRETRO_GEOLITH_LICENSE = BSD-3-Clause
LIBRETRO_GEOLITH_DEPENDENCIES = zlib

define LIBRETRO_GEOLITH_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/libretro -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_GEOLITH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/libretro/geolith_libretro.so $(TARGET_DIR)/usr/lib/libretro/geolith_libretro.so
endef

$(eval $(generic-package))
