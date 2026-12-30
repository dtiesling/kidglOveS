LIBRETRO_VB_VERSION = 3d8052cfee21bf3987545edc684c37f150155d4f
LIBRETRO_VB_SITE = https://github.com/libretro/beetle-vb-libretro/archive
LIBRETRO_VB_SOURCE = $(LIBRETRO_VB_VERSION).tar.gz
LIBRETRO_VB_LICENSE = GPL-2.0+

define LIBRETRO_VB_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_VB_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./mednafen_vb_libretro.so $(TARGET_DIR)/usr/lib/libretro/mednafen_vb_libretro.so
endef

$(eval $(generic-package))
