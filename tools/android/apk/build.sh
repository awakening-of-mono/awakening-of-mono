#!/bin/sh
# The APK, no Gradle: SDL 2.30.10's SDLActivity Java plus the game as
# libmain.so (CMake option AOM_ANDROID_APK), signed, package com.cylfox.awakeningofmono.
#
#   tools/android/apk/build.sh [--release] lib BUILD        configure + build BUILD/libmain.so (cmake/android_arm64.cmake, -j2)
#   tools/android/apk/build.sh [--release] apk BUILD OUT    OUT/aom.apk from BUILD/libmain.so (debug info stripped)
#
# --release, on both lib and apk: an official release (AOM_BUILD_KIND=release: the plain version, the game's GitHub
# choices). It needs HEAD at a v* tag and is checked (tools/check_release_build.sh). Its apk step needs AOM_APK_KEYSTORE
# and AOM_APK_KEYSTORE_PASSWORD: the release key, never aom-debug.keystore. It is not debuggable, so `run-as` cannot read
# its storage. Without --release, a test APK: debuggable, and signed with aom-debug.keystore unless another key is given.
#
# The toolchain is tools/android/memprobe/build.sh's (fetch it there). SDL's Java comes from BUILD's SDL source,
# FETCHCONTENT_SOURCE_DIR_SDL2 when set (default: the main checkout's build_player1/_deps, as tools/build_fast.bat).
# BUILD/assets (fonts, string packs, achievements, licences, the encrypted game-over images, the map art, the Japanese title logo) goes into the APK as assets/assets; AomActivity copies it
# into the app's internal storage, the game's working directory, once per install. No game data is packed: the finished APK is
# read back and refused if it holds any other file or a path of the build machine (tools/scan_package.py).
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
. "$ROOT/tools/local_paths.sh"
SDK=${AOM_ANDROID_SDK:-$(find_local "$ROOT" android_sdk)}
NDK=$SDK/ndk/android-ndk-r30
BT=$SDK/build-tools/36.1.0
JAR_ANDROID=$SDK/platforms/android-36/android.jar
API=29
VS=${AOM_VS_CMAKE:-"$(find_vs)/Common7/IDE/CommonExtensions/Microsoft/CMake"}
CMAKE=${AOM_CMAKE:-"$VS/CMake/bin/cmake.exe"}
NINJA=${AOM_NINJA:-"$VS/Ninja/ninja.exe"}
COMMON=$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)/..
DEPS=${AOM_DEPS:-$COMMON/build_player1/_deps}
check_release() { bash "$ROOT/tools/check_release_build.sh" "$ROOT" "$@" || exit 1; }
hp() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
# For cmake/android_arm64.cmake. An ANDROID_NDK that is set already is not used: build servers set it to an older one.
export ANDROID_NDK="$(hp "${AOM_ANDROID_NDK:-$NDK}")"

