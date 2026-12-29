#!/usr/bin/env bash
# Fetches the engine and the start window's library at the commits in framework.txt and applies our patches:
#   bash tools/get_sources.sh [ENGINE_REPOSITORY] [RECOMP_UI_REPOSITORY]      (a folder with a clone works too)
set -euo pipefail
cd "$(dirname "$0")/.."
pin() { sed -n "s/^$1 //p" framework.txt; }
get() {  # FOLDER REPOSITORY COMMIT PATCHES...
  local folder=$1 from=$2 commit=$3; shift 3
  if [ ! -e "$folder/.git" ]; then
    git init -q "$folder"
    git -C "$folder" config core.autocrlf false  # as their authors wrote it, or the patches do not fit
    git -C "$folder" fetch -q --depth 1 "$from" "$commit" 2>/dev/null || git -C "$folder" fetch -q "$from"
    git -C "$folder" -c advice.detachedHead=false checkout -q "$commit"
    for p in "$@"; do git -C "$folder" apply --whitespace=nowarn "$PWD/$p"; done
  fi
  echo "$folder: $(git -C "$folder" rev-parse --short HEAD), $# patches"
}
get engine "${1:-$(pin framework)}" "$(pin commit)" patches/*.patch
get recomp-ui "${2:-$(pin recomp-ui)}" "$(pin recomp-ui-commit)" patches/recomp-ui/*.patch
cp assets/icon.ico engine/assets/icon.ico  # until the setup has drawn the game's own (src/save_icon.cpp)
