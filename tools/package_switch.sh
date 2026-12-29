#!/usr/bin/env bash
# Susun folder SD card dari build-switch/ yang sudah jadi.
#   tools/package_switch.sh [--nro-only]
# Hasil: output/switch/kamen-rider-ryuki-nx/, disalin ke akar SD card. Hanya untuk
# konsol sendiri: NRO memuat kode terjemahan dari disc, textures.pak karya orang lain.
# save, setelan, dan log yang ada di folder hasil tidak disentuh.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"; build="$tree/build-switch"
app="$here/output/switch/kamen-rider-ryuki-nx"
nro=kamen-rider-ryuki-nx.nro
for f in $nro game.toml game_options.toml bios/openbios.bin mods/bundled; do
    [ -e "$build/$f" ] || { echo "package_switch: $build/$f belum ada, jalankan tools/build_switch.sh" >&2; exit 1; }
done
mkdir -p "$app/disc" "$app/bios" "$app/mods"
cp "$build/$nro" "$app/"
if [ "${1:-}" != --nro-only ]; then
    cp "$build/game.toml" "$build/game_options.toml" "$app/"
    cp "$build/bios/openbios.bin" "$app/bios/"
    [ ! -e "$build/bios/OpenBIOS.LICENSE" ] || cp "$build/bios/OpenBIOS.LICENSE" "$app/bios/"
    rsync -a --delete "$build/mods/bundled" "$app/mods/"
    rsync -a "$here/"*.cue "$here/"*.bin "$app/disc/"
    rsync -a "$tree/hd/textures.pak" "$app/textures.pak"
    [ ! -e "$tree/hd/video.pak" ] || rsync -a "$tree/hd/video.pak" "$app/video.pak"
fi
du -sh "$app"; find "$app" -type f | sed "s|$here/||" | sort