# AOM_APK_LTO=ON: ThinLTO (AOM_LTO). AOM_APK_PGO=GEN: the instrumented library (ThinLTO), which writes aom_pgo.profraw
# into the app's storage at exit; AOM_APK_PGO=USE with AOM_APK_PGO_PROFDATA=<merged .profdata>: the optimized one
# (tools/android/apk/build_pgo.sh). ThinLTO links on two threads, as -j2.
# AOM_APK_MOD_HOOKS=OFF: without the mod hook lines, to measure their cost (AOM_MOD_HOOKS); --release refuses it.
lib() {
    B=$1
    [ $KIND = auto ] || check_release
    # Another kind's library goes first, so a failed build cannot leave it to be packed.
    grep -qs "^AOM_BUILD_KIND:STRING=$KIND" "$B/CMakeCache.txt" || rm -f "$B/libmain.so"
    OPT=""
    [ "${AOM_APK_LTO:-OFF}" = OFF ] || OPT="-DAOM_LTO=ON"
    case "${AOM_APK_PGO:-}" in
    "") ;;
    GEN) OPT="-DAOM_LTO=ON -DAOM_PGO=GEN" ;;
    USE) OPT="-DAOM_LTO=ON -DAOM_PGO=USE -DAOM_PGO_PROFDATA=$(hp "${AOM_APK_PGO_PROFDATA:?AOM_APK_PGO=USE needs AOM_APK_PGO_PROFDATA}")" ;;
    *) echo "AOM_APK_PGO=${AOM_APK_PGO}: GEN or USE" >&2; exit 2 ;;
    esac
    [ -z "$OPT" ] || OPT="$OPT -DCMAKE_SHARED_LINKER_FLAGS_RELEASE=-Wl,--thinlto-jobs=2"
    # shellcheck disable=SC2086
    "$CMAKE" -G Ninja -DCMAKE_MAKE_PROGRAM="$(hp "$NINJA")" \
        -DCMAKE_TOOLCHAIN_FILE="$(hp "$ROOT/cmake/android_arm64.cmake")" -DCMAKE_BUILD_TYPE=Release \
        -DAOM_ANDROID_APK=ON -DAOM_MOD_HOOKS=${AOM_APK_MOD_HOOKS:-ON} -DAOM_BUILD_KIND=$KIND -DAOM_TRIM_PATHS=ON $OPT \
        -DFETCHCONTENT_SOURCE_DIR_SDL2="$(hp "$DEPS/sdl2-src")" -DFETCHCONTENT_SOURCE_DIR_BGFX="$(hp "$DEPS/bgfx-src")" \
        -DFETCHCONTENT_SOURCE_DIR_IMGUI="$(hp "$DEPS/imgui-src")" -S "$(hp "$ROOT")" -B "$(hp "$B")"
    [ -z "${AOM_CONFIGURE_ONLY:-}" ] || return 0
    "$CMAKE" --build "$(hp "$B")" --target awakening_of_mono -- -j2
    [ $KIND = auto ] || check_release "$B" "$B/libmain.so"
}

# AOM_APK_VK_VALIDATION=1: also pack the Khronos validation layer (official release, pinned by sha256, cached in
# $SDK/vvl); the game enables it with AOM_VK_VALIDATION=1. Debug runs only, never a shipped APK.
VVL_VER=1.4.363.1
VVL_SHA=2c17b00a95b18fd63244b27332ef86f45c9269769f798a6261ce80b869c41af4
VVL_SO=libVkLayer_khronos_validation.so
vvl() {
    Z=$SDK/vvl/android-binaries-$VVL_VER.zip
    if [ ! -f "$Z" ]; then
        mkdir -p "$SDK/vvl"
        curl -sSfL -o "$Z.part" "https://github.com/KhronosGroup/Vulkan-ValidationLayers/releases/download/vulkan-sdk-$VVL_VER/android-binaries-$VVL_VER.zip"
        mv "$Z.part" "$Z"
    fi
    echo "$VVL_SHA  $Z" | sha256sum -c --quiet - || { echo "validation layer zip: sha256 mismatch" >&2; exit 1; }
    unzip -p "$Z" "android-binaries-$VVL_VER/arm64-v8a/$VVL_SO" > "$1/$VVL_SO"
}

