# Changelog

## 1.0.0 — first stable release

Drive health monitoring for Synology DSM 7.2.2 and later, built on the CrystalDiskInfo 9.9.5 engine.

### Features

- **Overview** of every drive: bay, health, temperature and storage pool.
- **Drive Health**: S.M.A.R.T. attributes with CrystalDiskInfo's names, health status and the reason for it, identity, interface, features, power-on data, SSD life and host writes.
- **Temperature History**: charts over 24 hours, 7 days, 30 days or 1 year.
- **Self-Tests**: short and extended, now or scheduled, postponed during RAID rebuilds and scrubs.
- **Alerts**: DSM notifications for health changes, reallocated or pending sectors, temperature, SSD life and failed self-tests, plus a weekly summary.
- **Drive sleep**: sleeping hard drives are not woken up.
- **Languages**: English and French.
- **Diagnostic file** for bug reports, with serial numbers masked.

### Security and installation

- Monitoring runs as a systemd service installed with the package: no password and no Task Scheduler task.
- The service runs under the package's own account with three capabilities: raw ATA commands, NVMe admin commands, read-only device access.
- The web API runs without privileges. It accepts only logged-in DSM administrators.

### Downloads

| File | Models |
|---|---|
| `crystaldiskinfo_x64-7.2_1.0.0-1.spk` | Intel and AMD models (DS920+, DS923+, DS224+, DS1522+, …) |
| `crystaldiskinfo_aarch64-7.2_1.0.0-1.spk` | 64-bit ARM models: RTD1296, RTD1619B, Armada 37xx (DS218play, DS223, DS220j, DS124, …) |
| `crystaldiskinfo_armv7-7.2_1.0.0-1.spk` | 32-bit ARM models that run DSM 7.2 |

Install with Package Center › Manual Install.

### Known limitations

- Tested on a DS920+ (x86-64). The ARM packages give the same results on recorded drive data but have not run on hardware yet.
- USB drives work only behind bridges that pass ATA commands through (SAT); native SAS drives are not read.
- Health thresholds are global, not per drive.
