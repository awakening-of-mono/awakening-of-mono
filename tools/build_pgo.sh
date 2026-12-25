#!/usr/bin/env bash
# Profile-guided Windows build of the game exe (MSVC, RelWithDebInfo as tools/build_fast.bat, docs/reference/
# build_lto_pgo_2026_11.md, pgo_ub_2026_11.md). The profile is never committed: this script makes it again from the disc.
#
#   bash tools/build_pgo.sh [--m1] [--release] [gen | train | use | all]      (default all)
#
#   gen    build_pgo_gen/: the instrumented exe (AOM_LTO=ON AOM_PGO=GEN), pgort140.dll beside it
#   train  two headless runs of it, one after the other (two at once write the same .pgc), OP1 fast (2566 frames)
#          and New Game fast (3600), AOM_GSVRAM_NOOP=1 so the GS render-target path runs under the Noop renderer;
#          their .pgc counts replace the profile's earlier ones in build_pgo/profile/awakening_of_mono.pgd
#   use    build_pgo/: the optimized exe (AOM_LTO=ON AOM_PGO=USE AOM_PGO_PGD=that profile), then
#          tools/check_saved_register_spills.py on it: MSVC's size-optimized code once stored into a saved-register
#          slot (pgo_ub_2026_11.md), so any such store fails the build
#
# --release: an official release (AOM_BUILD_KIND=release: the plain version, the game's GitHub choices). It needs HEAD
# at a v* tag, and use checks the exe (tools/check_release_build.sh). Without it, a test build.
#
# The disc is AOM_DISC_DIR (default isos/retail in the checkout or a folder above) and the corpus root AOM_CORPUS_DIR (default this
# checkout, or the main checkout from a worktree). Output: build_pgo_out.log, each step ending "ExitCode: N".
set -u
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd) || exit 1
ROOT=$(dirname "$HERE")
MFLAG=/m
KIND=auto
STEP=all
for a in "$@"; do
  case "$a" in
  --m1) MFLAG=/m:1 ;;
  --release) KIND=release ;;
  gen | train | use | all) STEP=$a ;;
  *) echo "usage: build_pgo.sh [--m1] [--release] [gen | train | use | all]" >&2; exit 64 ;;
  esac
done
[ $KIND = auto ] || bash "$HERE/check_release_build.sh" "$ROOT" || exit 1
LOG=$ROOT/build_pgo_out.log
GEN=$ROOT/build_pgo_gen
USE=$ROOT/build_pgo
PGD=$USE/profile/awakening_of_mono.pgd
COMMON=$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)/..
DEPROOT=$ROOT
[ -d "$ROOT/build_player1/_deps/sdl2-src" ] || DEPROOT=$(cd "$COMMON" && pwd)
. "$HERE/local_paths.sh"
export AOM_DISC_DIR="${AOM_DISC_DIR:-$(cygpath -m "$(find_local "$ROOT" isos/retail)")}"
export AOM_CORPUS_DIR="${AOM_CORPUS_DIR:-$(cygpath -m "$DEPROOT")}"
VS=$(find_vs) || exit 1
VS=$(cygpath -w "$VS")

# cmake_build <build dir> <cmake -D args...>: configure and build awakening_of_mono through vcvars64, into $LOG.
cmake_build() {
  local b=$1 bat rc
  shift
  # Another kind's exe goes first, so a failed build cannot leave it.
  grep -qs "^AOM_BUILD_KIND:STRING=$KIND" "$b/CMakeCache.txt" || rm -f "$b/RelWithDebInfo/awakening_of_mono.exe"
  bat=$(mktemp --suffix=.bat)
  local deps=""
  [ -d "$DEPROOT/build_player1/_deps/sdl2-src" ] && deps="-DFETCHCONTENT_SOURCE_DIR_SDL2=\"$(cygpath -w "$DEPROOT/build_player1/_deps/sdl2-src")\" -DFETCHCONTENT_SOURCE_DIR_BGFX=\"$(cygpath -w "$DEPROOT/build_player1/_deps/bgfx-src")\" -DFETCHCONTENT_SOURCE_DIR_IMGUI=\"$(cygpath -w "$DEPROOT/build_player1/_deps/imgui-src")\""
  cat > "$bat" <<EOF
@echo off
call "$VS\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul 2>&1
set CM="$VS\\Common7\\IDE\\CommonExtensions\\Microsoft\\CMake\\CMake\\bin\\cmake.exe"
%CM% -S "$(cygpath -w "$ROOT")" -B "$(cygpath -w "$b")" $deps "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=/Zi /O2 /Ob2 /DNDEBUG" -DAOM_BUILD_KIND=$KIND -DAOM_MOD_HOOKS=ON -DAOM_TRIM_PATHS=ON $*
if errorlevel 1 exit /b 1
%CM% --build "$(cygpath -w "$b")" --config RelWithDebInfo --target awakening_of_mono -- $MFLAG
EOF
  cmd.exe //c "$(cygpath -w "$bat")" >> "$LOG" 2>&1
  rc=$?
  rm -f "$bat"
  echo "ExitCode: $rc" >> "$LOG"
  return $rc
}

