#!/bin/sh
# Runs the Phase 1 memory probe on the one attached device (ANDROID_SERIAL picks among several) and collects the logs.
#   tools/android/memprobe/run.sh OUT [LAUNCHES]
# OUT is build.sh's output folder; logs land in OUT/run_<serial>/. LAUNCHES defaults to 50.
# AOM_PROBE_PACKAGE: the package, as build.sh renamed it.
# Device footprint: /data/local/tmp/aom_memprobe/ and package com.cylfox.awakeningofmono.memprobe only;
# both are removed at the end.
set -eu
# Git Bash would rewrite device paths such as /data/local/tmp into Windows paths.
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'

OUT=${1:?usage: run.sh OUT [LAUNCHES]}
N=${2:-50}
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
ADB="$SDK/platform-tools/adb.exe"
PKG=${AOM_PROBE_PACKAGE:-com.cylfox.awakeningofmono.memprobe}
ACT=$PKG/com.cylfox.awakeningofmono.memprobe.ProbeActivity
DEV=/data/local/tmp/aom_memprobe

[ "$("$ADB" get-state 2>/dev/null)" = device ] || { echo "no authorized device" >&2; exit 3; }
SER=$("$ADB" get-serialno)
LOG="$OUT/run_$SER"
mkdir -p "$LOG"
dsh() { "$ADB" shell "$@" | tr -d '\r'; }

# Device facts.
{
    for p in ro.product.manufacturer ro.product.model ro.product.device ro.soc.manufacturer ro.soc.model \
        ro.board.platform ro.hardware ro.build.version.release ro.build.version.sdk \
        ro.build.version.security_patch ro.build.fingerprint ro.product.cpu.abilist \
        ro.product.cpu.pagesize.max ro.dalvik.vm.enable_uffd_gc dalvik.vm.heapsize dalvik.vm.heapgrowthlimit \
        dalvik.vm.heapstartsize dalvik.vm.isa.arm64.variant ro.dalvik.vm.native.bridge \
        persist.sys.dalvik.vm.lib.2 ro.zygote; do
        echo "$p=$(dsh getprop "$p")"
    done
    echo "uname=$(dsh uname -a)"
    echo "pagesize=$(dsh getconf PAGESIZE)"
    echo "mmap_min_addr=$(dsh cat /proc/sys/vm/mmap_min_addr)"
    echo "randomize_va_space=$(dsh cat /proc/sys/kernel/randomize_va_space)"
    echo "mem=$(dsh grep MemTotal /proc/meminfo)"
    echo "--- shell maps top (VA width: highest user address)"
    dsh cat /proc/self/maps | tail -3
    echo "--- cpuinfo"
    dsh cat /proc/cpuinfo | grep -E 'CPU part|CPU implementer|Hardware' | sort | uniq -c
} >"$LOG/device.txt" 2>&1

# Mode A: shell executable.
dsh mkdir -p "$DEV"
"$ADB" push "$OUT/memprobe" "$DEV/memprobe" >/dev/null
dsh chmod 755 "$DEV/memprobe"
dsh "$DEV/memprobe" A >"$LOG/mode_a.txt" 2>&1 || true

# Modes B and C: probe APK, logcat streamed to a file by our own adb child.
"$ADB" install -r -t "$OUT/memprobe.apk" >"$LOG/install.txt" 2>&1
"$ADB" logcat -v brief -s aom_memprobe:I >"$LOG/logcat_raw.txt" 2>&1 &
LC=$!
sleep 1
i=1
while [ "$i" -le "$N" ]; do
    dsh am force-stop "$PKG"
    dsh am start -W -n "$ACT" >>"$LOG/am.txt" 2>&1
    sleep 2
    i=$((i + 1))
done
dsh am force-stop "$PKG"
dsh am start -W -n "$ACT" --es exec 1 >>"$LOG/am.txt" 2>&1
sleep 4
dsh am force-stop "$PKG"
kill "$LC" 2>/dev/null || true
wait "$LC" 2>/dev/null || true

# Clean up the device.
"$ADB" uninstall "$PKG" >>"$LOG/install.txt" 2>&1 || true
dsh rm -rf "$DEV"

# Summary: per region, mode B launches that passed out of launches that finished.
tr -d '\r' <"$LOG/logcat_raw.txt" | sed -n 's/^.*aom_memprobe[^:]*: //p' >"$LOG/logcat.txt"
{
    echo "mode A: $(grep ' END ' "$LOG/mode_a.txt" || echo 'no END line')"
    grep ' REGION ' "$LOG/mode_a.txt" || true
    nb=$(grep -c '^MP B [0-9]* END' "$LOG/logcat.txt" || true)
    echo "mode B launches finished: $nb / $((N + 1))"
    # logd can drop a line; the END tallies are the per-launch record.
    grep '^MP B [0-9]* END' "$LOG/logcat.txt" | sed 's/^MP B [0-9]* //' | sort | uniq -c
    for r in $(sed -n 's/^MP B [0-9]* REGION \([^ ]*\) .*/\1/p' "$LOG/logcat.txt" | sort -u); do
        ok=$(grep -c "^MP B [0-9]* REGION $r .*=> PASS" "$LOG/logcat.txt" || true)
        echo "  B $r pass=$ok/$nb"
    done
    echo "mode C: $(grep '^MP C [0-9]* END' "$LOG/logcat.txt" || echo 'no END line')"
    grep -E '^MP C [0-9]* REGION|^MP J EXEC' "$LOG/logcat.txt" || true
} >"$LOG/summary.txt"
cat "$LOG/summary.txt"
