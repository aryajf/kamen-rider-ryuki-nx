#!/usr/bin/env bash
# FFmpeg dari paket Ubuntu, diekstrak ke pohon build (<pohon>/ffmpeg) tanpa memasangnya ke sistem.
# Dipakai tools/make_video.sh dan build PC.
set -euo pipefail
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"; d="$tree/ffmpeg"
[ ! -x "$d/root/usr/bin/ffmpeg" ] || exit 0
mkdir -p "$d/deb"; cd "$d/deb"
apt-get install -s --no-install-recommends ffmpeg libavcodec-dev | awk '/^Inst/{print $2}' | xargs -P4 -n 25 apt-get download > /dev/null
for f in *.deb; do dpkg -x "$f" "$d/root"; done
