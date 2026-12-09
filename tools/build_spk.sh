#!/bin/sh
# Builds the SPK with the SynoCommunity toolchain, from packaging/cross and packaging/spk:
# the same recipe that is submitted to SynoCommunity.
#
# usage: tools/build_spk.sh [ARCH] [local|release]
#   ARCH     spksrc arch, default x64-7.2 (DS920+); aarch64-7.2 for DS218play/DS223
#   local    (default) source archive made from the working tree; digests computed for it
#   release  source archive downloaded from the GitHub release tag, checked against
#            packaging/cross/crystaldiskinfo/digests, as SynoCommunity's CI does
#
# The spksrc tree (git clone https://github.com/SynoCommunity/spksrc.git, next to this
# script's parent) is copied into a Docker volume: toolchains cannot be unpacked onto a
# macOS bind mount (read-only directories in the archives, case-insensitive file system).
set -e
ARCH="${1:-x64-7.2}"
MODE="${2:-local}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="$(cat "$ROOT/VERSION")"
IMAGE="ghcr.io/synocommunity/spksrc:latest"
VOLUME="cdi-spksrc"
DIST_FILE="crystaldiskinfo-$VERSION.tar.gz"

[ -f "$ROOT/spksrc/mk/spksrc.spk.mk" ] || { echo "spksrc not found: git clone https://github.com/SynoCommunity/spksrc.git $ROOT/spksrc" >&2; exit 1; }
mkdir -p "$ROOT/build/spk" "$ROOT/build/src"
rm -f "$ROOT/build/src/$DIST_FILE"
if [ "$MODE" = local ]; then
    # same layout as GitHub's archive of the tag: CrystalDiskInfo_for_DSM-<version>/…
    (cd "$ROOT" && git ls-files -co --exclude-standard) | python3 -c '
import sys, tarfile, os
root, out, top = sys.argv[1], sys.argv[2], sys.argv[3]
with tarfile.open(out, "w:gz") as t:
    for f in sorted(l.strip() for l in sys.stdin):
        if f and os.path.isfile(os.path.join(root, f)):
            t.add(os.path.join(root, f), arcname=top + "/" + f, recursive=False)
' "$ROOT" "$ROOT/build/src/$DIST_FILE" "CrystalDiskInfo_for_DSM-$VERSION"
    echo "source archive from the working tree: build/src/$DIST_FILE"
elif [ "$MODE" != release ]; then
    echo "mode must be local or release" >&2; exit 2
fi

docker run --rm --platform linux/amd64 \
    -v "$VOLUME":/spksrc -v "$ROOT":/host:ro -v "$ROOT/build/spk":/out \
    -e ARCH="$ARCH" -e MODE="$MODE" -e DIST_FILE="$DIST_FILE" -w /spksrc "$IMAGE" sh -ec '
        if [ ! -f /spksrc/mk/spksrc.spk.mk ]; then
            echo "== first run: copying the spksrc tree into the volume"
            tar -C /host/spksrc --exclude="./.git" --exclude="work*" --exclude="./packages" -cf - . | tar -C /spksrc -xf -
        fi
        rm -rf /spksrc/cross/crystaldiskinfo /spksrc/spk/crystaldiskinfo /spksrc/distrib/crystaldiskinfo* /spksrc/packages/crystaldiskinfo_*.spk
        cp -r /host/packaging/cross/crystaldiskinfo /spksrc/cross/
        cp -r /host/packaging/spk/crystaldiskinfo /spksrc/spk/
        find /spksrc/cross/crystaldiskinfo /spksrc/spk/crystaldiskinfo -name .DS_Store -delete
        if [ "$MODE" = local ]; then
            mkdir -p /spksrc/distrib
            cp "/host/build/src/$DIST_FILE" /spksrc/distrib/
            rm -f /spksrc/cross/crystaldiskinfo/digests
            make -s -C /spksrc/cross/crystaldiskinfo digests
        fi
        cd /spksrc/spk/crystaldiskinfo
        make "arch-$ARCH"
        cp /spksrc/packages/crystaldiskinfo_*.spk /out/
    '
ls -l "$ROOT/build/spk"
