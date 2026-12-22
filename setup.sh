#!/usr/bin/env bash
# Linux prepare step for RecompLauncher (and a manual setup). Extracts the disc
# and runs codegen with the Windows launcher under umu/Proton, then builds the
# native Linux game. Play does not use Proton.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
RECOMP="$ROOT/recomp"
TOOLS="$RECOMP/tools"
DOWNLOADS="$RECOMP/downloads"
SYSROOT="$TOOLS/winsysroot"
LOG="$RECOMP/setup.log"
LAUNCHER="$ROOT/Fable3Launcher.exe"

XWIN_VER="0.10.0"
XWIN_TGZ="xwin-${XWIN_VER}-x86_64-unknown-linux-musl.tar.gz"
XWIN_URL="https://github.com/Jake-Shadle/xwin/releases/download/${XWIN_VER}/${XWIN_TGZ}"
XWIN_SHA="d870eb4b2f390878af6da1ccd3cf321d22fcb72720984853b4be732ae597fc88"

CMAKE_VER="4.4.2"
NINJA_VER="1.13.1"
LLVM_VER="22.1.8"
LLVM_SHA="df0e1ecf16caf3489a272a5eea4eec9b0d82878f6477fa309504f918a0006384"

say() {
  local line
  line="$(date +%H:%M:%S) $*"
  printf '%s\n' "$line"
  mkdir -p "$RECOMP"
  printf '%s\n' "$line" >>"$LOG"
}

die() {
  local code="$1"; shift
  say "$*"
  exit "$code"
}

wine_path() {
  local p
  p="$(realpath "$1")"
  printf 'Z:%s\n' "${p//\//\\}"
}

need_cmd() { command -v "$1" >/dev/null 2>&1; }

clang_major() {
  "$1" --version 2>/dev/null | sed -n 's/.*clang version \([0-9][0-9]*\).*/\1/p' | head -1
}

download() {
  local url="$1" dest="$2" name="$3"
  if [[ -f "$dest" ]]; then return 0; fi
  say "Downloading $name… $url"
  mkdir -p "$(dirname "$dest")"
  curl -L --fail --retry 3 -o "$dest.part" "$url"
  mv "$dest.part" "$dest"
}

check_sha() {
  local file="$1" expect="$2"
  local got
  got="$(sha256sum "$file" | awk '{print $1}')"
  [[ "$got" == "$expect" ]] || die 4 "SHA-256 mismatch for $(basename "$file"): $got"
}

