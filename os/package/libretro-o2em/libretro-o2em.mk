LIBRETRO_O2EM_VERSION = 14629e951febf3ff15d3ecb47cc8b4d010e8f535
LIBRETRO_O2EM_SITE = https://github.com/libretro/libretro-o2em/archive
LIBRETRO_O2EM_SOURCE = $(LIBRETRO_O2EM_VERSION).tar.gz
LIBRETRO_O2EM_LICENSE = Artistic-2.0

define LIBRETRO_O2EM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_O2EM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./o2em_libretro.so $(TARGET_DIR)/usr/lib/libretro/o2em_libretro.so
endef

$(eval $(generic-package))
