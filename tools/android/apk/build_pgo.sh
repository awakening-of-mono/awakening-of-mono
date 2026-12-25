#!/usr/bin/env bash
# Profile-guided APK: ThinLTO plus a profile trained on a device (tools/android/apk/build.sh AOM_APK_PGO).
# The profile is never committed: train makes it again from the device's disc
# data (/data/local/tmp/aom_disc).
#
#   tools/android/apk/build_pgo.sh gen OUT      OUT/gen_build, OUT/gen/aom.apk: the instrumented library (AOM_APK_PGO=GEN)
#   tools/android/apk/build_pgo.sh train OUT    on the device: OP1 fast (2566 frames) and New Game fast (3600) on
#                                               OpenGL ES, OP1 fast on Vulkan; each run's aom_pgo.profraw is pulled and
#                                               the three merged into OUT/aom.profdata
#   tools/android/apk/build_pgo.sh use OUT      OUT/use_build, OUT/use/aom.apk: the optimized library (AOM_APK_PGO=USE)
#   tools/android/apk/build_pgo.sh ref OUT      OUT/ref_build, OUT/ref/aom.apk: the default library of the same commit
#   tools/android/apk/build_pgo.sh check OUT    on the device: OUT/ref and OUT/use, frame-locked (frame_rate 60, no
#                                               interpolation) OP1 --cutscene-fast with 13 shots (f1200-f8400) and
#                                               AOM_DIAG_STATE_HASH; fails unless every shot has 0 pixels different
#                                               (tools/diff_shots.py) and every frame's lo ee spr low mres are equal
#   tools/android/apk/build_pgo.sh all OUT      gen, train, use, ref, check
#
# The device steps install AOM_APK_PACKAGE (default com.cylfox.awakeningofmono.pgo, never com.cylfox.awakeningofmono: build.sh
# renames the package of every APK this script makes) and uninstall it when they end. They stop if the device is asleep
# or locked, or if the player's app is in front. Hold the device for them (whatever lock the device has).
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
STEP=${1:-}
OUT=${2:-}
[ -n "$OUT" ] || { echo "usage: build_pgo.sh gen|train|use|ref|check|all OUT" >&2; exit 2; }
export AOM_APK_PACKAGE=${AOM_APK_PACKAGE:-com.cylfox.awakeningofmono.pgo}
[ "$AOM_APK_PACKAGE" != com.cylfox.awakeningofmono ] || { echo "refusing: the player's app" >&2; exit 2; }
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
PROFDATA=${LLVM_PROFDATA:-$SDK/ndk/android-ndk-r30/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-profdata.exe}
ADB=${AOM_ADB:-$SDK/platform-tools/adb.exe}
[ -f "$ADB" ] || ADB=$SDK/platform-tools/adb
adb() { MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' "$ADB" ${ANDROID_SERIAL:+-s "$ANDROID_SERIAL"} "$@"; }
hp() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
LOG=$OUT/build_pgo.log
PAD=AOM_PAD_SCRIPT=650:cross,900:cross,5400:cross,5700:cross,6000:cross,6300:cross,6600:cross
log() { echo "$*" | tee -a "$LOG"; }

# build NAME [KEY=VALUE ...]: OUT/NAME_build/libmain.so and OUT/NAME/aom.apk with build.sh, the env given.
build() {
    local n=$1 t0 rc
    shift
    t0=$(date +%s)
    log "=== build $n $(date)"
    rm -rf "$OUT/${n}_build" "$OUT/$n"
    env "$@" sh "$HERE/build.sh" lib "$OUT/${n}_build" >> "$LOG" 2>&1 && sh "$HERE/build.sh" apk "$OUT/${n}_build" "$OUT/$n" >> "$LOG" 2>&1
    rc=$?
    log "build $n: exit $rc ($(($(date +%s) - t0)) s)"
    return $rc
}

# The device session: awake, unlocked, the player's app not in front; the test package uninstalled at the end.
session_begin() {
    local w k
    [ "$(adb get-state 2>/dev/null)" = device ] || { log "no device"; return 1; }
    w=$(adb shell dumpsys power | tr -d '\r' | grep -m1 -o 'mWakefulness=[A-Za-z]*')
    k=$(adb shell dumpsys window | tr -d '\r' | grep -m1 -o 'isKeyguardShowing=[a-z]*')
    [ "$w" = mWakefulness=Awake ] && [ "$k" = isKeyguardShowing=false ] || { log "device asleep or locked ($w $k)"; return 1; }
    if adb shell dumpsys activity activities | tr -d '\r' | grep -m1 -E 'topResumedActivity|mResumedActivity' |
        grep -q 'com.cylfox.awakeningofmono/'; then
        log "the player's app is in front: not running"
        return 1
    fi
    trap 'adb uninstall "$AOM_APK_PACKAGE" > /dev/null 2>&1; log "uninstalled $AOM_APK_PACKAGE"' EXIT
}

# run_apk NAME RUNDIR [KEY=VALUE ...] [-- args]: install OUT/NAME/aom.apk (replacing) and one run.sh run with
# OUT/NAME_build/assets.
run_apk() {
    local n=$1 dir=$2
    shift 2
    bash "$HERE/run.sh" install "$OUT/$n/aom.apk" > /dev/null || { log "install of $n failed"; return 1; }
    rm -rf "$dir"
    AOM_APK_TIMEOUT=${AOM_APK_TIMEOUT:-1200} bash "$HERE/run.sh" run "$dir" "$OUT/${n}_build/assets" "$@" >> "$LOG" 2>&1
    log "run $(basename "$dir"): $(grep -c CRASH "$dir/log.txt") CRASH, $(grep -c '^\[state-hash\]' "$dir/log.txt") hashed frames"
    ! grep -q CRASH "$dir/log.txt"
}

train() {
    log "=== train $(date)"
    local s rc=0
    [ -f "$OUT/gen/aom.apk" ] || { log "no $OUT/gen/aom.apk (gen)"; return 1; }
    session_begin || return 1
    rm -f "$OUT/"train_*.profraw "$OUT/aom.profdata"
    for s in op1_gles ng_gles op1_vk; do
        case $s in
        op1_gles) set -- AOM_RENDERER=opengl -- --cutscene-fast --exit-frames 2566 ;;
        ng_gles) set -- AOM_RENDERER=opengl AOM_PAD_SCRIPT=650:cross,700:cross,1920:cross,2250:start -- --cutscene-fast --exit-frames 3600 ;;
        op1_vk) set -- AOM_RENDERER=vulkan -- --cutscene-fast --exit-frames 2566 ;;
        esac
        [ "$s" = ng_gles ] || set -- AOM_PAD_SCRIPT=650:cross,700:cross "$@"
        run_apk gen "$OUT/train_$s" AOM_MUTE=1 "$@" || rc=1
        grep -q 'aom_pgo.profraw written: rc=0' "$OUT/train_$s/log.txt" || { log "train $s: no profile written"; rc=1; }
        adb exec-out run-as "$AOM_APK_PACKAGE" cat files/aom_pgo.profraw > "$OUT/train_$s.profraw"
        log "train $s: profile $(wc -c < "$OUT/train_$s.profraw") bytes"
    done
    [ $rc = 0 ] || return 1
    "$PROFDATA" merge -o "$(hp "$OUT/aom.profdata")" $(for s in op1_gles ng_gles op1_vk; do hp "$OUT/train_$s.profraw"; done) >> "$LOG" 2>&1 || return 1
    rm -f "$OUT/"train_*.profraw
    log "profile $OUT/aom.profdata: $(wc -c < "$OUT/aom.profdata") bytes"
}

