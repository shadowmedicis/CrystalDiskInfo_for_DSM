SPK_NAME = crystaldiskinfo
SPK_VERS = 1.0.0
SPK_REV = 1
SPK_ICON = src/crystaldiskinfo.png

DEPENDS = cross/crystaldiskinfo

# DSM 7 desktop application (Vue based); tested on DSM 7.2 only.
REQUIRED_MIN_DSM = 7.2
# No DSM desktop on routers.
REQUIRED_MIN_SRM = 99.0

MAINTAINER = shadowmedicis
DISPLAY_NAME = CrystalDiskInfo for DSM
DESCRIPTION = Drive health monitoring inside DSM: S.M.A.R.T. attributes, health status, temperature history, self-tests and alerts for HDD, SSD and NVMe drives. Unofficial port of the CrystalDiskInfo engine, not affiliated with Crystal Dew World.
DESCRIPTION_FRE = Surveillance de l\'état des disques dans DSM : attributs S.M.A.R.T., état de santé, historique des températures, auto-tests et alertes pour les disques durs, SSD et NVMe. Portage non officiel du moteur de CrystalDiskInfo, sans lien avec Crystal Dew World.
CHANGELOG = "First stable release, based on CrystalDiskInfo 9.9.5: drive health, S.M.A.R.T. attributes, temperature history, self-tests and DSM alerts."
HOMEPAGE = https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM
SUPPORTURL = https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM/issues
LICENSE = MIT

# The application and its web API run inside DSM. The monitoring is a systemd unit that DSM
# installs from conf/systemd (see src/conf/systemd); the daemon switches to the package's
# service account at start.
SSS_SCRIPT = src/start-stop-status.sh

DSM_UI_DIR = ui
DSM_UI_CONFIG = src/ui/config
DSM_APP_NAME = SYNO.SDS.App.CrystalDiskInfo.Instance

SPK_COMMANDS = bin/cdi

include ../../mk/spksrc.spk.mk

# spksrc copies only the top level of CONF_DIR; the systemd unit lives in conf/systemd.
SYSTEMD_UNITS = $(wildcard src/conf/systemd/pkg-*)
.PHONY: systemd-units
systemd-units:
	@mkdir -p $(DSM_CONF_DIR)/systemd
	@install -m 0644 $(SYSTEMD_UNITS) $(DSM_CONF_DIR)/systemd/
conf: systemd-units
