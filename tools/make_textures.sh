#!/usr/bin/env bash
# TEXTURES_HD -> textures.pak (di pohon build WSL). Hasilnya jangan diunggah.
# Ditambah <pohon>/hd/extra: gambar disc yang tidak ada di paket, dibesarkan AI (tools/upscale/README.md).
set -euo pipefail
export PATH=/usr/bin:/bin
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"
out="$tree/hd"; mkdir -p "$out"
inc="$tree/psxrecomp/runtime/third_party"
gcc -O3 -march=native -c "$here/tools/hdpack/bc7enc.c" -o "$out/bc7enc.o"
g++ -O3 -march=native -std=c++17 -I"$inc" -I"$here/tools/hdpack" "$here/tools/hdpack/hdpack.cpp" "$out/bc7enc.o" -o "$out/hdpack" -lpthread
[ ! -d "$out/extra" ] || export KRR_EXTRA="$out/extra"
nice "$out/hdpack" ${1:-} "${KRR_TEXTURES:-$here/TEXTURES_HD}" ${1:+} $([ "${1:-}" = --info ] || echo "$out/textures.pak")
