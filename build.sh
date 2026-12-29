#!/usr/bin/env bash
# Builds the start program (Windows, Git Bash):  bash build.sh [ENGINE] [RECOMP_UI]
# The two folders are ps2-native-recomp and recomp-ui as tools/get_sources.sh fetches them. The engine's build tools (300 MB) and SDL2 are
# fetched first if they are missing, with the engine's own scripts.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
engine="$(cd "${1:-engine}" && pwd -W)" ui="$(cd "${2:-recomp-ui}" && pwd -W)"
[ -d "$engine/tools/portable/llvm-mingw" ] || powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$engine/scripts/portable.ps1"
[ -d "$engine/third_party/sdl2/lib" ] || sh "$engine/scripts/fetch_sdl2.sh"
export PATH="$(cygpath -u "$engine")/tools/portable/llvm-mingw/bin:$(cygpath -u "$engine")/tools/portable/ninja:$PATH"
"$engine/tools/portable/cmake/bin/cmake.exe" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DTP_ENGINE="$engine" -DRECOMP_UI_ROOT="$ui" > build/cmake.log 2>&1 || { tail -20 build/cmake.log; exit 1; }
ninja -C build > build/ninja.log 2>&1 || { grep -E "error|undefined" build/ninja.log | head -20; exit 1; }
echo "build/TreasurePlanetPS2.exe, $(stat -c %s build/TreasurePlanetPS2.exe) bytes"
