#!/usr/bin/env bash
# Profile-guided Windows build of the game exe (MSVC, RelWithDebInfo as tools/build_fast.bat, docs/reference/
# build_lto_pgo_2026_11.md, pgo_ub_2026_11.md). The profile is never committed: this script makes it again from the disc.
#
#   bash tools/build_pgo.sh [--m1] [--release] [gen | train | use | all]      (default all)
#   bash tools/build_pgo.sh [--m1] [--release] --profile FILE use             without the disc, by a profile made before
#   bash tools/build_pgo.sh pack OUT.pgd.xz                                   the profile, for a build elsewhere
#
#   gen    build_pgo_gen/: the instrumented exe (AOM_LTO=ON AOM_PGO=GEN), pgort140.dll beside it
#   train  six runs of it, one after the other (two at once write the same .pgc): Quadratus in a hidden window with
#          Vulkan, OpenGL and Direct3D 11, then headless (AOM_GSVRAM_NOOP=1, so the GS render-target path runs under
#          the Noop renderer) OP1 fast, New Game fast and Valus; their .pgc counts replace the profile's earlier ones
#          in build_pgo/profile/awakening_of_mono.pgd. All three renderers must start on this PC, or it fails
#   use    build_pgo/: the optimized exe (AOM_LTO=ON AOM_PGO=USE AOM_PGO_PGD=that profile), then
#          tools/check_saved_register_spills.py on it: MSVC's size-optimized code once stored into a saved-register
#          slot (pgo_ub_2026_11.md), so any such store fails the build. The linker says how much of the program found its
#          counts in the profile, and too little fails the build as well (tools/pgo_profile.py check)
#   pack   the profile without this PC's folders, compressed (tools/pgo_profile.py, tools/data/pgo_profile.txt)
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
PROFILE=
PACKED=
while [ $# -gt 0 ]; do
  case "$1" in
  --m1) MFLAG=/m:1 ;;
  --release) KIND=release ;;
  --profile) PROFILE=${2:?--profile needs a .pgd}; shift ;;
  gen | train | use | all) STEP=$1 ;;
  pack) STEP=pack PACKED=${2:?pack needs a file to write}; shift ;;
  *) echo "usage: build_pgo.sh [--m1] [--release] [--profile FILE] [gen | train | use | all | pack OUT]" >&2; exit 64 ;;
  esac
  shift
done
[ -z "$PROFILE" ] || [ $STEP = use ] || { echo "build_pgo.sh: --profile goes with use" >&2; exit 64; }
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
PY=python
command -v python >/dev/null 2>&1 || PY=python3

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
  # name | renderer (AOM_RENDERER = the name it logs; none: headless) | pad script | arguments | environment. The
  # colossi: the player stands by the feet from frame 4100, waits and, in the longer runs, then runs to and fro.
  # Every renderer a player can choose needs a run: code without counts is compiled for size, so its draw calls would
  # be slower than in an untuned build. A renderer that does not start falls back to another one without an error, so
  # each run's log has to name the right one; the renderers go first, so that a PC without one fails early.
  local walk=4700:ly=0:60,4760:ly=255:60,4820:ly=0:60,4880:ly=255:60,4940:ly=0:60,5000:ly=255:60,5060:ly=0:60,5120:ly=255:60,5180:ly=0:60,5240:ly=255:60
  local start=650:cross,700:cross,1920:cross,2250:start
  local place="AOM_BOSS_SKIP_INTRO=300 AOM_GRAB_AT=4100 AOM_GRAB_LOG=1400 AOM_GRAB_EVERY=20 AOM_GRAB_LOCAL=1"
  local name renderer pad opts vars started
  while IFS='|' read -r name renderer pad opts vars; do
    run=$(mktemp -d)
    [ -z "$renderer" ] || vars="$vars AOM_HIDDEN_WINDOW=1 AOM_RENDERER=${renderer%%=*}"
    # shellcheck disable=SC2086
    (cd "$run" && env AOM_NO_FPS_CAP=1 AOM_CHARACTER_CACHE=0 SDL_AUDIODRIVER=dummy AOM_PAD_SCRIPT="$pad" $vars \
      timeout 1800 "$exe" $opts > "$run/log.txt" 2>&1 < /dev/null)
    rc=$?
    echo "training run $name ($opts): exit $rc, $(grep -c CRASH "$run/log.txt") CRASH" >> "$LOG"
    [ -z "${AOM_PGO_KEEP_LOGS:-}" ] || cp "$run/log.txt" "$AOM_PGO_KEEP_LOGS/train_$name.txt"
    started=$(tr -d '\r' < "$run/log.txt" | sed -n 's/.*\[renderer\] asked \(.*\), started \(.*\)/\1=\2/p')
    rm -rf "$run"
    if [ -n "$renderer" ] && [[ "$started" != "$renderer"* ]]; then
      echo "training run $name: FAILED, wanted the renderer $renderer, the log says '${started:-nothing}'" | tee -a "$LOG" >&2
      return 1
    fi
    [ $rc = 0 ] || { echo "training run $name: FAILED, exit $rc" | tee -a "$LOG" >&2; return 1; }
  done <<EOF
vulkan|vulkan=Vulkan|$start|--boss 2 --exit-frames 4900|$place AOM_GRAB_OFFS=-8,-13.9,14
opengl|opengl=OpenGL|$start|--boss 2 --exit-frames 4900|$place AOM_GRAB_OFFS=-8,-13.9,14
quadratus|d3d11=Direct3D 11|$start,$walk|--boss 2 --exit-frames 5320|$place AOM_GRAB_OFFS=-8,-13.9,14
op1||650:cross,700:cross|--cutscene-fast --exit-frames 2566|AOM_HEADLESS=1 AOM_GSVRAM_NOOP=1
newgame||$start|--cutscene-fast --exit-frames 3600|AOM_HEADLESS=1 AOM_GSVRAM_NOOP=1
valus||$start,$walk|--boss 1 --exit-frames 5320|AOM_HEADLESS=1 AOM_GSVRAM_NOOP=1 $place AOM_GRAB_OFFS=-8,-6.2,-10
EOF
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
  [ -z "$PROFILE" ] || { mkdir -p "$USE/profile" && cp "$PROFILE" "$PGD"; } || return 1
  [ -f "$PGD" ] || { echo "no profile $PGD (train)" >> "$LOG"; return 1; }
  # The program's own link has to run, or the log says nothing about the profile.
  rm -f "$USE/RelWithDebInfo/awakening_of_mono.exe"
  cmake_build "$USE" -DAOM_LTO=ON -DAOM_PGO=USE "-DAOM_PGO_PGD=$(cygpath -m "$PGD")" || return 1
  "$PY" -I "$HERE/pgo_profile.py" check "$LOG" 2>&1 | tee -a "$LOG"
  [ "${PIPESTATUS[0]}" = 0 ] || return 1
  if [ $KIND = release ]; then
    bash "$HERE/check_release_build.sh" "$ROOT" "$USE" "$USE/RelWithDebInfo/awakening_of_mono.exe" 2>&1 | tee -a "$LOG"
    [ "${PIPESTATUS[0]}" = 0 ] || return 1
  fi
  "$PY" "$HERE/check_saved_register_spills.py" "$USE/RelWithDebInfo/awakening_of_mono.exe" >> "$LOG" 2>&1
}

if [ $STEP = pack ]; then
  # The libraries may come from the main checkout (cmake_build).
  "$PY" -I "$HERE/pgo_profile.py" pack "$PGD" "$PACKED" "$(cygpath -m "$ROOT")" "$(cygpath -m "$DEPROOT")"
  exit
fi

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
