#!/bin/sh
# CrystalDiskInfo for DSM.
# The application and its web API run inside DSM without privileges. The monitoring is
# the systemd unit pkg-crystaldiskinfo-monitor.service, installed by DSM with the package
# (conf/systemd) and tied to the package: it starts and stops with it. This script asks
# systemd as well, in case DSM did not pull the unit in; --no-block because the unit is
# ordered after the package's own start job, which is running this script.

UNIT="pkg-crystaldiskinfo-monitor.service"

systemctl_cmd() {
    for sc in /bin/systemctl /usr/bin/systemctl; do
        if [ -x "${sc}" ]; then
            "${sc}" --no-block "$@" "${UNIT}" >/dev/null 2>&1
            return
        fi
    done
}

case "$1" in
    start)
        [ "$(id -u)" = "0" ] && systemctl_cmd start
        exit 0
        ;;
    stop)
        [ "$(id -u)" = "0" ] && systemctl_cmd stop
        exit 0
        ;;
    status)
        exit 0
        ;;
    log)
        exit 0
        ;;
    *)
        exit 1
        ;;
esac
