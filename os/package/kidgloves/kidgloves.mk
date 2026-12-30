KIDGLOVES_VERSION = 0.1.0
KIDGLOVES_SITE = $(BR2_EXTERNAL_KIDGLOVES_PATH)/../launcher
KIDGLOVES_SITE_METHOD = local
KIDGLOVES_DEPENDENCIES = alsa-lib libdrm zlib host-pkgconf
# For board/rg35xxpro/post-image.sh, which packs the kernel
KIDGLOVES_DEPENDENCIES += host-lz4

define KIDGLOVES_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D) kidgloves
endef

define KIDGLOVES_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/kidgloves $(TARGET_DIR)/usr/bin/kidgloves
	$(INSTALL) -D -m 0644 $(@D)/assets/Fredoka.ttf $(TARGET_DIR)/usr/share/kidgloves/Fredoka.ttf
endef

$(eval $(generic-package))
