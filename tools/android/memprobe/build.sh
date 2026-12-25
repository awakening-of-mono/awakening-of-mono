#!/bin/sh
# Builds the memory probe (can an app map the game's fixed addresses?) three ways, no Gradle:
#   OUT/memprobe              mode A, shell executable
#   OUT/memprobe.apk          mode B (libmemprobe.so, JNI_OnLoad) + mode C (libmemprobe_exec.so)
#
#   tools/android/memprobe/build.sh fetch        download + unpack the pinned toolchain into $SDK
#   tools/android/memprobe/build.sh build OUT    build into OUT (keep OUT outside the repo);
#                                                AOM_PROBE_PACKAGE renames the package
#
# SDK is AOM_ANDROID_SDK, else android_sdk/ in the checkout or a folder above it. JDK: any JDK 17+ on
# PATH (javac, jar, keytool, java); none is downloaded when one is present.
#
# Pinned toolchain (dl.google.com/android/repository, repository2-3.xml stable, Windows host):
#   platform-tools_r37.0.3-win.zip   sha256 89d108360a3bf2924d3bea837239edaccc22fd6ff5befd3787c4348a9fe4f09d
#   build-tools_r36.1_windows.zip    sha256 23189d2d52b40a070a05e9cf7e497c9563f67fee76902e8fd3135ef29ef4dbeb
#   platform-36_r02.zip              sha256 37607369a28c5b640b3a7998868d45898ebcb777565a0e85f9acf36f29631d2e
#   android-ndk-r30-windows.zip      sha256 b830098aaf18b67a42eb831c404e15e5f2990a474f054ac145b0bc957ac6d729
#     (NDK r30 = 30.0.16248370)
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
NDK=$SDK/ndk/android-ndk-r30
BT=$SDK/build-tools/36.1.0
JAR_ANDROID=$SDK/platforms/android-36/android.jar
API=29
REPO=https://dl.google.com/android/repository

fetch_one() { # folder file sha256 unpack-into
    [ -e "$SDK/$1" ] && { echo "skip $2 ($SDK/$1 exists)"; return; }
    mkdir -p "$SDK/$1"
    curl -sSfL --retry 5 -o "$SDK/$1/$2" "$REPO/$2"
    got=$(sha256sum "$SDK/$1/$2" | cut -d' ' -f1)
    [ "$got" = "$3" ] || { echo "sha256 MISMATCH $2: $got" >&2; exit 1; }
    mkdir -p "$SDK/$4"
    # Git for Windows has no unzip of its own; the tar of Windows reads zip files.
    if command -v unzip >/dev/null; then
        unzip -q "$SDK/$1/$2" -d "$SDK/$4"
    else
        "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -xf "$(cygpath -w "$SDK/$1/$2")" -C "$(cygpath -w "$SDK/$4")"
    fi
}

fetch() {
    mkdir -p "$SDK"
    fetch_one dl_platform_tools platform-tools_r37.0.3-win.zip \
        89d108360a3bf2924d3bea837239edaccc22fd6ff5befd3787c4348a9fe4f09d .
    fetch_one dl_build_tools build-tools_r36.1_windows.zip \
        23189d2d52b40a070a05e9cf7e497c9563f67fee76902e8fd3135ef29ef4dbeb build-tools
    [ -d "$SDK/build-tools/android-16" ] && mv "$SDK/build-tools/android-16" "$BT"
    fetch_one dl_platform platform-36_r02.zip \
        37607369a28c5b640b3a7998868d45898ebcb777565a0e85f9acf36f29631d2e platforms
    fetch_one dl_ndk android-ndk-r30-windows.zip \
        b830098aaf18b67a42eb831c404e15e5f2990a474f054ac145b0bc957ac6d729 ndk
}

build() {
    OUT=$1
    mkdir -p "$OUT"
    CC="$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe"
    CFLAGS="--target=aarch64-linux-android$API -O2 -Wall -Wextra -Werror -Wl,-z,max-page-size=16384"

    # A and C: PIE executables. C is named lib*.so so the installer extracts it to nativeLibraryDir.
    "$CC" $CFLAGS -fPIE -pie -DMEMPROBE_MAIN "$HERE/memprobe.c" -o "$OUT/memprobe"
    rm -rf "$OUT/stage" "$OUT/classes"
    mkdir -p "$OUT/stage/lib/arm64-v8a" "$OUT/classes"
    cp "$OUT/memprobe" "$OUT/stage/lib/arm64-v8a/libmemprobe_exec.so"
    # B: JNI library.
    "$CC" $CFLAGS -fPIC -shared -DMEMPROBE_JNI "$HERE/memprobe.c" -llog \
        -o "$OUT/stage/lib/arm64-v8a/libmemprobe.so"

    javac -nowarn --release 11 -classpath "$JAR_ANDROID" -d "$OUT/classes" \
        "$HERE/java/com/cylfox/awakeningofmono/memprobe/ProbeActivity.java"
    "$BT/d8.bat" --release --min-api $API --lib "$JAR_ANDROID" --output "$OUT/stage" \
        "$OUT/classes/com/cylfox/awakeningofmono/memprobe/"*.class

    "$BT/aapt2.exe" link -I "$JAR_ANDROID" --manifest "$HERE/AndroidManifest.xml" \
        ${AOM_PROBE_PACKAGE:+--rename-manifest-package "$AOM_PROBE_PACKAGE"} \
        --min-sdk-version $API --target-sdk-version 35 -o "$OUT/unsigned.apk"
    (cd "$OUT/stage" && jar -uf0M ../unsigned.apk classes.dex lib/arm64-v8a/libmemprobe.so \
        lib/arm64-v8a/libmemprobe_exec.so)
    "$BT/zipalign.exe" -f -P 16 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"

    KS="$OUT/memprobe-debug.keystore"
    [ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storepass memprobe -keypass memprobe \
        -alias memprobe -keyalg RSA -keysize 2048 -validity 3650 -dname "CN=aom memprobe" >/dev/null 2>&1
    "$BT/apksigner.bat" sign --ks "$KS" --ks-pass pass:memprobe --key-pass pass:memprobe \
        --out "$OUT/memprobe.apk" "$OUT/aligned.apk"
    "$BT/apksigner.bat" verify "$OUT/memprobe.apk"
    rm -f "$OUT/unsigned.apk" "$OUT/aligned.apk" "$OUT/memprobe.apk.idsig"
    echo "built $OUT/memprobe $OUT/memprobe.apk"
}

case "${1:-}" in
fetch) fetch ;;
build) build "${2:?usage: build.sh build OUT}" ;;
*) echo "usage: build.sh fetch | build OUT" >&2; exit 2 ;;
esac
