#!/usr/bin/env bash
# Pohon framework yang sudah diubah -> patches/psxrecomp-switch.patch
#   tools/make_patch.sh      butuh jaringan sekali, untuk mengambil versi aslinya
set -euo pipefail
export PATH=/usr/bin:/bin
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"; orig="$tree/t/orig"; rev=379565a6
if [ ! -d "$orig/runtime" ]; then
    git clone -q --filter=blob:none --no-checkout https://github.com/mstan/psxrecomp "$orig"
    git -C "$orig" checkout -q $rev
fi
tmp="$(mktemp -d)"; ln -s "$orig" "$tmp/a"; ln -s "$tree/psxrecomp" "$tmp/b"; cd "$tmp"
for d in runtime recompiler/src tools cmake CMakeLists.txt; do
    [ -e "a/$d" ] && diff -ruN -x __pycache__ -x overlay_codegen_hash.h -x '*.log' "a/$d" "b/$d" || true
done | sed -E '/^(---|\+\+\+) /s/\t.*//; /^diff -ruN/d' > "$here/patches/psxrecomp-switch.patch"
rm -r "$tmp"
grep '^+++' "$here/patches/psxrecomp-switch.patch"
# Bukti: versi asli + patch = pohon yang dipakai build.
chk="$(mktemp -d)"; cp -r "$orig/runtime" "$orig/recompiler" "$orig/tools" "$chk/"
patch -s -d "$chk" -p1 < "$here/patches/psxrecomp-switch.patch"
diff -rq -x __pycache__ -x overlay_codegen_hash.h "$chk/runtime" "$tree/psxrecomp/runtime" && echo "patch cocok"
rm -r "$chk"
