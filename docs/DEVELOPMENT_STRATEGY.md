# CrystalDiskInfo for DSM — Development strategy

Status: revision 4 · 2026-12-09 · target: DSM 7.2+ on DS920+ (x86_64), other x86_64/aarch64 models later.
Revision 4 replaces the password prompt and the boot-up task of 0.1.0 with a systemd unit (§2.2). Revision 3 recorded the decisions taken and what is implemented. What still has to be checked on a real NAS is in [NAS_TEST_PLAN.md](NAS_TEST_PLAN.md).

## 1. What upstream is, and what is reused

Upstream: [hiyohiyo/CrystalDiskInfo](https://github.com/hiyohiyo/CrystalDiskInfo), version 9.9.5 (commit `cabe686`, 2026-11-15), MIT licence, Windows-only C++/MFC.

| Upstream part | Reused on DSM? |
|---|---|
| `AtaSmart.cpp/.h` (13.5k lines): disk I/O **and** interpretation | **Partly.** 56 member functions are compiled unchanged: vendor detection (`IsSsd*`), `CheckSsdSupport`, `FillSmartData`, `FillSmartThreshold`, `CheckDiskStatus`, life, host reads/writes, power-on-hours units, transfer mode, ATA version. The Windows I/O half (IOCTLs, CSMI, MegaRAID, USB bridges, WMI) is replaced. |
| `NVMeInterpreter.cpp`: NVMe log page → attribute rows | Yes, unchanged |
| `DiskInfoDlg*.cpp`: alert rules (`AlarmHealthStatus`), defaults | Rules re-implemented in the daemon with upstream's event numbers; UI code dropped |
| `GraphDlg.cpp`, `Priscilla/`, `*.rc`, themes | No: Windows UI, replaced by the DSM application |
| `Language/*.lang`: attribute names per vendor | Yes. They are in the repository under the same MIT licence. English and French are converted to JSON for the UI. Character themes and artwork are not used. |

The upstream functions are **not rewritten**. `tools/gen_engine.py` extracts them from the vendored sources in `engine/upstream/` and compiles them against a small Windows/MFC compatibility header (`engine/compat/win_compat.h`). A later upstream release is taken by replacing the vendored files and running `make gen`.

## 2. Package architecture

```
┌────────────────────────── DSM desktop (browser) ──────────────────────────┐
│  SYNO.SDS.App.CrystalDiskInfo.Instance   (Vue, DSM window components)     │
│  Overview · Drive Health · Temperature History · Self-Tests · Alerts      │
└───────────────┬───────────────────────────────────────────────────────────┘
                │ HTTPS, DSM session + SynoToken
                ▼
   /webman/3rdparty/crystaldiskinfo/api.cgi          ── package user, no privileges
                │ reads /run/crystaldiskinfo/state.json
                │ drops requests in /run/crystaldiskinfo/requests/
                ▼
   cdi daemon   polling · history · alert rules · self-tests      ── service account + 3 capabilities
                │ systemd unit pkg-crystaldiskinfo-monitor.service, started with the package
                │ SG_IO ATA pass-through · NVMe admin ioctl
                ▼
        /dev/sata1…4 · /dev/nvme0n1 · /dev/sd* · /dev/sas* · /dev/usb*
```

### 2.1 Components

Everything on the NAS is one static C++17 executable, `cdi`, with no dependency on DSM libraries.

| Mode | Runs as | Role |
|---|---|---|
| `cdi daemon` | package service account | Started as root by systemd (`pkg-crystaldiskinfo-monitor.service`), then switches for good to the package's account (`sc-crystaldiskinfo`) with three capabilities, see §2.2. Reads the drives, interprets them with the upstream code, writes the state, keeps the temperature history, evaluates alert rules, sends DSM notifications, runs scheduled self-tests. |
| `api.cgi` (same program) | package user | JSON API of the application. Never touches a drive: it reads the daemon's state file and queues requests. Checks the DSM session and that the user is an administrator. |
| `cdi scan`, `cdi dump`, `cdi selftest` | root (SSH) | Command line: JSON report, raw pages for bug reports and test fixtures, self-tests. |
| UI | browser | One JavaScript file and one style sheet, no build step. Uses DSM's own window components, so it behaves like a native DSM application: no iframe, no extra port. |

State lives in `/run/crystaldiskinfo` (memory), so the application polling its status never wakes a drive. Settings, events and history are in `/var/packages/crystaldiskinfo/var/` and are kept across upgrades. Writes to disk are held back while a hard drive is asleep.

### 2.2 Privileges (decision for blocker B1)

DSM 7 refuses third-party packages that declare `run-as: root`, and reading S.M.A.R.T. data needs raw device access. The package is therefore a normal unprivileged package (`run-as: package`), which SynoCommunity accepts, and installs without any extra step.

**Starting the service.** The package ships a systemd unit in `conf/systemd/pkg-crystaldiskinfo-monitor.service`. DSM's package framework copies units named `conf/systemd/pkg-*` to `/usr/local/lib/systemd/system` when the package is installed and removes them when it is removed (Synology Developer Guide, "Systemd User Unit", *Extra*). The unit is tied to DSM's own unit for the package, `pkgctl-crystaldiskinfo.service` (`WantedBy=`, `PartOf=`), so it starts and stops with the package, including at boot. When DSM runs `start-stop-status` as root it also asks systemd directly (`systemctl --no-block start`). No password, no Task Scheduler task.

- `Restart=on-failure`: systemd restarts the daemon if it crashes.
- `CapabilityBoundingSet=` limits the root start to what the switch of account needs plus the three capabilities kept.
- `User=` and `AmbientCapabilities=` are not used: DSM's systemd version is not known, and `AmbientCapabilities` needs systemd 229. The daemon makes the switch itself, which is the path already verified on the DS920+.
- The daemon holds a lock (`/run/crystaldiskinfo.daemon.lock`), so a second start, whatever its origin, exits at once.

**Upgrade from 0.1.0**, which started the monitoring from a root supervisor (`cdi service`, via sudo or a boot-up task):

- The 0.1.0 supervisor notices its binary was replaced and re-executes `cdi service <pkgDir>`. That command now only asks systemd to start the unit (or, if systemd cannot be used, starts the daemon directly, stopped with the package) and exits.
- A boot-up task created for 0.1.0 runs `cdi service` with no argument. It is handed over the same way and leaves a marker; the application then asks the administrator to delete the task. DSM offers packages no way to delete a user's Task Scheduler task (tasks belong to the user, stored by DSM), so the package does not touch it.

**Running the service.** Root is used only to get started:

| Process | Account | Rights |
|---|---|---|
| `cdi daemon`, first instructions | root, started by systemd | Bounding set: `CAP_CHOWN`, `CAP_DAC_OVERRIDE`, `CAP_FOWNER` (hand its files to the service account), `CAP_SETUID`, `CAP_SETGID`, `CAP_SETPCAP` (switch account, drop capabilities), plus the three below. |
| `cdi daemon` | `sc-crystaldiskinfo`, the service account DSM creates for the package | `CAP_SYS_RAWIO` (ATA pass-through), `CAP_SYS_ADMIN` (NVMe admin commands; the kernel offers nothing narrower), `CAP_DAC_READ_SEARCH` (open the `/dev` nodes read-only). All other capabilities are removed from the bounding set; the switch is irreversible. |
| `api.cgi` | `sc-crystaldiskinfo` | None. It never starts or stops anything. |

The daemon can open devices only for reading, cannot touch other accounts' files, and other processes of the same account cannot attach to it. DSM 7 does not let a package create a second account, so the daemon and the web API share the package's account and are separated by capabilities.

### 2.3 SPK layout

```
crystaldiskinfo_x64-7.2_1.0.0-1.spk
├── INFO                   dsmuidir="ui", dsmappname="SYNO.SDS.App.CrystalDiskInfo.Instance"
├── conf/privilege         run-as: package
├── conf/resource          /usr/local/bin/cdi link
├── conf/systemd/pkg-crystaldiskinfo-monitor.service   the monitoring service
├── scripts/               spksrc generic installer + start-stop-status
└── package.tgz
    ├── bin/cdi
    ├── share/crystaldiskinfo/   licences
    └── ui/
        ├── config               desktop application registration
        ├── crystaldiskinfo.js, style.css
        ├── api.cgi
        ├── lang/{enu,fre}.json  attribute names from upstream's language files
        ├── images/              crystaldiskinfo-{16…256}.png
        └── texts/{enu,fre}/strings   notification texts
```

### 2.4 Web API

| Call | Purpose |
|---|---|
| `GET api.cgi?m=state` | Everything the UI shows: drives, attributes, self-test state, settings, recent events, service status |
| `GET api.cgi?m=history&id=…` | Temperature and counters over time for one drive |
| `GET api.cgi?m=events` | Alert log |
| `POST api.cgi?m=legacytask` | Hide the reminder about a 0.1.0 boot-up task |
| `POST api.cgi?m=settings` | Alerts, thresholds, polling, schedule |
| `POST api.cgi?m=refresh` | Immediate rescan |
| `POST api.cgi?m=selftest` | Start or abort a short / extended self-test |

### 2.5 Health rules (upstream's)

- **HDD**: Caution when raw 05 / C5 / C6 reaches its threshold (default 1, 0 disables). Bad when a monitored attribute's current value is below the vendor threshold. Unknown when S.M.A.R.T. data is unreadable or inconsistent.
- **SATA SSD**: life % from the vendor-specific attribute of the detected vendor. Caution at life ≤ 10 % (setting), Bad at 0 or below vendor threshold.
- **NVMe**: Bad on a Critical Warning bit or Available Spare below threshold; Caution at the threshold or at low life.
- **Alerts**: upstream event numbers 601/701 (status change), 602–605 (05, C4, C5, C6 changed), 606 (temperature), 607/707 (life), plus 800–802 for self-tests. Default temperature alarms: 50 °C HDD, 60 °C SSD.

## 3. Mock-up review

The three mock-ups (Overview, Drive Health, Alerts & Settings) are implemented as drawn. Decisions on the open points:

1. **Temperature History and Self-Tests** had no mock-up: designed from the same cards, tables and toolbar.
2. **Footer "Engine: CrystalDiskInfo 9.x core / smartctl fallback"**: shows the real upstream version (9.9.5). The smartctl fallback is **not implemented** in v1; drives the native path cannot read (some USB bridges) are listed as Unknown.
3. **Health thresholds** are global, as drawn. Upstream keeps them per drive; a per-drive override can be added later.
4. **"Warranty [END DATE]"**: dropped, upstream has no such data.
5. **Serial number masking**: a toggle, as in upstream.
6. **"Storage Pool 1 › Volume 1"**: derived from `/proc/mdstat`; to be checked against Storage Manager on the NAS.
7. **Postpone self-tests during scrubbing or rebuild**: implemented from `/proc/mdstat`.
8. **Weekly health summary**: implemented in the daemon (not an upstream feature).

## 4. Blocking points and risks

| # | Issue | State |
|---|---|---|
| B1 | Root access for S.M.A.R.T. reads | **Decided** (revision 4): systemd unit installed by DSM from `conf/systemd`, daemon under the service account, §2.2. Tested in a container as systemd would start it; **to verify on DSM**: that DSM pulls the unit in with the package (otherwise the start depends on `start-stop-status` running as root, which it did on the DS920+ with 0.1.0) |
| B2 | How DSM 7 runs and authenticates third-party CGIs is thinly documented | **Open**: implemented from the documentation (`authenticate.cgi`, `X-SYNO-TOKEN`); to verify on the NAS |
| B3 | Synology-specific disk naming, bay and pool mapping | **Open**: implemented for `/dev/sataN`, `nvmeXn1`, `usbN`, `sasN`, `sdX`; to verify with a dump from the NAS |
| B4 | Licence of the language files | **Resolved**: they are in the upstream repository, MIT |
| B5 | Name and logo belong to Crystal Dew World | Package uses its own icon, states that it is an unofficial port, credits upstream. Asking the upstream author before publishing on SynoCommunity is recommended. |
| B6 | No DSM to test in locally (Virtual DSM needs KVM, absent on macOS) | Engine tested on fixtures in Docker; UI in a local harness with headless Chromium. Real integration only on the NAS. |
| B7 | Build host is arm64, target x86_64 | spksrc image runs under emulation; works, slowly |
| B8 | Waking sleeping drives | CHECK POWER MODE first; sleeping drives are skipped by default |
| B9 | Extended self-tests take hours on large drives | Confirmation with the drive's own estimate; nothing is started unless scheduled |
| B11 | `ui/config` format, and whether DSM's global Vue can compile the string template | **Open**: written from Synology's example package; first thing to check on the NAS |
| B12 | DSM notifications: `synodsmnotify` argument handling | **Open**: to verify on the NAS; desktop notifications only, e-mail and push are not covered |

## 5. Phases

| Phase | State |
|---|---|
| 0. Environment: Docker images, spksrc clone, make targets | Done |
| 1. Engine: upstream logic generated and compiled, fixtures, tests | Done (tests on synthetic fixtures) |
| 2. Linux backend: SG_IO, NVMe ioctl, enumeration | Runs on the DS920+ (4 SATA, 2 NVMe) |
| 3. Package: SPK built with the SynoCommunity toolchain | Done for x64 and aarch64, DSM 7.2.2 or later; installed on the DS920+ |
| 4. UI: five sections, English and French | Runs inside DSM on the DS920+ |
| 5. Daemon: polling, history, alerts, self-test schedule | Done on fixtures |
| 6. NAS validation on the DS920+ | 0.1.0 validated; 1.0.0 (systemd service) to confirm, see the test plan |
| 7. SynoCommunity submission: source archive URL, maintainer, pull request | Package ready (downloads the GitHub release, digests); pull request after phase 6, see [SYNOCOMMUNITY.md](SYNOCOMMUNITY.md) |

## 6. Repository layout

```
docs/                 this document, NAS test plan, SynoCommunity submission, screenshots
engine/upstream/      vendored upstream files (unmodified) and licence
engine/gen/           generated from upstream by tools/gen_engine.py
engine/compat/        Windows/MFC compatibility header
engine/src/           Linux backend, scan, daemon, web API
engine/tests/         fixtures and tests
ui/src/               application (JavaScript, CSS); ui/dev/ local harness; ui/texts/ DSM strings
packaging/            spksrc packages (cross/crystaldiskinfo, spk/crystaldiskinfo), as submitted to SynoCommunity
docker/               development and UI test images
tools/                generator, fixture builder, dev server, screenshots
upstream/, spksrc/    reference clones (not part of this repository)
Makefile              build · install (used by spksrc) · gen · test · spk · spk-release · screenshots
VERSION               package version
```

## 7. Licence

MIT. Upstream's copyright notice (`Copyright (c) 2008-2023 hiyohiyo`) is kept in `engine/upstream/LICENSE.txt` and shipped in the package.
