#!/bin/bash
set -euo pipefail

: "${AOM_DISC_DIR:?Set AOM_DISC_DIR to the imported SCES-53326 directory}"
export AOM_DISC_DIR="$(cd "$AOM_DISC_DIR" && pwd)"
if [[ ! -f "$AOM_DISC_DIR/NICO.DAT" ]]; then
    echo "Missing NICO.DAT in $AOM_DISC_DIR" >&2
    exit 1
fi

cd "$(dirname "$0")/../../build/universal"
app=./awakening_of_mono
lipo "$app" -verify_arch arm64
lipo "$app" -verify_arch x86_64
codesign --verify --all-architectures "$app"
if [[ $# == 0 ]]; then
    set -- "$(uname -m)"
fi
unset AOM_HEADLESS AOM_HIDDEN_WINDOW
mkdir -p ../verify
for cpu in "$@"; do
    case "$cpu" in
        arm64|x86_64) ;;
        *) echo "Unsupported architecture: $cpu" >&2; exit 1 ;;
    esac
    log="../verify/$cpu-metal.log"
    echo "Testing $cpu with Metal ($log)"
    AOM_HIDDEN_WINDOW=1 arch -"$cpu" "$app" --exit-frames 120 >"$log" 2>&1
    grep -F 'started Metal' "$log"
    log="../verify/$cpu-headless.log"
    echo "Testing $cpu headless ($log)"
    AOM_HEADLESS=1 arch -"$cpu" "$app" --skip-boot --exit-frames 600 >"$log" 2>&1
    grep -F "bgfx Noop renderer" "$log"
done
