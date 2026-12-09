# Test plan on the DS920+

Version 0.1.0-2 ran on the DS920+ (window, API, daemon under the service account, six drives read). Version 1.0.0-1 replaces the password prompt and the boot-up task with a systemd service; that part has only been tested in a container. The steps below go from harmless to complete; stop at the first one that fails and send back the output.

Every command is read-only for the drives, except the self-test in step 6.

## 1. Install

1. Package Center › Manual Install › `build/spk/crystaldiskinfo_x64-7.2_1.0.0-1.spk`. On the DS920+ this is an upgrade of the 0.x version already installed: keep the package's data when asked. DSM warns that the package is not signed by Synology: accept.
2. There is no wizard and no extra step.

Check: the package is listed as Running, and **CrystalDiskInfo** appears in the DSM main menu with its icon.

Then, over SSH (read-only):

```sh
ls -l /usr/local/lib/systemd/system/pkg-crystaldiskinfo-monitor.service   # installed by DSM
systemctl status pkg-crystaldiskinfo-monitor.service --no-pager            # active (running)
systemctl show -p WantedBy,PartOf,After pkgctl-crystaldiskinfo.service pkg-crystaldiskinfo-monitor.service
ps -eo user,args | grep '[c]di '      # one "cdi daemon" as sc-crystaldiskinfo, no "cdi service"
grep Cap /proc/$(cat /run/crystaldiskinfo/daemon.pid)/status   # CapEff 0000000000220004
tail -20 /var/packages/crystaldiskinfo/var/cdi.log
```

If the unit file is missing or the service is inactive, send all of the above: this is the main unverified point of 1.0.0.

## 2. Engine, from SSH (before opening the application)

```sh
sudo /var/packages/crystaldiskinfo/target/bin/cdi version
sudo /var/packages/crystaldiskinfo/target/bin/cdi scan --pretty > /tmp/cdi-scan.json
sudo /var/packages/crystaldiskinfo/target/bin/cdi dump > /tmp/cdi-dump.txt
cat /proc/mdstat > /tmp/cdi-mdstat.txt
ls -l /dev/sata* /dev/nvme* /dev/sd* 2>/dev/null > /tmp/cdi-dev.txt
```

Check in `cdi-scan.json`, against Storage Manager › HDD/SSD:

- every drive is present, in the right bay (`location`, `slot`), with the right model, firmware and capacity;
- `status` is plausible (`good` for healthy drives), `temperature` and `powerOnHours` match;
- the NVMe cache drives, if any, are listed;
- `pool` matches the storage pool.

`cdi-dump.txt` holds the raw IDENTIFY and S.M.A.R.T. pages. It contains **serial numbers**; it is the file that lets a problem be reproduced and turned into a test, so share it only if you are comfortable with that.

## 3. Application window

Open CrystalDiskInfo from the main menu.

- Expected: the Overview with the real drives, without any password.
- If the window does not open or is empty: open the browser console (F12) and copy the errors. This is the least certain part (format of `ui/config`, DSM's Vue build).
- If it says the session is not authorised although you are an administrator, the API authentication is at fault:
  ```sh
  ls -l /usr/syno/synoman/webman/3rdparty/crystaldiskinfo/
  ls -l /usr/syno/synoman/webman/modules/authenticate.cgi
  ```
  and, in the browser's Network tab, the response of `api.cgi?m=state`.

## 4. Monitoring service

If the window says "The monitoring service is not running", download the diagnostic file from that screen and send it with the output of step 1.

If drives show as Unknown although `cdi scan` in step 2 read them, the reduced rights of the daemon are the cause; send `cdi-scan.json` from step 2 and a screenshot.

Then: Overview, Drive Health (attribute table, Hex/Dec), Temperature History (fills up over time), Alerts & Settings (change a setting, Apply, reopen), French (set DSM's language to Français).

## 5. Package life cycle

- Stop the package in Package Center: `cdi daemon` disappears within a few seconds (at most about 2 minutes) and `systemctl status pkg-crystaldiskinfo-monitor.service` shows it inactive.
- Start it again: the daemon comes back within a few seconds.
- Reboot the NAS: monitoring runs without opening the application (`ps` as in step 1).
- If you created the boot-up task of 0.1.0: after the reboot the application shows a yellow reminder. Delete the task in Control Panel › Task Scheduler, then click Done.
- Hard-drive hibernation, if you use it: drives still go to sleep, and the application shows them as asleep instead of waking them.

## 6. Self-test and notification

- Self-Tests › run a **short** test on one drive (about 2 minutes, safe on a running array). Progress shows, then the result appears in the log.
- Notification: lower the temperature alarm below a drive's current temperature in Alerts & Settings, Apply, click Refresh. A DSM desktop notification should appear. If its text is a key such as `crystaldiskinfo:notify:temperature` or shows `{0}`, tell me: the way `synodsmnotify` takes its arguments is one of the unverified points. Put the threshold back afterwards.

## 7. Uninstall

Uninstall from Package Center. Check that `/usr/local/lib/systemd/system/pkg-crystaldiskinfo-monitor.service` is gone and no `cdi` process is left. `/run/crystaldiskinfo` disappears at the next reboot; nothing else is left outside the package.

## Debug log

Everything the NAS side does is logged in `/var/packages/crystaldiskinfo/var/cdi.log` (API calls, how the service was started, the account and capabilities of the daemon, one line per drive when a scan result changes, notifications, errors caught in the browser). 
The easiest way to get it: **Download diagnostic file**, on the "service is not running" screen and in Alerts & Settings › About. The file also contains the state with serial numbers masked, the browser, and the sizes of the window elements.

## What I need back

`/tmp/cdi-scan.json`, `/tmp/cdi-mdstat.txt`, `/tmp/cdi-dev.txt`, a screenshot of the Overview, and for anything that failed: the step number and the output or console errors.
