LIBRETRO_GENESIS_VERSION = f27655b592ef43f317272d79883bcaa10d3ac8ad
LIBRETRO_GENESIS_SITE = https://github.com/libretro/Genesis-Plus-GX/archive
LIBRETRO_GENESIS_SOURCE = $(LIBRETRO_GENESIS_VERSION).tar.gz
LIBRETRO_GENESIS_LICENSE = Non-commercial

define LIBRETRO_GENESIS_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile.libretro \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_GENESIS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./genesis_plus_gx_libretro.so $(TARGET_DIR)/usr/lib/libretro/genesis_plus_gx_libretro.so
endef

$(eval $(generic-package))
