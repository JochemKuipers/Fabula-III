#!/usr/bin/env bash
# Linux prepare step. Extracts the disc, recompiles it with a native rexglue,
# and builds the native Linux game. Play and setup do not use Proton.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$SCRIPT_DIR"
INSTALL="$HOME/Games/Recomp Library/fabula-iii"
# The git checkout has the scripts; the game install lives in the Recomp Library.
if [[ ! -f "$ROOT/game/default.xex" && -d "$INSTALL" ]]; then
  ROOT="$INSTALL"
fi
RECOMP="$ROOT/recomp"
TOOLS="$RECOMP/tools"
LOG="$RECOMP/setup.log"
SDK_URL="https://github.com/himdo/rexglue-sdk.git"
SDK_COMMIT="22ef700ec173234a8ed69398a3c91bb0726218a3"
XEX_SHA="fc725386570788ee08b72a3bff06cf8227c17922e322fe45860348dda31ddd54"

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

find_file() {
  local rel="$1" candidate
  for candidate in "$SCRIPT_DIR/$rel" "$ROOT/$rel" "$INSTALL/$rel"; do
    if [[ -e "$candidate" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

self_check() {
  local tool
  tool="$(find_file tools/extract_xiso.py)" || { echo "extract_xiso.py missing"; exit 1; }
  python3 "$(dirname "$tool")/test_extract_xiso.py"
  echo "setup.sh self-check ok"
}

GAME_ISO=""
PTBR=0
for a in "$@"; do
  case "$a" in
    --setup) ;;
    --game=*) GAME_ISO="${a#--game=}" ;;
    --ptbr) PTBR=1 ;;
    --self-check) self_check; exit 0 ;;
    *) ;;
  esac
done

if [[ "${1:-}" == "--self-check" ]]; then self_check; exit 0; fi

mkdir -p "$RECOMP" "$TOOLS"
: >"$LOG"

if [[ "$GAME_ISO" == [Zz]:* ]]; then
  GAME_ISO="/${GAME_ISO:2}"
  GAME_ISO="${GAME_ISO//\\//}"
fi

# 1. Game files
if [[ -f "$ROOT/game/default.xex" && -d "$ROOT/game/data" ]]; then
  got="$(sha256sum "$ROOT/game/default.xex" | awk '{print $1}')"
  [[ "$got" == "$XEX_SHA" ]] || die 2 "game/default.xex is a different version of Fable III."
  say "Game files already installed and verified."
else
  [[ -n "$GAME_ISO" && -f "$GAME_ISO" ]] || die 7 "No game files: pass the Fable III disc image with --game=<file.iso>."
  EXTRACT="$(find_file tools/extract_xiso.py)" || die 4 "tools/extract_xiso.py is missing."
  say "Extracting the disc…"
  python3 "$EXTRACT" "$GAME_ISO" "$ROOT/game" >>"$LOG"
  got="$(sha256sum "$ROOT/game/default.xex" | awk '{print $1}')"
  if [[ "$got" != "$XEX_SHA" ]]; then
    rm -f "$ROOT/game/default.xex"
    die 2 "This disc image holds a different version of Fable III."
  fi
  [[ -d "$ROOT/game/data" ]] || die 2 "The disc image has no data folder."
  say "Game files installed."
fi

if [[ -x "$ROOT/recomp/out-linux/build/fable3" ]]; then
  if (( PTBR )); then
    PTBR_DATA="$(find_file translation/pt-br.json.gz)" || die 4 "translation/pt-br.json.gz is missing."
    PTBR_TOOL="$(find_file tools/apply_ptbr.py)" || die 4 "tools/apply_ptbr.py is missing."
    python3 "$PTBR_TOOL" "$ROOT/game" "$RECOMP" "$PTBR_DATA" on
  fi
  say "The game is already recompiled."
  exit 0
fi

# 2. Project files and native codegen
SRC="$RECOMP/src"
if [[ ! -f "$SRC/fable_3_manifest.toml" ]]; then
  for candidate in "$SCRIPT_DIR" "$ROOT"; do
    if [[ -f "$candidate/fable_3_manifest.toml" && -f "$candidate/CMakeLists.txt" ]]; then
      say "Copying the project files…"
      mkdir -p "$SRC"
      cp -a "$candidate/CMakeLists.txt" "$candidate/fable_3_manifest.toml" \
        "$candidate/fable3_switch_tables.toml" "$candidate/LICENSE.rexglue-xenia" "$SRC/"
      cp -a "$candidate/src" "$candidate/include" "$candidate/thirdparty" "$SRC/"
      break
    fi
  done
