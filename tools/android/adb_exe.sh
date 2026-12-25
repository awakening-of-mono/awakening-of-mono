#!/usr/bin/env bash
# A stand-in for the game's program in a script that starts it:
# runs the NDK shell-executable build (cmake/android_arm64.cmake) on a device under `adb shell`.
#
#   tools/android/adb_exe.sh [game args...]
#
# AOM_ANDROID_EXE   host path of the arm64 exe (default <checkout>/build_android/awakening_of_mono); the assets/
#                   folder beside it goes with it. Both are pushed to /data/local/tmp/aom_exe when they changed.
# AOM_ADB           adb (default $AOM_ANDROID_SDK/platform-tools/adb[.exe], SDK default: android_sdk/ in the checkout or a folder above);
#                   ANDROID_SERIAL picks the device.
# AOM_ANDROID_DISC  the disc folder on the device (default /data/local/tmp/aom_disc), pushed once by hand.
# AOM_ADB_MEM_OUT   a host file each run appends its args and the exe's last VmRSS / VmHWM sample to (1 s interval).
# AOM_ADB_TIMEOUT   seconds before the device run is killed (default 900).
#
# Every AOM_* and SDL_* variable is forwarded, except: AOM_DISC_DIR becomes the device disc, AOM_CORPUS_DIR the run
# folder, AOM_CHARACTERS_DIR a missing folder in it, and any other value that is a host path is dropped. Each run
# gets a fresh /data/local/tmp/aom_run_<id> (cwd; `assets` links to the exe's), deleted afterwards. The exe's
# stdout+stderr is written on the device, then printed here; the exit code is the exe's. Only /data/local/tmp/aom_*
# is touched.
set -u
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(dirname "$(dirname "$HERE")")
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
ADB=${AOM_ADB:-}
if [ -z "$ADB" ]; then
  ADB=$SDK/platform-tools/adb.exe
  [ -f "$ADB" ] || ADB=$SDK/platform-tools/adb
fi
EXE=${AOM_ANDROID_EXE:-$ROOT/build_android/awakening_of_mono}
DISC=${AOM_ANDROID_DISC:-/data/local/tmp/aom_disc}
TMO=${AOM_ADB_TIMEOUT:-900}
D=/data/local/tmp/aom_exe
die() { echo "adb_exe: $*" >&2; exit 125; }
[ -f "$EXE" ] || die "no exe at $EXE (set AOM_ANDROID_EXE)"
adb() { "$ADB" ${ANDROID_SERIAL:+-s "$ANDROID_SERIAL"} "$@"; }
state=$(adb get-state 2>&1) || die "device not ready: $state"
[ "$state" = device ] || die "device state '$state' (offline/unauthorized: reconnect and accept the USB debugging prompt)"
# adb.exe takes a Windows path; MSYS conversion is off so device paths pass through untouched.
hp() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
q() { printf "'%s'" "$(printf %s "$1" | sed "s/'/'\\\\''/g")"; }

# Push the exe and its assets when either changed (stamp = size + mtime of the exe and of every asset file).
stamp=$( (stat -c '%s %Y %n' "$EXE"; [ -d "$(dirname "$EXE")/assets" ] &&
  find "$(dirname "$EXE")/assets" -type f -exec stat -c '%s %Y %n' {} +) | sort | md5sum | cut -c1-32)
if [ "$(adb shell cat $D/stamp 2>/dev/null | tr -d '\r')" != "$stamp" ]; then
  adb shell "rm -rf $D && mkdir -p $D" || die "cannot create $D"
  o=$(adb push "$(hp "$EXE")" $D/awakening_of_mono 2>&1) || die "push of the exe failed: $o"
  if [ -d "$(dirname "$EXE")/assets" ]; then
    o=$(adb push "$(hp "$(dirname "$EXE")/assets")" $D/ 2>&1) || die "push of assets/ failed: $o"
  fi
  adb shell "chmod 755 $D/awakening_of_mono && echo $stamp > $D/stamp" || die "cannot mark $D"
fi

R=/data/local/tmp/aom_run_$$_$RANDOM
envs="export AOM_DISC_DIR=$(q "$DISC") AOM_CORPUS_DIR=$R AOM_CHARACTERS_DIR=$R/no_characters"
[ -n "${SDL_AUDIODRIVER:-}" ] || envs="$envs SDL_AUDIODRIVER=disk"
while IFS= read -r name; do
  case $name in
  AOM_DISC_DIR | AOM_CORPUS_DIR | AOM_CHARACTERS_DIR | AOM_ANDROID_* | AOM_ADB*) continue ;;
  esac
  val=${!name}
  case $val in
  [A-Za-z]:[/\\]* | /[a-z]/* | /tmp/* | */Users/* | *\\*) continue ;; # a host path
  esac
  envs="$envs $name=$(q "$val")"
done < <(compgen -e | grep -E '^(AOM|SDL)_')
args=""
for a in "$@"; do args="$args $(q "$a")"; done

# By the recorded pid (timeout) and its child (the exe), never by name.
cleanup() {
  adb shell "if [ -f $R/pid ]; then p=\$(cat $R/pid); kill \$(pgrep -P \$p) \$p 2>/dev/null; fi; rm -rf $R" >/dev/null 2>&1
}
trap 'cleanup; exit 143' TERM INT HUP
# The sampler keeps the last /proc/<pid>/status memory lines; the run's output never passes through adb's stream.
adb shell "mkdir -p $R && ln -s $D/assets $R/assets && cd $R && $envs &&
  ( timeout $TMO $D/awakening_of_mono$args > $R/out.log 2>&1 & echo \$! > $R/pid; wait \$!; echo \$? > $R/rc ) &
  while [ ! -f $R/rc ]; do
    p=\$(cat $R/pid 2>/dev/null); c=\$(pgrep -P \"\$p\" 2>/dev/null | head -1)
    [ -n \"\$c\" ] && grep -E '^Vm(RSS|HWM)' /proc/\$c/status > $R/mem.tmp 2>/dev/null && mv $R/mem.tmp $R/mem.txt
    sleep 1
  done" </dev/null
adb exec-out cat $R/out.log
rc=$(adb shell cat $R/rc 2>/dev/null | tr -d '\r\n')
[ -n "${AOM_ADB_MEM_OUT:-}" ] && { echo "run:$args rc=$rc"; adb exec-out cat $R/mem.txt; } >> "$AOM_ADB_MEM_OUT" 2>/dev/null
cleanup
trap - TERM INT HUP
case $rc in '' | *[!0-9]*) exit 125 ;; esac
exit "$rc"
