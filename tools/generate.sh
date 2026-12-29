#!/usr/bin/env bash
# Menerjemahkan disc dan overlay ke C (generated/). Perlu diulang setelah mengubah
# game.toml bagian [recompiler]/[widescreen], symbols.toml, seeds/, atau aot/.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"
[ "$here" = "$tree" ] || bash "$here/tools/sync.sh" "$tree"
cd "$tree"
cue="$(ls disc/*.cue | head -1)"
nice python3 psxrecomp/psxrecomp_cli.py generate --disc "$cue" > gen.log 2>&1 || { tail -25 gen.log; exit 1; }
tail -2 gen.log
bash "$here/tools/fast_path.sh" "$tree/generated"
