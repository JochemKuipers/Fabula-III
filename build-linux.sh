#!/usr/bin/env bash
# Native Linux build. Uses the generated code already produced from the player's default.xex.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
INSTALL="${1:-$ROOT}"
if [[ ! -f "$INSTALL/game/default.xex" && -f "$HOME/Games/Recomp Library/fabula-iii/game/default.xex" ]]; then
  INSTALL="$HOME/Games/Recomp Library/fabula-iii"
fi
SRC="$INSTALL"
[[ -f "$SRC/CMakeLists.txt" ]] || SRC="$INSTALL/recomp/src"
GEN_SRC="$INSTALL/recomp/src/generated/default"
OUT="$INSTALL/recomp/out-linux"
DXVK="${DXVK_NATIVE:-$INSTALL/recomp/tools/dxvk-native}"

if [[ ! -f "$GEN_SRC/fable_3_init.cpp" ]]; then
  echo "No generated code at $GEN_SRC" >&2
  exit 1
fi
if [[ ! -f "$SRC/CMakeLists.txt" ]]; then
  echo "No CMakeLists.txt for the native build." >&2
  exit 1
fi

need() { command -v "$1" >/dev/null || { echo "Missing $1" >&2; exit 1; }; }
need cmake
need ninja
need meson
need pkg-config
pkg-config --exists sdl3 libvkd3d-shader || { echo "Need SDL3 and vkd3d-shader development packages." >&2; exit 1; }

if [[ ! -f "$DXVK/lib/libdxvk_d3d11.so" ]]; then
  DXVK_SRC="$INSTALL/recomp/tools/dxvk-src"
  if [[ ! -f "$DXVK_SRC/meson.build" ]]; then
    git clone --depth 1 --branch v3.2.1 https://github.com/doitsujin/dxvk.git "$DXVK_SRC"
  fi
  meson setup "$DXVK_SRC/build-native" "$DXVK_SRC" --buildtype release --prefix "$DXVK" \
    -Dnative_sdl3=enabled -Dnative_sdl2=disabled -Dnative_glfw=disabled
  meson compile -C "$DXVK_SRC/build-native"
  meson install -C "$DXVK_SRC/build-native"
fi

mkdir -p "$OUT/generated"
# Linux guest loads need the same +0x1000 physical offset as Windows.
if [[ ! -f "$OUT/generated/fable_3_init.cpp" || "$GEN_SRC/fable_3_init.cpp" -nt "$OUT/generated/fable_3_init.cpp" ]]; then
  cp -a "$GEN_SRC/." "$OUT/generated/"
fi
python3 - "$OUT/generated/fable_3_pch.h" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
t = p.read_text()
old = "#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)\n#define REX_PHYS_HOST_OFFSET(addr) (((u32)(addr) >= 0xE0000000u) ? 0x1000u : 0u)"
new = "#if 1 /* native Linux uses the Windows physical layout */\n#define REX_PHYS_HOST_OFFSET(addr) (((u32)(addr) >= 0xE0000000u) ? 0x1000u : 0u)"
if old not in t and new not in t:
    raise SystemExit("generated pch physical-offset block not found")
if old in t:
    p.write_text(t.replace(old, new, 1))
PY

cmake -S "$SRC" -B "$OUT/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DNX_GEN="$OUT/generated" -DDXVK_NATIVE="$DXVK"
cmake --build "$OUT/build" -j"$(nproc)"
cp -a "$DXVK/lib/libdxvk_d3d11.so"* "$DXVK/lib/libdxvk_dxgi.so"* "$OUT/build/"
echo "Built $OUT/build/fable3"
echo "Run: $OUT/build/fable3 --game \"$INSTALL/game\""
