# CrystalDiskInfo for DSM

Drive health monitoring for Synology NAS, built on the engine of [CrystalDiskInfo](https://github.com/hiyohiyo/CrystalDiskInfo). It runs as a native DSM application: S.M.A.R.T. attributes, health status, temperature history, self-tests and alerts for hard drives, SATA SSDs and NVMe SSDs.

![Overview](docs/screenshots/1-overview.png)

CrystalDiskInfo flags a drive as **Caution** as soon as it reports a single reallocated, pending or uncorrectable sector. DSM's Storage Manager usually still says *Healthy* at that point. This package brings that early warning to DSM, with the same rules as the Windows application: its health evaluation code is compiled unchanged.

> Unofficial port. Not affiliated with or endorsed by Crystal Dew World or Synology.

## Features

- **Overview**: every drive with its bay, health, temperature and storage pool.
- **Drive Health**: the full S.M.A.R.T. attribute table (hex or decimal raw values), drive identity, interface, features, power-on hours and count, SSD life and host writes.
- **Temperature History**: per-drive charts over 24 hours, 7 days, 30 days or 1 year.
- **Self-Tests**: short and extended tests, now or on a schedule, postponed while a RAID array is rebuilding or scrubbing.
- **Alerts**: DSM notifications when health changes, sectors are reallocated, a drive runs hot, SSD life drops or a self-test fails; weekly summary.
- **Drive sleep**: sleeping hard drives are not woken up.
- **Languages**: English and French. Attribute names come from CrystalDiskInfo's own language files.

| Drive Health | Temperature History |
|---|---|
| ![Drive Health](docs/screenshots/2-health.png) | ![Temperature History](docs/screenshots/3-temperature.png) |
| **Self-Tests** | **Alerts & Settings** |
| ![Self-Tests](docs/screenshots/4-selftests.png) | ![Alerts and Settings](docs/screenshots/5-settings.png) |

Screenshots use demo data.

## Requirements

- DSM 7.2.2 or later.
- One of these Synology models:
  - **x86-64** (Intel or AMD): DS920+, DS923+, DS224+, DS1522+, RS series…
  - **64-bit ARM**: Realtek RTD1296 / RTD1619B and Marvell Armada 37xx (DS218play, DS223, DS220j, DS124…).
  - **32-bit ARM** models that run DSM 7.2.

Tested on a DS920+ with four SATA hard drives and two NVMe SSDs. The ARM packages give the same results as x86-64 on recorded drive data but have not run on hardware yet; reports are welcome.

## Install

1. Download the `.spk` for your model from the [latest release](https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM/releases/latest):
   - `crystaldiskinfo_x64-…` for Intel and AMD models;
   - `crystaldiskinfo_aarch64-…` for 64-bit ARM models;
   - `crystaldiskinfo_armv7-…` for 32-bit ARM models.
2. Package Center › **Manual Install** › choose the file. DSM warns that the package is not from Synology: accept.
3. Open **CrystalDiskInfo** from the DSM main menu.

Nothing else is needed: no password, no Task Scheduler task, no SSH.

## How it works

- **The engine:** CrystalDiskInfo 9.9.5's health evaluation, vendor detection and attribute decoding, compiled unchanged for Linux. The device access (ATA pass-through, NVMe admin commands) and the DSM interface are new.
- **The monitoring service:** a systemd service that DSM installs with the package and starts and stops with it, `pkg-crystaldiskinfo-monitor.service`.
  - It starts as root only to reach the drives. It then switches for good to the package's own account, `sc-crystaldiskinfo`, keeping three capabilities: raw ATA commands, NVMe admin commands, and opening devices read-only.
  - It reads, never writes, to the drives.
- **The application:** it talks to a small web API that checks your DSM session and administrator rights. The API only reads what the service publishes; it never touches a drive.

More detail in [docs/DEVELOPMENT_STRATEGY.md](docs/DEVELOPMENT_STRATEGY.md).

## Limitations

- **Drive connections:** USB enclosures work only when their bridge passes ATA commands through (SAT). Native SAS drives are not read.
- **Platforms:** no 32-bit Intel models, no DSM 6, no DSM 7.0/7.1.
- **Thresholds:** global for all drives; CrystalDiskInfo keeps them per drive.
- **Missing from the Windows app:** AAM/APM settings, graphs of attributes other than temperature, e-mail alerts.

## Troubleshooting

- **Alerts & Settings › About › Download diagnostic file** produces a text file with the debug log and the drive data, serial numbers masked. Attach it to an [issue](https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM/issues).
- The log itself is `/var/packages/crystaldiskinfo/var/cdi.log`.
- Over SSH, `systemctl status pkg-crystaldiskinfo-monitor.service` shows the service.
- For a drive that shows *Unknown*, the output of `sudo /var/packages/crystaldiskinfo/target/bin/cdi dump` helps. It contains serial numbers.

## Build

Requires Docker.

```sh
git clone https://github.com/SynoCommunity/spksrc.git      # once, inside this repository
make test                     # engine, web API and service tests
make spk                      # SPK for x64 DSM 7.2 from the working tree
make spk ARCH=aarch64-7.2     # 64-bit ARM
make screenshots              # docs/screenshots, with demo data
```

The package recipe in `packaging/` is the one submitted to [SynoCommunity](https://synocommunity.com): it builds from this repository's release archive. See [docs/SYNOCOMMUNITY.md](docs/SYNOCOMMUNITY.md).

## Credits

- Developer: [@shadowmedicis](https://github.com/shadowmedicis). Project: [github.com/shadowmedicis/CrystalDiskInfo_for_DSM](https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM).
- [CrystalDiskInfo](https://crystalmark.info/en/software/crystaldiskinfo/) © hiyohiyo (Crystal Dew World), MIT licence: [github.com/hiyohiyo/CrystalDiskInfo](https://github.com/hiyohiyo/CrystalDiskInfo).
- Built with the [SynoCommunity spksrc](https://github.com/SynoCommunity/spksrc) framework.

## Licence

MIT, see [LICENSE](LICENSE). CrystalDiskInfo's code and language files keep their own MIT notice: [engine/upstream/LICENSE.txt](engine/upstream/LICENSE.txt).
