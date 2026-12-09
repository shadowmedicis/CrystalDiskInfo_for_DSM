#!/bin/sh
# Renders every section of the interface with demo data. Runs inside docker/uitest.Dockerfile.
#   docker run --rm -v "$PWD":/src cdi-dsm-uitest sh tools/screenshots.sh [outdir]
set -e
OUT=${1:-/src/build/screenshots}
mkdir -p "$OUT"
make -C /src/engine BUILD=/tmp/b DEV=1 -j8 >/dev/null
python3 /src/tools/dev_server.py /tmp/b/cdi 8765 > /tmp/dev-server.log 2>&1 &
SERVER=$!
sleep 2
cat /tmp/dev-server.log
# a few history points so the charts are not empty
i=0; while [ $i -lt 4 ]; do curl -s -X POST -d '{}' 'http://localhost:8765/api.cgi?m=refresh' >/dev/null 2>&1 || true; i=$((i+1)); sleep 1; done
shot() {
  chromium --headless=new --no-sandbox --disable-gpu --hide-scrollbars --window-size=1240,${3:-830} \
    --virtual-time-budget=6000 --screenshot="$OUT/$1.png" "http://localhost:8765/?$2" >/dev/null 2>&1
  echo "  $OUT/$1.png"
}
# a week of plausible history for the temperature chart (demo data)
python3 /src/tools/seed_history.py "$(sed -n 's/.*(data in \(.*\)).*/\1/p' /tmp/dev-server.log | head -1)/var"
shot 1-overview "view=overview"
shot 2-health "view=health&sel=sata4" 1000
shot 3-temperature "view=temperature"
shot 4-selftests "view=selftests" 1000
shot 5-settings "view=settings"
shot 6-settings-fr "view=settings&lang=fre"
shot 7-health-nvme-fr "view=health&sel=nvme0n1&lang=fre" 1000
shot 8-about "view=settings&tab=About"
kill $SERVER
# service not running: same server without the monitoring service
CDI_DEV_NO_DAEMON=1 python3 /src/tools/dev_server.py /tmp/b/cdi 8766 &
SERVER=$!
sleep 2

chromium --headless=new --no-sandbox --disable-gpu --hide-scrollbars --window-size=1240,830 --virtual-time-budget=6000 --screenshot="$OUT/9-service-stopped.png" "http://localhost:8766/?view=overview" >/dev/null 2>&1; echo "  $OUT/9-service-stopped.png"
kill $SERVER
