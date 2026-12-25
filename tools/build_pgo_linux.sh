#!/usr/bin/env bash
# Profile-guided Linux x86-64 build of the game exe: Clang, ThinLTO, Release -O3.
# The profile is never committed: this script makes it again from the disc.
#
#   bash tools/build_pgo_linux.sh [gen | train | use | check | all]      (default all)
#
#   gen    build_pgo_gen/: the instrumented exe (AOM_LTO=ON AOM_PGO=GEN)
#   train  two headless runs of it, one after the other: OP1 fast (2566 frames) and New Game fast (3600),
#          AOM_GSVRAM_NOOP=1; llvm-profdata merges their .profraw into build_pgo/profile/aom.profdata
#   use    build_pgo/: the optimized exe (AOM_LTO=ON AOM_PGO=USE AOM_PGO_PROFDATA=that profile)
#   check  the optimized exe and a reference exe on OP1 fast, New Game fast and Valus's arena (--boss 1, 3000 frames,
#          outside the training), AOM_DIAG_STATE_HASH: every frame's lo ee spr low mres must be equal, or it fails.
#          The reference is AOM_PGO_REF_EXE (a plain or ThinLTO build of the same commit), else the instrumented exe.
#
# AOM_DISC_DIR: the retail PAL disc folder (required for train and check). AOM_DEPS: a build's _deps folder holding the
# fetched sources (sdl2-src, bgfx-src, ...), default build/_deps when present, else FetchContent downloads them.
# AOM_JOBS: Ninja -j and lld --thinlto-jobs (default 2). CC / CXX: default clang / clang++. LLVM_PROFDATA: default
# llvm-profdata on PATH, else /usr/lib/llvm-<clang major>/bin/llvm-profdata; it must be the compiler's major version.
# Output: build_pgo_linux_out.log, each build step ending "ExitCode: N".
set -u
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd) || exit 1
ROOT=$(dirname "$HERE")
STEP=${1:-all}
case "$STEP" in
gen | train | use | check | all) ;;
*) echo "usage: build_pgo_linux.sh [gen | train | use | check | all]" >&2; exit 64 ;;
esac
LOG=$ROOT/build_pgo_linux_out.log
GEN=$ROOT/build_pgo_gen
USE=$ROOT/build_pgo
PROF=$USE/profile
JOBS=${AOM_JOBS:-2}
CC=${CC:-clang}
CXX=${CXX:-clang++}
DEPS=${AOM_DEPS:-$ROOT/build/_deps}
OP1="650:cross,700:cross|--cutscene-fast --exit-frames 2566"
NG="650:cross,700:cross,1920:cross,2250:start|--cutscene-fast --exit-frames 3600"
ARENA="|--boss 1 --exit-frames 3000"

log() { echo "$*" >> "$LOG"; }

profdata() {
    local p=${LLVM_PROFDATA:-} major
    major=$("$CC" --version | sed -n 's/.*clang version \([0-9]*\)\..*/\1/p' | head -1)
    [ -n "$p" ] || p=$(command -v llvm-profdata || command -v "llvm-profdata-$major" || ls "/usr/lib/llvm-$major/bin/llvm-profdata" 2>/dev/null)
    [ -n "$p" ] && [ -x "$p" ] || { log "no llvm-profdata for clang $major (LLVM_PROFDATA; Ubuntu: apt install llvm-$major)"; return 1; }
    "$p" --version | grep -q "version $major\." || { log "$p is not LLVM $major, clang's"; return 1; }
    echo "$p"
}

# cmake_build <build dir> <cmake -D args...>: configure and build awakening_of_mono (Release, ThinLTO), into $LOG.
cmake_build() {
    local b=$1 rc t0 d deps=()
    shift
    t0=$(date +%s)
    if [ -d "$DEPS/sdl2-src" ]; then
        for d in sdl2 bgfx imgui lua sol2 mbedtls libdatachannel; do
            deps+=("-DFETCHCONTENT_SOURCE_DIR_${d^^}=$DEPS/$d-src")
        done
    fi
    {
        cmake -G Ninja -S "$ROOT" -B "$b" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$CC" \
            -DCMAKE_CXX_COMPILER="$CXX" -DAOM_LTO=ON "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -Wl,--thinlto-jobs=$JOBS" \
            "${deps[@]}" "$@" &&
            cmake --build "$b" --target awakening_of_mono -- -j"$JOBS"
    } >> "$LOG" 2>&1
    rc=$?
    log "ExitCode: $rc ($(($(date +%s) - t0)) s)"
    return $rc
}

