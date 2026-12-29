#!/usr/bin/env bash
# Salin sumber repo ke pohon build di WSL (ext4, jauh lebih cepat dari /mnt/d).
#   tools/sync.sh [pohon build]      bawaan: ~/nx/ryuki-nx
set -euo pipefail
src="$(cd "$(dirname "$0")/.." && pwd)"
dst="${1:-$HOME/nx/ryuki-nx}"
mkdir -p "$dst"
cd "$src"
rsync -a --delete src switch tests tools aot mods "$dst/"
rsync -a assets --exclude '*-reference.png' "$dst/"
for f in CMakeLists.txt codegen_setup.c codegen_setup.h game.toml game_options.toml symbols.toml psx_symbols.h VERSION; do
    cmp -s "$f" "$dst/$f" || cp "$f" "$dst/$f"
done
mkdir -p "$dst/seeds"
if [ -d seeds ]; then rsync -a seeds "$dst/"; fi
