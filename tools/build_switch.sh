#!/usr/bin/env bash
# Build Switch di WSL -> build-switch/*.nro.   tools/build_switch.sh [jobs]
set -euo pipefail
unset LDFLAGS CFLAGS CXXFLAGS CC CXX
export DEVKITPRO=/opt/devkitpro DEVKITA64=/opt/devkitpro/devkitA64
export PATH=$DEVKITPRO/portlibs/switch/bin:$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:/usr/bin:/bin
here="$(cd "$(dirname "$0")/.." && pwd)"
tree="${KRR_TREE:-$HOME/nx/ryuki-nx}"
[ "$here" = "$tree" ] || bash "$here/tools/sync.sh" "$tree"
cd "$tree"
aarch64-none-elf-cmake -S . -B build-switch -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=17 \
    -DPSX_SDL_BACKEND=SDL2 -DPSX_SDL3_FETCH=OFF -DPSX_DEBUG_TOOLS=OFF -DPSX_NETPLAY=OFF \
    -DPSX_RECOMP_UI=OFF -DPSX_ENABLE_VULKAN=OFF > build-switch.log 2>&1 || { tail -30 build-switch.log; exit 1; }
nice ninja -C build-switch -j "${1:-6}" >> build-switch.log 2>&1 || { grep -nE "error|undefined|FAILED" build-switch.log | head -40; exit 1; }
ls -la build-switch/*.nro
