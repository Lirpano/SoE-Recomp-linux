#!/usr/bin/env bash
# Fetch the two framework repositories at the pinned commits (framework_pins.txt)
# and apply this port's patches. Safe to run again.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

fetch() { # <dir> <url> <patch>
  local dir=$1 url=$2 patch=$3 sha
  sha=$(sed -n "s/^$dir=//p" framework_pins.txt)
  if [ -f "$dir/.port_ready" ]; then echo "$dir: already set up"; return; fi
  mkdir -p "$dir"
  [ -d "$dir/.git" ] || git -C "$dir" init -q
  git -C "$dir" fetch -q --depth 1 "$url" "$sha"
  git -C "$dir" checkout -q -f FETCH_HEAD
  git -C "$dir" apply "../$patch"
  touch "$dir/.port_ready"
  echo "$dir: ready at ${sha:0:12}"
}

fetch snesrecomp https://github.com/RetroPortingToolKit/snesrecomp.git patches/snesrecomp_fixes.patch
fetch recomp-ui  https://github.com/mstan/recomp-ui.git patches/recomp_ui_fixes.patch
cp patches/snes_modern_launcher.cpp recomp-ui/src/common/
