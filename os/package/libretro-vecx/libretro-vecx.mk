LIBRETRO_VECX_VERSION = 12140f798801cff7e4d132b4eb6f0483538ed243
LIBRETRO_VECX_SITE = https://github.com/libretro/libretro-vecx/archive
LIBRETRO_VECX_SOURCE = $(LIBRETRO_VECX_VERSION).tar.gz
LIBRETRO_VECX_LICENSE = GPL-3.0

define LIBRETRO_VECX_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile.libretro \
		platform=unix GIT_VERSION= HAS_GPU=0 CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_VECX_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./vecx_libretro.so $(TARGET_DIR)/usr/lib/libretro/vecx_libretro.so
endef

$(eval $(generic-package))
