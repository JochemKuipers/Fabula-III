#!/usr/bin/env bash
# Start the native Linux build. RecompLauncher passes --play; the game itself does not take that flag.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
# The git checkout has the scripts; the built game lives in the Recomp Library install.
if [[ ! -x "$ROOT/recomp/out-linux/build/fable3" && -x "$HOME/Games/Recomp Library/fabula-iii/recomp/out-linux/build/fable3" ]]; then
  ROOT="$HOME/Games/Recomp Library/fabula-iii"
fi
BIN="$ROOT/recomp/out-linux/build/fable3"
if [[ ! -x "$BIN" ]]; then
  echo "Native Linux build missing. Run ./setup.sh first." >&2
  exit 1
fi
args=()
for a in "$@"; do
  [[ "$a" == "--play" ]] && continue
  args+=("$a")
done
export DXVK_WSI_DRIVER="${DXVK_WSI_DRIVER:-SDL3}"
cd "$(dirname "$BIN")"
exec "$BIN" --game "$ROOT/game" "${args[@]}"
