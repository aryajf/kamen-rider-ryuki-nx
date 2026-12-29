#!/usr/bin/env bash
# Build PC di WSL.   tools/build_pc.sh gl | dk | rel
#   gl  renderer OpenGL, gambar acuan           -> build-pc
#   dk  renderer Switch di atas tiruan deko3d   -> build-dk
#   rel sama dengan dk tanpa alat debug, untuk mengukur beban CPU -> build-rel
set -euo pipefail
# Profil toolchain retcomm memasang flag Clang; build PC memakai gcc sistem.
unset LDFLAGS CFLAGS CXXFLAGS CC CXX
export PATH=/usr/bin:/bin:/usr/local/bin
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"
[ "$here" = "$tree" ] || bash "$here/tools/sync.sh" "$tree"
cd "$tree"
debug=ON
case "${1:-gl}" in
    gl) dir=build-pc; opt=() ;;
    dk) dir=build-dk; opt=(-DKRR_DEKO3D_SHIM=ON) ;;
    rel) dir=build-rel; opt=(-DKRR_DEKO3D_SHIM=ON); debug=OFF ;;
    *) echo "gl, dk, atau rel" >&2; exit 2 ;;
esac
CC=/usr/bin/cc CXX=/usr/bin/c++ /usr/bin/cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPSX_SDL_BACKEND=SDL2 -DPSX_SDL3_FETCH=OFF -DPSX_DEBUG_TOOLS=$debug -DPSX_NETPLAY=OFF \
    -DPSX_RECOMP_UI=OFF -DPSX_ENABLE_VULKAN=OFF "${opt[@]}" > "$dir.log" 2>&1 || { tail -30 "$dir.log"; exit 1; }
nice ninja -C "$dir" >> "$dir.log" 2>&1 || { grep -nE "error|undefined|FAILED" "$dir.log" | head -40; exit 1; }
echo "ok: $dir"