fi
[[ -f "$SRC/fable_3_manifest.toml" ]] || die 5 "Project files for codegen are missing."

python3 - "$SRC/fable_3_manifest.toml" "$ROOT/game" <<'PY'
from pathlib import Path
import re, sys
manifest = Path(sys.argv[1])
game = Path(sys.argv[2]).resolve().as_posix()
text = manifest.read_text()
text = re.sub(r"^game_root = .*$", f"game_root = '{game}'", text, count=1, flags=re.M)
text = re.sub(r"^file_path = .*$", f"file_path = '{game}/default.xex'", text, count=1, flags=re.M)
if f"file_path = '{game}/default.xex'" not in text:
    raise SystemExit("Unexpected fable_3_manifest.toml layout.")
manifest.write_text(text)
PY

REXGLUE="$TOOLS/rexglue-sdk/out/linux-amd64/Release/rexglue"
if [[ ! -x "$REXGLUE" ]]; then
  command -v git >/dev/null || die 4 "git is required to build the native codegen tool."
  command -v cmake >/dev/null || die 4 "cmake is required to build the native codegen tool."
  command -v ninja >/dev/null || die 4 "ninja is required to build the native codegen tool."
  command -v clang++ >/dev/null || die 4 "clang is required to build the native codegen tool."
  SDK="$TOOLS/rexglue-sdk"
  PATCH="$(find_file thirdparty/rexglue-sdk-fable3.patch)" || die 4 "thirdparty/rexglue-sdk-fable3.patch is missing."
  if [[ ! -d "$SDK/.git" ]]; then
    say "Downloading the ReXGlue SDK…"
    git clone --no-checkout "$SDK_URL" "$SDK"
  fi
  head="$(git -C "$SDK" rev-parse HEAD 2>/dev/null || true)"
  if [[ "$head" != "$SDK_COMMIT" ]]; then
    git -C "$SDK" fetch origin "$SDK_COMMIT"
    git -C "$SDK" checkout --force "$SDK_COMMIT"
  fi
  git -C "$SDK" submodule update --init --recursive
  mkdir -p "$SDK/thirdparty/libmspack/.git"
  if git -C "$SDK" apply --check --reverse --whitespace=nowarn "$PATCH" >/dev/null 2>&1; then
    say "Fable III SDK patch already applied."
  else
    git -C "$SDK" apply --whitespace=nowarn "$PATCH" || die 5 "The Fable III SDK patch did not apply."
  fi
  say "Building the native codegen tool…"
  cmake --preset linux-amd64 -S "$SDK" -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_TRACY=OFF \
    -DREXGLUE_ENABLE_FIDELITYFX=OFF -DREXGLUE_REGISTER_PACKAGE=OFF >>"$RECOMP/build.log" 2>&1 \
    || die 5 "Configuring the codegen tool failed. See recomp/build.log."
  cmake --build "$SDK/out/build/linux-amd64" --config Release --target rexglue -j"$(nproc)" \
    >>"$RECOMP/build.log" 2>&1 || die 5 "Building the codegen tool failed. See recomp/build.log."
fi
[[ -x "$REXGLUE" ]] || die 5 "The native rexglue tool is missing after the build."

say "Generating C++ from default.xex…"
( cd "$SRC" && "$REXGLUE" codegen fable_3_manifest.toml ) >>"$RECOMP/build.log" 2>&1 \
  || die 5 "rexglue codegen failed. See recomp/build.log."
[[ -f "$SRC/generated/default/fable_3_init.cpp" ]] || die 5 "No generated code after rexglue codegen."

# 3. Native Linux build
say "Building the native Linux game…"
"$SCRIPT_DIR/build-linux.sh" "$ROOT" >>"$RECOMP/build.log" 2>&1 \
  || die 5 "Native Linux build failed. See recomp/build.log."
[[ -x "$ROOT/recomp/out-linux/build/fable3" ]] || die 5 "The build finished but the native Linux binary is missing."

if (( PTBR )); then
  PTBR_DATA="$(find_file translation/pt-br.json.gz)" || die 4 "translation/pt-br.json.gz is missing."
  PTBR_TOOL="$(find_file tools/apply_ptbr.py)" || die 4 "tools/apply_ptbr.py is missing."
  python3 "$PTBR_TOOL" "$ROOT/game" "$RECOMP" "$PTBR_DATA" on
fi

printf 'native-linux\n%s\n' "$XEX_SHA" >"$RECOMP/native.stamp"
say "Done. The game is ready to play."
