PKG_NAME = crystaldiskinfo
PKG_VERS = 1.0.0
PKG_EXT = tar.gz
PKG_DIST_NAME = v$(PKG_VERS).$(PKG_EXT)
PKG_DIST_SITE = https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM/archive/refs/tags
PKG_DIST_FILE = $(PKG_NAME)-$(PKG_VERS).$(PKG_EXT)
PKG_DIR = CrystalDiskInfo_for_DSM-$(PKG_VERS)

DEPENDS =

# C++17
MIN_GCC_VERSION = 7

HOMEPAGE = https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM
COMMENT  = Drive health monitoring for DSM, built on the CrystalDiskInfo engine.
LICENSE  = MIT

CONFIGURE_TARGET = nop
COMPILE_TARGET = crystaldiskinfo_compile
INSTALL_TARGET = crystaldiskinfo_install

include ../../mk/spksrc.cross-cc.mk

.PHONY: crystaldiskinfo_compile
crystaldiskinfo_compile:
	@$(RUN) $(MAKE) build

.PHONY: crystaldiskinfo_install
crystaldiskinfo_install:
	@$(RUN) $(MAKE) install PREFIX=$(STAGING_INSTALL_PREFIX)