# The [state-hash] regions that agree between two runs of one build (lo ee spr low mres): f, lo, ee, spr, low, mres.
hashes() { grep '^\[state-hash\]' "$1" | tr -d '\r' | awk '{print $2, $3, $4, $7, $8, $10}'; }

check() {
    log "=== check $(date)"
    local v n bad=0
    [ -f "$OUT/ref/aom.apk" ] && [ -f "$OUT/use/aom.apk" ] || { log "no ref or use APK"; return 1; }
    session_begin || return 1
    for v in ref use; do
        run_apk "$v" "$OUT/check_$v" AOM_MUTE=1 "$PAD" AOM_FRAME_RATE=60 AOM_FRAME_INTERPOLATION=0 \
            AOM_SHOT_FRAMES=1200,600,13,shot AOM_DIAG_STATE_HASH=1 -- --cutscene-fast --exit-frames 8520 || bad=1
        hashes "$OUT/check_$v/log.txt" > "$OUT/check_$v.txt"
    done
    # The shot series stops the run a few frames after its 13th shot (f8400).
    n=$(wc -l < "$OUT/check_use.txt")
    if [ "$n" -le 8400 ] || ! cmp -s "$OUT/check_ref.txt" "$OUT/check_use.txt"; then
        log "MISMATCH state: $n frames hashed; first difference:"
        diff "$OUT/check_ref.txt" "$OUT/check_use.txt" | head -3 | tee -a "$LOG"
        bad=1
    else
        log "equal state: all $n frames (lo ee spr low mres)"
    fi
    "${AOM_PYTHON:-python}" -I "$(hp "$ROOT/tools/diff_shots.py")" "$(hp "$OUT/check_ref")" shot "$(hp "$OUT/check_use")" shot \
        > "$OUT/check_shots.txt" 2>&1
    cat "$OUT/check_shots.txt" >> "$LOG"
    if awk 'NR > 2 { n++; if ($NF != "0") bad++ } END { exit !(n == 13 && bad == 0) }' "$OUT/check_shots.txt"; then
        log "equal pictures: 13 shots, 0 pixels different"
    else
        log "MISMATCH pictures (check_shots.txt)"
        bad=1
    fi
    [ $bad = 0 ]
}

case $STEP in
gen) build gen AOM_APK_PGO=GEN ;;
train) train ;;
use) build use AOM_APK_PGO=USE "AOM_APK_PGO_PROFDATA=$OUT/aom.profdata" ;;
ref) build ref AOM_APK_PGO= ;;
check) check ;;
all) build gen AOM_APK_PGO=GEN && train && build use AOM_APK_PGO=USE "AOM_APK_PGO_PROFDATA=$OUT/aom.profdata" &&
    build ref AOM_APK_PGO= && check ;;
*) echo "usage: build_pgo.sh gen|train|use|ref|check|all OUT" >&2; exit 2 ;;
esac
rc=$?
log "build_pgo $STEP: exit $rc"
exit $rc
