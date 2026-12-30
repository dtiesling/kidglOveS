LIBRETRO_WSWAN_VERSION = 77d26500ac23f7d30ecfd4014a9ce2bdcbe67963
LIBRETRO_WSWAN_SITE = https://github.com/libretro/beetle-wswan-libretro/archive
LIBRETRO_WSWAN_SOURCE = $(LIBRETRO_WSWAN_VERSION).tar.gz
LIBRETRO_WSWAN_LICENSE = GPL-2.0+

define LIBRETRO_WSWAN_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D)/. -f Makefile \
		platform=unix GIT_VERSION= CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define LIBRETRO_WSWAN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/./mednafen_wswan_libretro.so $(TARGET_DIR)/usr/lib/libretro/mednafen_wswan_libretro.so
endef

$(eval $(generic-package))
