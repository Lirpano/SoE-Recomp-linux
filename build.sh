#!/usr/bin/env bash
# Set up the frameworks, recompile your ROM and build the native Linux binary.
# Usage: ./build.sh [path/to/Secret of Evermore (USA).sfc]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROM="${1:-$ROOT/Secret of Evermore (USA).sfc}"
for tool in git cmake cargo python3 cc c++; do
  command -v "$tool" >/dev/null || { echo "Missing tool: $tool (see README.md)" >&2; exit 1; }
done
[ -f "$ROM" ] || { echo "ROM not found: $ROM" >&2; exit 1; }
ROM="$(cd "$(dirname "$ROM")" && pwd)/$(basename "$ROM")"
cd "$ROOT"
./setup.sh
bash tools/regen.sh --rom "$ROM"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
echo "Done. Start with ./launcher.sh"