gen() {
  echo "=== gen $(date)" >> "$LOG"
  cmake_build "$GEN" -DAOM_LTO=ON -DAOM_PGO=GEN || return 1
  local rt
  rt=$(ls "$(cygpath -u "$VS")/VC/Tools/MSVC/"*/bin/Hostx64/x64/pgort140.dll | tail -1)
  cp "$rt" "$GEN/RelWithDebInfo/" || return 1
}

train() {
  echo "=== train $(date)" >> "$LOG"
  local exe=$GEN/RelWithDebInfo/awakening_of_mono.exe run rc
  [ -f "$exe" ] && [ -f "$GEN/RelWithDebInfo/awakening_of_mono.pgd" ] || { echo "no instrumented exe (gen)" >> "$LOG"; return 1; }
  rm -f "$GEN/RelWithDebInfo/"*.pgc
  for args in "650:cross,700:cross --cutscene-fast --exit-frames 2566" \
    "650:cross,700:cross,1920:cross,2250:start --cutscene-fast --exit-frames 3600"; do
    run=$(mktemp -d)
    (cd "$run" && AOM_HEADLESS=1 AOM_NO_FPS_CAP=1 AOM_GSVRAM_NOOP=1 SDL_AUDIODRIVER=dummy AOM_PAD_SCRIPT=${args%% *} \
      timeout 1800 "$exe" ${args#* } > "$run/log.txt" 2>&1)
    rc=$?
    echo "training run ($args): exit $rc, $(grep -c CRASH "$run/log.txt") CRASH" >> "$LOG"
    rm -rf "$run"
    [ $rc = 0 ] || return 1
  done
  # pgomgr given only the .pgd merges every awakening_of_mono!N.pgc beside it; /clear drops an earlier training's.
  local bat
  bat=$(mktemp --suffix=.bat)
  printf '@echo off\r\ncall "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul 2>&1\r\ncd /d "%s"\r\npgomgr /clear awakening_of_mono.pgd\r\npgomgr /merge awakening_of_mono.pgd\r\n' \
    "$VS" "$(cygpath -w "$GEN/RelWithDebInfo")" > "$bat"
  cmd.exe //c "$(cygpath -w "$bat")" >> "$LOG" 2>&1
  rc=$?
  rm -f "$bat"
  [ $rc = 0 ] || return 1
  mkdir -p "$USE/profile"
  cp "$GEN/RelWithDebInfo/awakening_of_mono.pgd" "$PGD"
}

use() {
  echo "=== use $(date)" >> "$LOG"
  [ -f "$PGD" ] || { echo "no profile $PGD (train)" >> "$LOG"; return 1; }
  cmake_build "$USE" -DAOM_LTO=ON -DAOM_PGO=USE "-DAOM_PGO_PGD=$(cygpath -m "$PGD")" || return 1
  if [ $KIND = release ]; then
    bash "$HERE/check_release_build.sh" "$ROOT" "$USE" "$USE/RelWithDebInfo/awakening_of_mono.exe" 2>&1 | tee -a "$LOG"
    [ "${PIPESTATUS[0]}" = 0 ] || return 1
  fi
  local py=python
  command -v python >/dev/null 2>&1 || py=python3
  "$py" "$HERE/check_saved_register_spills.py" "$USE/RelWithDebInfo/awakening_of_mono.exe" >> "$LOG" 2>&1
}

: > "$LOG"
case $STEP in
gen) gen ;;
train) train ;;
use) use ;;
all) gen && train && use ;;
esac
rc=$?
echo "build_pgo $STEP: exit $rc (log: $LOG)"
exit $rc