umu_launcher() {
  need_cmd umu-run || die 4 "umu-run is not installed. RecompLauncher on Linux needs umu-launcher."
  local prefix="${WINEPREFIX:-}"
  if [[ -z "$prefix" && -d "$HOME/.local/share/com.recomplauncher.app/proton/pfx" ]]; then
    prefix="$HOME/.local/share/com.recomplauncher.app/proton/pfx"
  fi
  # A Unix DOTNET_BUNDLE_EXTRACT_BASE_DIR makes the single-file launcher fail under Wine.
  unset DOTNET_BUNDLE_EXTRACT_BASE_DIR
  local -a env=(GAMEID="${GAMEID:-umu-default}")
  [[ -n "$prefix" ]] && env+=(WINEPREFIX="$prefix")
  if [[ -n "$prefix" && "$prefix" == */pfx ]]; then
    env+=(STEAM_COMPAT_DATA_PATH="${prefix%/pfx}")
  fi
  [[ -d "$HOME/.local/share/Steam" ]] && env+=(STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam")
  if [[ -z "${PROTONPATH:-}" ]]; then
    local p
    for p in \
      "$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton11-17" \
      "$HOME/.steam/root/compatibilitytools.d/GE-Proton11-17" \
      "$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton11-17-x86_64"
    do
      if [[ -x "$p/proton" ]]; then env+=(PROTONPATH="$p"); break; fi
    done
  fi
  env "${env[@]}" umu-run "$LAUNCHER" "$@"
}

pick_toolchain() {
  CMAKE="$(command -v cmake || true)"
  NINJA="$(command -v ninja || true)"
  CLANG="$(command -v clang || true)"
  CLANGXX="$(command -v clang++ || true)"
  LLVMRC="$(command -v llvm-rc || true)"
  if [[ -n "$CLANG" ]]; then
    local maj
    maj="$(clang_major "$CLANG")"
    if [[ -z "$maj" || "$maj" -lt 22 ]]; then CLANG=""; CLANGXX=""; fi
  fi
  if [[ -x "$TOOLS/cmake/bin/cmake" ]]; then CMAKE="$TOOLS/cmake/bin/cmake"; fi
  if [[ -x "$TOOLS/ninja/ninja" ]]; then NINJA="$TOOLS/ninja/ninja"; fi
  if [[ -x "$TOOLS/llvm-linux/bin/clang" ]]; then
    CLANG="$TOOLS/llvm-linux/bin/clang"
    CLANGXX="$TOOLS/llvm-linux/bin/clang++"
    LLVMRC="$TOOLS/llvm-linux/bin/llvm-rc"
  fi
}

install_linux_tools() {
  pick_toolchain
  if [[ -z "$CMAKE" ]]; then
    download "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VER}/cmake-${CMAKE_VER}-linux-x86_64.tar.gz" \
      "$DOWNLOADS/cmake-${CMAKE_VER}-linux-x86_64.tar.gz" "CMake"
    mkdir -p "$TOOLS/cmake.tmp"
    tar -xzf "$DOWNLOADS/cmake-${CMAKE_VER}-linux-x86_64.tar.gz" -C "$TOOLS/cmake.tmp"
    rm -rf "$TOOLS/cmake"
    mv "$TOOLS/cmake.tmp"/cmake-*-linux-x86_64 "$TOOLS/cmake"
    rm -rf "$TOOLS/cmake.tmp"
  fi
  if [[ -z "$NINJA" ]]; then
    download "https://github.com/ninja-build/ninja/releases/download/v${NINJA_VER}/ninja-linux.zip" \
      "$DOWNLOADS/ninja-linux.zip" "Ninja"
    mkdir -p "$TOOLS/ninja"
    python3 -c "import zipfile; zipfile.ZipFile('$DOWNLOADS/ninja-linux.zip').extract('ninja', '$TOOLS/ninja')"
    chmod +x "$TOOLS/ninja/ninja"
  fi
  pick_toolchain
  if [[ -z "$CLANG" || -z "$LLVMRC" ]] || ! need_cmd lld-link; then
    download "https://github.com/llvm/llvm-project/releases/download/llvmorg-${LLVM_VER}/LLVM-${LLVM_VER}-Linux-X64.tar.xz" \
      "$DOWNLOADS/LLVM-${LLVM_VER}-Linux-X64.tar.xz" "LLVM"
    check_sha "$DOWNLOADS/LLVM-${LLVM_VER}-Linux-X64.tar.xz" "$LLVM_SHA"
    mkdir -p "$TOOLS/llvm-linux.tmp"
    tar -xJf "$DOWNLOADS/LLVM-${LLVM_VER}-Linux-X64.tar.xz" -C "$TOOLS/llvm-linux.tmp"
    rm -rf "$TOOLS/llvm-linux"
    mv "$TOOLS/llvm-linux.tmp"/LLVM-* "$TOOLS/llvm-linux"
    rm -rf "$TOOLS/llvm-linux.tmp"
  fi
  pick_toolchain
  [[ -n "$CMAKE" && -n "$NINJA" && -n "$CLANG" && -n "$CLANGXX" ]] || die 4 "CMake, Ninja or clang is still missing."
  export PATH="$(dirname "$CLANG"):$TOOLS/ninja:$PATH"
}

install_xwin() {
  if [[ -f "$SYSROOT/crt/include/vector" || -f "$SYSROOT/crt/include/yvals.h" ]]; then
    say "MSVC CRT and Windows SDK already unpacked."
    return 0
  fi
  [[ "$ACCEPT_LICENSE" == 1 ]] || die 3 "Microsoft Visual Studio Build Tools 2026 (C++) are needed and their license was not accepted."
  local xwin="$TOOLS/xwin/xwin"
  if [[ ! -x "$xwin" ]]; then
    download "$XWIN_URL" "$DOWNLOADS/$XWIN_TGZ" "xwin"
    check_sha "$DOWNLOADS/$XWIN_TGZ" "$XWIN_SHA"
    mkdir -p "$TOOLS/xwin"
    tar -xzf "$DOWNLOADS/$XWIN_TGZ" -C "$TOOLS/xwin"
    local found
    found="$(find "$TOOLS/xwin" -type f -name xwin | head -1)"
    [[ -n "$found" ]] || die 4 "xwin binary missing from the release tarball."
    chmod +x "$found"
    xwin="$found"
  fi
  say "Downloading the MSVC CRT and Windows SDK (xwin). This accepts the Microsoft license."
  "$xwin" --accept-license --arch x86_64 --manifest-version 18 \
    --cache-dir "$TOOLS/xwin-cache" splat --output "$SYSROOT"
  [[ -f "$SYSROOT/crt/include/vector" || -f "$SYSROOT/crt/include/yvals.h" ]] || die 4 "xwin splat did not produce the MSVC headers."
}

self_check() {
  [[ "$(wine_path /tmp)" == 'Z:\tmp' ]] || { echo "wine_path failed"; exit 1; }
  echo "setup.sh self-check ok"
}

# --- args (same as Fable3Launcher --setup) ---
GAME_ISO=""
ACCEPT_LICENSE=0
PTBR=0
for a in "$@"; do
  case "$a" in
    --setup) ;;
    --game=*) GAME_ISO="${a#--game=}" ;;
    --accept-build-tools-license) ACCEPT_LICENSE=1 ;;
    --ptbr) PTBR=1 ;;
    --self-check) self_check; exit 0 ;;
    --ptbr=*) ;;
    --resolution_scale=*|--upscaler=*|--upscale_quality=*|--fps_limit=*|--fullscreen=*|--vsync=*|--show_fps_overlay=*|--mnk_mode=*) ;;
    *) ;;
  esac
