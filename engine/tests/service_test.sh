#!/bin/sh
# Integration test of the monitoring service as DSM runs it (run as root in a container).
#   - started as root by systemd (pkg-crystaldiskinfo-monitor.service), with the unit's
#     capability bounding set, the daemon becomes the package's account;
#   - what version 0.1.0 leaves behind ("cdi service" from its supervisor or a boot-up task)
#     is handed over without starting a second daemon, and a boot-up task is reported.
# usage: service_test.sh /path/to/cdi (built with DEV=1)
set -e
CDI="$1"
PKG=/var/packages/crystaldiskinfo
UNIT="$(dirname "$0")/../../packaging/spk/crystaldiskinfo/src/conf/systemd/pkg-crystaldiskinfo-monitor.service"
useradd -m cdipkg 2>/dev/null || true
rm -rf "$PKG" /run/crystaldiskinfo /run/crystaldiskinfo.daemon.lock
mkdir -p "$PKG/target/bin" "$PKG/var"
cp "$CDI" "$PKG/target/bin/cdi"
touch "$PKG/enabled"
chown -R cdipkg "$PKG/var"

fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
cgi() {   # method, query
    runuser -u cdipkg -- env CDI_DEV_NOAUTH=1 CDI_DEV_USER=nasadmin CDI_VAR="$PKG/var" \
        REQUEST_METHOD="$1" QUERY_STRING="$2" CONTENT_LENGTH=0 "$PKG/target/bin/cdi" cgi </dev/null | tail -1
}
daemons() { ps -C cdi -o args= | grep -c 'cdi daemon' || true; }

# 1. systemd start: ExecStart as root, bounding set from the unit file
BND=$(sed -n 's/^CapabilityBoundingSet=//p' "$UNIT" | tr 'A-Z ' 'a-z\n' | sed 's/^cap_/+/' | paste -sd, -)
EXEC=$(sed -n 's/^ExecStart=//p' "$UNIT")
[ -n "$BND" ] && [ -n "$EXEC" ] && ok "unit file read (bounding set $BND)" || ko "unit file"
env CDI_ENABLED_FLAG="$PKG/enabled" setpriv --bounding-set -all,"$BND" $EXEC &
UNITPID=$!
for i in $(seq 1 40); do [ -s /run/crystaldiskinfo/daemon.pid ] && break; sleep 0.25; done
[ -s /run/crystaldiskinfo/daemon.pid ] && ok "daemon started" || ko "daemon did not start: $(tail -3 $PKG/var/cdi.log)"
DPID=$(cat /run/crystaldiskinfo/daemon.pid)
[ "$(ps -o user= -p "$DPID")" = cdipkg ] && ok "daemon runs as the service account" || ko "daemon account: $(ps -o user=,args= -p "$DPID")"
CAPS=$(awk '/^CapEff|^CapPrm|^CapBnd|^CapInh|^CapAmb/ {printf "%s ", $2}' /proc/$DPID/status)
# only bits 2 (DAC_READ_SEARCH), 17 (SYS_RAWIO), 21 (SYS_ADMIN) may be set: mask 0x220004
okcaps=1; for c in $CAPS; do [ $(( 0x$c & ~0x220004 )) -eq 0 ] || okcaps=0; done
[ $okcaps = 1 ] && ok "capabilities limited ($CAPS)" || ko "capabilities: $CAPS"
[ "$(stat -c %U /run/crystaldiskinfo/state.json)" = cdipkg ] && ok "state written by the service account" || ko "state owner"
r=$(cgi GET m=state); echo "$r" | grep -q '"serviceRunning":true' && ok "web API sees the service" || ko "web API: $r"

# 2. a second daemon refuses to run
$EXEC; [ "$(daemons)" = 1 ] && ok "second daemon exits (lock)" || ko "$(daemons) daemons"
grep -q 'already running' "$PKG/var/cdi.log" && ok "  logged" || ko "lock not logged"

# 3. supervisor of 0.1.0 after the upgrade: "cdi service <pkgDir>" (no systemctl here: direct fallback)
"$PKG/target/bin/cdi" service "$PKG" >/dev/null; sleep 1
[ "$(daemons)" = 1 ] && ok "0.1.0 supervisor hand-over starts no second daemon" || ko "$(daemons) daemons"
[ ! -e "$PKG/var/legacy-boot-task" ] && ok "  not reported as a boot-up task" || ko "supervisor reported as boot task"

# 4. boot-up task of 0.1.0: "cdi service"
"$PKG/target/bin/cdi" service >/dev/null; sleep 1
[ "$(daemons)" = 1 ] && ok "boot-up task starts no second daemon" || ko "$(daemons) daemons"
[ "$(stat -c %U "$PKG/var/legacy-boot-task" 2>/dev/null)" = cdipkg ] && ok "  boot-up task recorded" || ko "boot task marker"
r=$(cgi GET m=state); echo "$r" | grep -q '"legacyTask":true' && ok "  reported to the application" || ko "legacyTask: $r"
r=$(cgi POST m=legacytask); r=$(cgi GET m=state); echo "$r" | grep -q '"legacyTask":false' && ok "  reminder dismissed" || ko "dismiss: $r"
r=$(cgi POST m=unlock); echo "$r" | grep -q 'unknown_method' && ok "password function gone" || ko "unlock: $r"
r=$(runuser -u cdipkg -- "$PKG/target/bin/cdi" service 2>&1 || true); echo "$r" | grep -q 'no longer needed' && ok "cdi service refused without root" || ko "$r"

# 5. systemctl stop: SIGTERM
kill -TERM "$UNITPID"; wait "$UNITPID" 2>/dev/null || true
[ "$(daemons)" = 0 ] && [ ! -e /run/crystaldiskinfo/daemon.pid ] && ok "daemon stops on SIGTERM" || ko "still running: $(daemons)"

# 6. fallback without systemd, stopped with the package
"$PKG/target/bin/cdi" service "$PKG" >/dev/null
for i in $(seq 1 20); do [ "$(daemons)" = 1 ] && break; sleep 0.25; done
[ "$(daemons)" = 1 ] && ok "fallback starts the daemon when systemd is not usable" || ko "fallback: $(daemons)"
pkill -f 'cdi daemon' || true
exit $fail
