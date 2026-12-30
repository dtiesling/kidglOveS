LIBRETRO_GEARCOLECO_VERSION = 254e5a8d57142dec50d25477b4a4e525e413045d
LIBRETRO_GEARCOLECO_SITE = https://github.com/drhelius/Gearcoleco/archive
LIBRETRO_GEARCOLECO_SOURCE = $(LIBRETRO_GEARCOLECO_VERSION).tar.gz
LIBRETRO_GEARCOLECO_LICENSE = GPL-3.0

define LIBRETRO_GEARCOLECO_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/platforms/libretro -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_GEARCOLECO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/platforms/libretro/gearcoleco_libretro.so $(TARGET_DIR)/usr/lib/libretro/gearcoleco_libretro.so
endef

$(eval $(generic-package))
