#!/usr/bin/env bash
# Start the game through its settings launcher.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$ROOT/build/SecretOfEvermoreSNESRecomp"
ROM="$ROOT/Secret of Evermore (USA).sfc"
[ -x "$BIN" ] || { echo "Not built yet. Run ./build.sh first." >&2; exit 1; }
cd "$ROOT/build"
if [ -f "$ROM" ]; then exec "$BIN" --rom "$ROM" --launcher "$@"; fi
exec "$BIN" --launcher "$@"