# run_game <exe> <scenario "pad|args"> <log> [KEY=VALUE ...]: one headless frame-locked run in an empty directory.
run_game() {
    local exe=$1 pad=${2%%|*} args=${2#*|} out=$3 run rc
    shift 3
    run=$(mktemp -d)
    # shellcheck disable=SC2086
    (cd "$run" && env AOM_HEADLESS=1 AOM_NO_FPS_CAP=1 AOM_GSVRAM_NOOP=1 SDL_AUDIODRIVER=dummy \
        ${pad:+AOM_PAD_SCRIPT=$pad} "$@" timeout 1800 "$exe" $args > "$out" 2>&1)
    rc=$?
    rm -rf "$run"
    log "run $(basename "$exe") ${args}: exit $rc, $(grep -c CRASH "$out") CRASH"
    [ $rc = 0 ] && ! grep -q CRASH "$out"
}

gen() {
    log "=== gen $(date)"
    cmake_build "$GEN" -DAOM_PGO=GEN
}

train() {
    log "=== train $(date)"
    local exe=$GEN/awakening_of_mono pd t0
    [ -x "$exe" ] || { log "no instrumented exe (gen)"; return 1; }
    [ -d "${AOM_DISC_DIR:-}" ] || { log "AOM_DISC_DIR is not a folder"; return 1; }
    pd=$(profdata) || return 1
    t0=$(date +%s)
    rm -rf "$PROF"
    mkdir -p "$PROF"
    run_game "$exe" "$OP1" "$PROF/train_op1.log" LLVM_PROFILE_FILE="$PROF/train_op1.profraw" || return 1
    run_game "$exe" "$NG" "$PROF/train_ng.log" LLVM_PROFILE_FILE="$PROF/train_ng.profraw" || return 1
    "$pd" merge -o "$PROF/aom.profdata" "$PROF/train_op1.profraw" "$PROF/train_ng.profraw" >> "$LOG" 2>&1 || return 1
    "$pd" show "$PROF/aom.profdata" 2>&1 | grep -E 'Total functions|Total count' >> "$LOG"
    rm -f "$PROF/"*.profraw
    log "trained ($(($(date +%s) - t0)) s)"
}

use() {
    log "=== use $(date)"
    [ -f "$PROF/aom.profdata" ] || { log "no profile $PROF/aom.profdata (train)"; return 1; }
    cmake_build "$USE" -DAOM_PGO=USE "-DAOM_PGO_PROFDATA=$PROF/aom.profdata"
}

# The [state-hash] regions that agree between two runs of one exe (lo ee spr low mres): f, lo, ee, spr, low, mres.
hashes() { grep '^\[state-hash\]' "$1" | awk '{print $2, $3, $4, $7, $8, $10}'; }

check() {
    log "=== check $(date)"
    local ref=${AOM_PGO_REF_EXE:-$GEN/awakening_of_mono} exe=$USE/awakening_of_mono dir=$USE/check bad=0 s sc n want
    [ -x "$exe" ] && [ -x "$ref" ] || { log "no optimized exe (use) or reference $ref"; return 1; }
    [ -d "${AOM_DISC_DIR:-}" ] || { log "AOM_DISC_DIR is not a folder"; return 1; }
    rm -rf "$dir"
    mkdir -p "$dir"
    for s in op1 ng arena; do
        case $s in op1) sc=$OP1 ;; ng) sc=$NG ;; arena) sc=$ARENA ;; esac
        want=${sc##* }
        run_game "$ref" "$sc" "$dir/ref_$s.log" AOM_DIAG_STATE_HASH=1 LLVM_PROFILE_FILE="$dir/discard.profraw" || bad=1
        run_game "$exe" "$sc" "$dir/pgo_$s.log" AOM_DIAG_STATE_HASH=1 || bad=1
        hashes "$dir/ref_$s.log" > "$dir/ref_$s.txt"
        hashes "$dir/pgo_$s.log" > "$dir/pgo_$s.txt"
        n=$(wc -l < "$dir/pgo_$s.txt")
        if [ "$n" != "$want" ] || ! cmp -s "$dir/ref_$s.txt" "$dir/pgo_$s.txt"; then
            log "MISMATCH $s: $n of $want frames hashed; first difference:"
            diff "$dir/ref_$s.txt" "$dir/pgo_$s.txt" | head -3 >> "$LOG"
            bad=1
        else
            log "equal $s: all $n frames (lo ee spr low mres)"
            rm -f "$dir/ref_$s.log" "$dir/pgo_$s.log"
        fi
    done
    rm -f "$dir/discard.profraw"
    [ $bad = 0 ]
}

: > "$LOG"
case $STEP in
gen) gen ;;
train) train ;;
use) use ;;
check) check ;;
all) gen && train && use && check ;;
esac
rc=$?
echo "build_pgo_linux $STEP: exit $rc (log: $LOG)"
exit $rc
