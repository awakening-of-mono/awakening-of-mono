#!/usr/bin/env bash
# One run of the APK (tools/android/apk/build.sh) on a device; the game shows on its screen.
#
#   tools/android/apk/run.sh install APK          install (replacing) com.cylfox.awakeningofmono
#   tools/android/apk/run.sh uninstall            uninstall it (its internal storage goes with it)
#   tools/android/apk/run.sh start [KEY=VALUE ...] [-- args]   start it as a player would: the storage is kept (game
#                                                 data, settings, saves) and no AOM_DISC_DIR is passed; does not wait
#   tools/android/apk/run.sh pull OUT             OUT/log.txt from the app's storage, without stopping it
#   tools/android/apk/run.sh run OUT ASSETS [KEY=VALUE ...] [-- game args...]
#
# run: empties the app's internal storage (its working directory: settings, saves, the log), copies ASSETS (the
# assets/ folder beside libmain.so) into it, starts the activity with every KEY=VALUE as an intent extra (AOM_*/SDL_*
# become environment variables) and the game args as the "args" extra, waits for the game's exit line or for the
# process to end (AOM_APK_TIMEOUT seconds, default 900), then writes OUT/log.txt and copies every PNG the run wrote
# (shot prefixes are relative to the working directory) into OUT. The app is force-stopped at the end.
# pull and run need a debuggable app, which a --release APK is not; install, uninstall and start work with both.
# AOM_DISC_DIR defaults to /data/local/tmp/aom_disc; SDL_AUDIODRIVER to dummy (SDL_AUDIODRIVER= plays to the device).
# AOM_APK_PACKAGE: the package (default com.cylfox.awakeningofmono), as build.sh renamed it. AOM_ADB, ANDROID_SERIAL as
# tools/android/adb_exe.sh. Touches only this package and /data/local/tmp/aom_apk_*.
set -u
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
ADB=${AOM_ADB:-}
if [ -z "$ADB" ]; then
  ADB=$SDK/platform-tools/adb.exe
  [ -f "$ADB" ] || ADB=$SDK/platform-tools/adb
fi
PKG=${AOM_APK_PACKAGE:-com.cylfox.awakeningofmono}
TMO=${AOM_APK_TIMEOUT:-900}
die() { echo "apk run: $*" >&2; exit 125; }
adb() { "$ADB" ${ANDROID_SERIAL:+-s "$ANDROID_SERIAL"} "$@"; }
hp() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
q() { printf "'%s'" "$(printf %s "$1" | sed "s/'/'\\\\''/g")"; }
state=$(adb get-state 2>&1) || die "device not ready: $state"
[ "$state" = device ] || die "device state '$state' (offline/unauthorized: reconnect and accept the USB debugging prompt)"

case "${1:-}" in
install)
  adb install -r "$(hp "${2:?usage: run.sh install APK}")" || die "install failed"
  exit 0 ;;
uninstall)
  adb uninstall $PKG
  adb shell rm -rf /data/local/tmp/aom_apk_assets
  exit 0 ;;
start)
  shift
  extras="--es SDL_AUDIODRIVER dummy"
  args=""
  while [ $# -gt 0 ]; do
    if [ "$1" = -- ]; then shift; args="$*"; break; fi
    extras="$extras --es ${1%%=*} $(q "${1#*=}")"
    shift
  done
  [ -n "$args" ] && extras="$extras --es args $(q "$args")"
  adb shell am force-stop $PKG
  adb shell "am start -W -n $PKG/com.cylfox.awakeningofmono.AomActivity $extras" | tr -d '\r'
  exit 0 ;;
pull)
  mkdir -p "${2:?usage: run.sh pull OUT}"
  adb shell run-as $PKG true || die "cannot read the app's storage (a --release APK is not debuggable)"
  adb exec-out run-as $PKG cat files/aom_log.txt > "$2/log.txt"
  echo "apk pull: $(wc -l < "$2/log.txt") log lines in $2/log.txt"
  exit 0 ;;
run) ;;
*) echo "usage: run.sh install APK | uninstall | start [KEY=VALUE ...] [-- args] | pull OUT | run OUT ASSETS [KEY=VALUE ...] [-- args...]" >&2; exit 2 ;;
esac
OUT=${2:?out dir}
ASSETS=${3:?assets dir}
shift 3
mkdir -p "$OUT"
extras="--es AOM_DISC_DIR /data/local/tmp/aom_disc --es SDL_AUDIODRIVER dummy"
args=""
while [ $# -gt 0 ]; do
  if [ "$1" = -- ]; then shift; args="$*"; break; fi
  k=${1%%=*} v=${1#*=}
  extras="$extras --es $k $(q "$v")"
  shift
done
[ -n "$args" ] && extras="$extras --es args $(q "$args")"

stamp=$(find "$ASSETS" -type f -exec stat -c '%s %Y %n' {} + | sort | md5sum | cut -c1-32)
if [ "$(adb shell cat /data/local/tmp/aom_apk_assets/stamp 2>/dev/null | tr -d '\r')" != "$stamp" ]; then
  adb shell rm -rf /data/local/tmp/aom_apk_assets
  o=$(adb push "$(hp "$ASSETS")" /data/local/tmp/aom_apk_assets 2>&1) || die "push of assets failed: $o"
  adb shell "echo $stamp > /data/local/tmp/aom_apk_assets/stamp"
fi
adb shell am force-stop $PKG
adb shell "run-as $PKG sh -c 'cd files 2>/dev/null || { mkdir files && cd files; } && rm -rf ./* && cp -r /data/local/tmp/aom_apk_assets assets'" ||
  die "cannot prepare the app's storage (is $PKG installed and debuggable?)"
adb shell "am start -W -n $PKG/com.cylfox.awakeningofmono.AomActivity $extras" | tr -d '\r'
end=$(($(date +%s) + TMO))
while :; do
  sleep 5
  pid=$(adb shell pidof $PKG | tr -d '\r')
  [ -z "$pid" ] && break
  # The game's last line; the process itself outlives SDL_main.
  adb shell "run-as $PKG grep -q 'ctrl-light. P1 [a-z]* (exit)' files/aom_log.txt" 2>/dev/null && { sleep 2; break; }
  [ "$(date +%s)" -ge "$end" ] && { echo "apk run: timeout after $TMO s" >&2; break; }
done
adb exec-out run-as $PKG cat files/aom_log.txt > "$OUT/log.txt"
for f in $(adb shell "run-as $PKG sh -c 'cd files && find . -name \"*.png\" -not -path \"./assets/*\"'" | tr -d '\r'); do
  adb exec-out run-as $PKG cat "files/${f#./}" > "$OUT/$(basename "$f")"
done
adb shell am force-stop $PKG
echo "apk run: $(wc -l < "$OUT/log.txt") log lines, $(ls "$OUT"/*.png 2>/dev/null | wc -l) png in $OUT"