done

if [[ "${1:-}" == "--self-check" ]]; then self_check; exit 0; fi

mkdir -p "$RECOMP" "$TOOLS" "$DOWNLOADS"
: >"$LOG"

[[ -f "$LAUNCHER" ]] || die 4 "Fable3Launcher.exe is missing next to setup.sh."

# 1. Game files
if [[ -f "$ROOT/game/default.xex" && -d "$ROOT/game/data" ]]; then
  say "Game files already installed and verified."
else
  [[ -n "$GAME_ISO" ]] || die 7 "No game files: pass the Fable III disc image with --game=<file.iso>."
  # RecompLauncher may pass a Wine path when it thinks the step is a Windows exe.
  if [[ "$GAME_ISO" == [Zz]:* ]]; then
    GAME_ISO="/${GAME_ISO:2}"
    GAME_ISO="${GAME_ISO//\\//}"
  fi
  [[ -f "$GAME_ISO" ]] || die 7 "No game files: pass the Fable III disc image with --game=<file.iso>."
  code=0
  umu_launcher --extract-only "--game=$(wine_path "$GAME_ISO")" || code=$?
  (( code == 0 )) || die "$code" "Extracting the disc failed."
fi

# already built?
if [[ -x "$ROOT/recomp/out-linux/build/fable3" ]]; then
  say "The game is already recompiled."
  exit 0
fi

# 2. Codegen (Windows rexglue under umu)
code=0
umu_launcher --unpack-and-codegen || code=$?
(( code == 0 )) || die "$code" "rexglue codegen failed. See recomp/build.log."

# 3. Native Linux build (SDL3, DXVK Native, vkd3d-shader)
say "Installing the Linux build tools…"
install_linux_tools
[[ -f "$RECOMP/src/generated/default/fable_3_init.cpp" ]] || die 5 "No generated code after rexglue codegen."
say "Building the native Linux game…"
"$ROOT/build-linux.sh" "$ROOT" >>"$RECOMP/build.log" 2>&1 || die 5 "Native Linux build failed. See recomp/build.log."
[[ -x "$ROOT/recomp/out-linux/build/fable3" ]] || die 5 "The build finished but the native Linux binary is missing. See recomp/build.log."

if (( PTBR )); then
  umu_launcher --translation-apply on || say "Installing the translation failed."
fi

code=0
umu_launcher --stamp-build || code=$?
(( code == 0 )) || die 5 "Stamping the build failed."
say "Done. The game is ready to play."
exit 0