apk() {
    B=$1 OUT=$2
    SDLJ=$DEPS/sdl2-src/android-project/app/src/main/java
    [ -f "$B/libmain.so" ] || { echo "no $B/libmain.so (build.sh lib $B)" >&2; exit 1; }
    if [ $KIND = release ]; then
        check_release "$B" "$B/libmain.so"
        [ -f "${AOM_APK_KEYSTORE:-}" ] && [ -n "${AOM_APK_KEYSTORE_PASSWORD:-}" ] ||
            { echo "a release needs its own key: AOM_APK_KEYSTORE and AOM_APK_KEYSTORE_PASSWORD" >&2; exit 1; }
        # Its password is in this file.
        ! cmp -s "$AOM_APK_KEYSTORE" "$HERE/aom-debug.keystore" ||
            { echo "aom-debug.keystore must not sign a release" >&2; exit 1; }
        DEBUG=
    elif grep -qs '^AOM_BUILD_KIND:STRING=release' "$B/CMakeCache.txt"; then
        echo "$B is a release build: pack it with --release" >&2
        exit 1
    else
        DEBUG=--debug-mode
    fi
    # A measurement library never goes out under the players' package name.
    if ! grep -qsE '^AOM_MOD_HOOKS:[A-Z]+=ON' "$B/CMakeCache.txt" && [ -z "${AOM_APK_PACKAGE:-}" ]; then
        echo "$B is built without the mod hooks: pack it only with AOM_APK_PACKAGE set" >&2
        exit 1
    fi
    mkdir -p "$OUT"
    rm -rf "$OUT/stage" "$OUT/classes"
    mkdir -p "$OUT/stage/lib/arm64-v8a" "$OUT/classes"
    [ -d "$B/assets" ] || { echo "no $B/assets" >&2; exit 1; }
    mkdir -p "$OUT/stage/assets/assets"
    for A in text achievements licenses gameover map title; do
        cp -r "$B/assets/$A" "$OUT/stage/assets/assets/$A"
    done
    "$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe" --strip-debug \
        -o "$OUT/stage/lib/arm64-v8a/libmain.so" "$B/libmain.so"
    LIBS=lib/arm64-v8a/libmain.so
    [ -z "${AOM_APK_VK_VALIDATION:-}" ] || { vvl "$OUT/stage/lib/arm64-v8a"; LIBS="$LIBS lib/arm64-v8a/$VVL_SO"; }

    javac -encoding UTF-8 -nowarn -Xlint:-options --release 11 -classpath "$(hp "$JAR_ANDROID")" -d "$(hp "$OUT/classes")" \
        $(for f in "$SDLJ"/org/libsdl/app/*.java "$HERE"/java/com/cylfox/awakeningofmono/*.java; do hp "$f"; done)
    "$BT/d8.bat" --release --min-api $API --lib "$(hp "$JAR_ANDROID")" --output "$(hp "$OUT/stage")" \
        $(find "$OUT/classes" -name '*.class' | while read -r f; do hp "$f"; done)

    # Launcher icon, made from tools/data/app_icon/awakening_of_mono.png (the exe's and the AppImage's).
    "${AOM_PYTHON:-python}" "$HERE/make_launcher_icon.py" "$(hp "$OUT/stage/res")"
    "$BT/aapt2.exe" compile --dir "$(hp "$OUT/stage/res")" -o "$(hp "$OUT/stage/res.zip")"
    # The version is the game's, read from the header CMake generated in BUILD (AOM_VERSION_STRING).
    VH=$B/generated/aom_version.h
    [ -f "$VH" ] || { echo "no $VH (build.sh lib $B)" >&2; exit 1; }
    VNAME=$(sed -n 's/^#define AOM_VERSION_STRING "\(.*\)"$/\1/p' "$VH")
    VTAG=$(sed -n 's/^#define AOM_VERSION_TAG "v\([0-9]*\.[0-9]*\.[0-9]*\).*"$/\1/p' "$VH")
    VCOMMITS=$(sed -n 's/^#define AOM_VERSION_COMMITS \([0-9]*\)$/\1/p' "$VH")
    [ -n "$VNAME" ] && [ -n "$VTAG" ] && [ -n "$VCOMMITS" ] || { echo "$VH: unreadable version" >&2; exit 1; }
    IFS=. read -r VMAJ VMIN VPAT <<EOV
$VTAG
EOV
    [ "$VMAJ" -le 20 ] && [ "$VMIN" -le 99 ] && [ "$VPAT" -le 9 ] && [ "$VCOMMITS" -le 99999 ] ||
        { echo "version $VTAG+$VCOMMITS outside the versionCode formula" >&2; exit 1; }
    # versionCode = major*10^8 + minor*10^6 + patch*10^5 + commits since the tag (major<=20 keeps it < 2100000000).
    VCODE=$((VMAJ * 100000000 + VMIN * 1000000 + VPAT * 100000 + VCOMMITS))
    # AOM_APK_PACKAGE: another package name, installed beside the player's app with its own storage (measurements).
    # --rename-manifest-package leaves a provider's authority as it is.
    sed "s/com\.cylfox\.awakeningofmono\.files/${AOM_APK_PACKAGE:-com.cylfox.awakeningofmono}.files/" \
        "$HERE/AndroidManifest.xml" > "$OUT/stage/AndroidManifest.xml"
    "$BT/aapt2.exe" link -I "$(hp "$JAR_ANDROID")" --manifest "$(hp "$OUT/stage/AndroidManifest.xml")" $DEBUG \
        ${AOM_APK_PACKAGE:+--rename-manifest-package "$AOM_APK_PACKAGE"} \
        --version-name "$VNAME" --version-code $VCODE \
        --min-sdk-version $API --target-sdk-version 35 -o "$(hp "$OUT/unsigned.apk")" "$(hp "$OUT/stage/res.zip")"
    # Stored uncompressed: extractNativeLibs=false maps libmain.so from the APK.
    (cd "$OUT/stage" && jar -uf0M ../unsigned.apk classes.dex $LIBS)
    # jar, not aapt2 -A: aapt2 on Windows writes the asset entries with backslashes.
    (cd "$OUT/stage" && jar -ufM ../unsigned.apk assets)
    "$BT/zipalign.exe" -f -P 16 4 "$(hp "$OUT/unsigned.apk")" "$(hp "$OUT/aligned.apk")"

    # In the repo, so every build machine signs with the same key and `adb install -r` keeps the app's storage (game
    # data, saves); a new key makes the install fail, and only an uninstall (which deletes that storage) gets past it.
    # AOM_APK_KEYSTORE and AOM_APK_KEYSTORE_PASSWORD (the store's and its key's): another key, which must exist.
    KS=${AOM_APK_KEYSTORE:-$HERE/aom-debug.keystore}
    KSPASS=pass:aomdebug
    if [ -n "${AOM_APK_KEYSTORE_PASSWORD:-}" ]; then
        [ -f "$KS" ] || { echo "no keystore $KS" >&2; exit 1; }
        KSPASS=env:AOM_APK_KEYSTORE_PASSWORD
    fi
    [ -f "$KS" ] || keytool -genkeypair -keystore "$(hp "$KS")" -storepass aomdebug -keypass aomdebug \
        -alias aomdebug -keyalg RSA -keysize 2048 -validity 3650 -dname "CN=aom debug" >/dev/null 2>&1
    "$BT/apksigner.bat" sign --ks "$(hp "$KS")" --ks-pass "$KSPASS" --key-pass "$KSPASS" \
        --out "$(hp "$OUT/aom.apk")" "$(hp "$OUT/aligned.apk")"
    "$BT/apksigner.bat" verify "$(hp "$OUT/aom.apk")"
    if [ -z "$DEBUG" ]; then
        MANIFEST=$("$BT/aapt2.exe" dump xmltree --file AndroidManifest.xml "$(hp "$OUT/aom.apk")")
        case $MANIFEST in
        *:debuggable*) echo "the release APK is debuggable" >&2; rm -f "$OUT/aom.apk"; exit 1 ;;
        esac
    fi
    "${AOM_PYTHON:-python}" -I "$(hp "$ROOT/tools/scan_package.py")" "$(hp "$OUT/aom.apk")" "$(hp "$ROOT")" "$(hp "$B")" ||
        { rm -f "$OUT/aom.apk"; exit 1; }
    rm -rf "$OUT/unsigned.apk" "$OUT/aligned.apk" "$OUT/aom.apk.idsig" "$OUT/stage" "$OUT/classes"
    echo "built $OUT/aom.apk"
}

KIND=auto
[ "${1:-}" != --release ] || { KIND=release; shift; }
case "${1:-}" in
lib) lib "${2:?usage: build.sh [--release] lib BUILD}" ;;
apk) apk "${2:?usage: build.sh [--release] apk BUILD OUT}" "${3:?usage: build.sh [--release] apk BUILD OUT}" ;;
*) echo "usage: build.sh [--release] lib BUILD | apk BUILD OUT" >&2; exit 2 ;;
esac
