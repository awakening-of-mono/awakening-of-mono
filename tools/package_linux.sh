#!/usr/bin/env bash
# Linux packaging: an AppImage and a .tar.gz holding the same tree.
#
#   bash tools/package_linux.sh [--arch aarch64] rootfs <rootfs_dir>      Ubuntu 22.04 build root (no root needed)
#   bash tools/package_linux.sh [--arch aarch64] [--release] build  <rootfs_dir> <src_checkout> <build_dir> [jobs [targets...]]
#   bash tools/package_linux.sh [--arch aarch64] [--release] pack   <build_dir> <src_checkout> <out_dir> [rootfs_dir]
#   bash tools/package_linux.sh [--arch aarch64] run    <rootfs_dir> <dir> -- <cmd...>   run in the root, cwd <dir>
#
# --arch aarch64 (P10) cross-compiles from the same x86-64 root: rootfs adds the arm64 multiarch libraries from
# ports.ubuntu.com, llvm-21's binary tools and QEMU 10.2 user mode (unpacked to /opt/qemu, no binfmt), so an existing x86-64
# root is extended rather than rebuilt; run starts the command under QEMU user mode; pack needs the rootfs.
#
# --release, on both build and pack: an official release (AOM_BUILD_KIND=release: the plain version, the game's GitHub
# choices). It needs HEAD at a v* tag and is checked (tools/check_release_build.sh). Without it, a test package.
#
# rootfs: unpacks the official ubuntu-base 22.04 image and installs the toolchain into it with apt (clang from
# apt.llvm.org, libstdc++ from the ubuntu-toolchain-r PPA), run through bwrap in an unprivileged user namespace, so the
# host is never touched (~1.3 GB). The binaries then need glibc 2.35 at most whatever
# the host distro is. build: Release, libstdc++ and libgcc linked statically. pack: AppDir ->
# awakening_of_mono-<version>-linux-x86_64.AppImage (static type-2 runtime: no libfuse2 on the player's machine) and
# awakening_of_mono-<version>-linux-x86_64.tar.gz. No game data is ever packed: the player imports their own disc.
# Downloads are pinned by sha256; each lands in its own folder under $AOM_PKG_CACHE (default ~/.cache/aom_package_linux).
set -euo pipefail

UBUNTU_BASE_URL=https://cdimage.ubuntu.com/ubuntu-base/releases/22.04/release/ubuntu-base-22.04.5-base-amd64.tar.gz
UBUNTU_BASE_SHA=242cd8898b33ea806ef5f13b1076ed7c76f9f989d18384452f7166692438ff1a
LLVM_KEY_URL=https://apt.llvm.org/llvm-snapshot.gpg.key
LLVM_KEY_SHA=8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d  # gitleaks:allow (a checksum)
LLVM_VERSION=21
# libstdc++ 15 from the toolchain PPA: 22.04's own (12) lacks std::fabsf and its kin, which the source calls. It is
# linked statically, so the player's libstdc++ does not matter. The keyserver adds a Comment: line that varies by host,
# so the sha256 covers the key without Comment: lines.
PPA_KEY_URL='https://keyserver.ubuntu.com/pks/lookup?op=get&search=0x60C317803A41BA51845E371A1E9377A2BA9EF27F'
PPA_KEY_SHA=8b92c9e0095a276e7496b488a54d41c44dcb0a0f9c2627d54195e9644e3f126e  # gitleaks:allow (a checksum)
GCC_VERSION=15
APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
APPIMAGETOOL_SHA=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
RUNTIME_ARM64_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-aarch64
RUNTIME_ARM64_SHA=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444
PORTS_URL=http://ports.ubuntu.com/ubuntu-ports
# QEMU user mode for the arm64 tests. Not jammy's 6.2: it ignores MAP_FIXED_NOREPLACE, so ps2mem::reserve's fixed
# low regions land elsewhere and test_kernel faults. The binary is static, so the 26.04 package runs in the 22.04 root.
QEMU_URL=http://archive.ubuntu.com/ubuntu/pool/universe/q/qemu/qemu-user_10.2.1+ds-1ubuntu3_amd64.deb
QEMU_SHA=e6bdaac070232a44b8657cad84ac0853d84b7167b55af82370af040291f55bd8

# The system ABI: never bundled. Anything else an exe needs is copied into usr/lib.
SYSTEM_LIBS='^(libc|libm|libdl|libpthread|librt|libresolv|ld-linux-x86-64|ld-linux-aarch64|libGL|libGLX|libEGL|libOpenGL|libvulkan|libX11|libXext|libxcb|libwayland-[a-z]+|libdrm|libgbm|libasound|libpulse)\.so'
# The -dev libraries SDL2 and bgfx build against (wayland-protocols is arch-independent and installed once).
DEV_LIBS='libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxkbcommon-dev
  libwayland-dev libdecor-0-dev libegl-dev libgl-dev libgles-dev libdrm-dev libgbm-dev
  libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev libibus-1.0-dev'

cache="${AOM_PKG_CACHE:-$HOME/.cache/aom_package_linux}"
die() {
  echo "package_linux: $*" >&2
  exit 1
}

ARCH=x86_64
KIND=auto
while [[ ${1:-} = --* ]]; do
  case $1 in
  --arch)
    ARCH=${2:?--arch x86_64|aarch64}
    shift 2
    ;;
  --release)
    KIND=release
    shift
    ;;
  *) die "unknown option $1 (--arch or --release)" ;;
  esac
done
case $ARCH in
x86_64) TRIPLE=x86_64-linux-gnu ;;
aarch64 | arm64)
  ARCH=aarch64
  TRIPLE=aarch64-linux-gnu
  ;;
*) die "unknown --arch $ARCH (x86_64 or aarch64)" ;;
esac

check_release() { bash "$(dirname "${BASH_SOURCE[0]}")/check_release_build.sh" "$@" || exit 1; }

# fetch <url> <sha256> <folder name> -> prints the file's path. A new folder holds nothing but the download.
fetch() {
  local url=$1 sha=$2 dir="$cache/$3" file
  file="$dir/$(basename "$url")"
  if [ -f "$file" ] && echo "$sha  $file" | sha256sum -c --status; then
    echo "$file"
    return
  fi
  [ -e "$dir" ] && [ -n "$(ls -A "$dir")" ] && die "$dir is not empty and holds no verified $(basename "$url")"
  mkdir -p "$dir"
  curl -fsSL --retry 3 -o "$file" "$url" || die "download failed: $url"
  echo "$sha  $file" | sha256sum -c --status || die "sha256 mismatch: $url"
  echo "$file"
}

# in_root <rootfs> [binds...] -- cmd: run as root of a private user namespace inside the rootfs. RO_BINDS holds
# host folders visible read-only at the same path.
RO_BINDS=()
in_root() {
  local root=$1
  shift
  local binds=()
  while [ "$1" != "--" ]; do
    binds+=(--bind "$1" "$2")
    shift 2
  done
  shift
  bwrap --unshare-user --uid 0 --gid 0 --bind "$root" / --dev /dev --proc /proc --tmpfs /tmp \
    --ro-bind /etc/resolv.conf /etc/resolv.conf "${binds[@]}" "${RO_BINDS[@]}" \
    --setenv HOME /root --setenv PATH /usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    --setenv DEBIAN_FRONTEND noninteractive -- "$@"
}

cmd_rootfs() {
  local root=${1:?rootfs dir}
  command -v bwrap >/dev/null || die "bwrap (bubblewrap) is needed"
  if [ "$ARCH" = aarch64 ] && [ -d "$root/usr/bin" ] && [ -f "$root/etc/apt/keyrings/llvm.asc" ]; then
    echo "extending the existing root $root with arm64"
  else
    [ -e "$root" ] && die "$root exists; remove it or pick another folder"
    make_base_root "$root"
  fi
  [ "$ARCH" = aarch64 ] && add_arm64 "$root"
  in_root "$root" -- ldd --version | head -1
}

# The arm64 target libraries as multiarch packages beside the amd64 ones, so clang --target=aarch64-linux-gnu finds
# them in /usr/lib/aarch64-linux-gnu with no --sysroot. The amd64 mirror carries no arm64: ports.ubuntu.com does.
add_arm64() {
  local root=$1 s
  in_root "$root" -- dpkg --add-architecture arm64
  sed -i -E 's/^deb (http)/deb [arch=amd64] \1/' "$root/etc/apt/sources.list"
  sed -i -E 's/^deb \[signed-by/deb [arch=amd64 signed-by/' "$root/etc/apt/sources.list.d/llvm.list"
  for s in jammy jammy-updates jammy-security; do
    echo "deb [arch=arm64] $PORTS_URL $s main restricted universe multiverse"
  done >"$root/etc/apt/sources.list.d/ports-arm64.list"
  in_root "$root" -- apt-get update
  # shellcheck disable=SC2086
  in_root "$root" -- apt-get install -y --no-install-recommends "llvm-$LLVM_VERSION" libc6-dev:arm64 \
    "libstdc++-$GCC_VERSION-dev:arm64" "libgcc-$GCC_VERSION-dev:arm64" $(printf '%s:arm64 ' $DEV_LIBS)
  in_root "$root" -- apt-get clean
  # Unpacked, never installed (its postinst registers binfmt, which needs root).
  local qemu
  qemu=$(fetch "$QEMU_URL" "$QEMU_SHA" qemu-user-10.2.1)
  rm -rf "$root/opt/qemu"
  dpkg-deb -x "$qemu" "$root/opt/qemu"
  "$root/opt/qemu/usr/bin/qemu-aarch64" --version | head -1
}

make_base_root() {
  local root=$1
  local base key
  base=$(fetch "$UBUNTU_BASE_URL" "$UBUNTU_BASE_SHA" ubuntu-base-22.04.5)
  key=$(fetch "$LLVM_KEY_URL" "$LLVM_KEY_SHA" llvm-key)
  local ppa_dir="$cache/toolchain-ppa-key" ppa_key
  ppa_key="$ppa_dir/toolchain-ppa.asc"
  if [ ! -f "$ppa_key" ]; then
    [ -e "$ppa_dir" ] && [ -n "$(ls -A "$ppa_dir")" ] && die "$ppa_dir is not empty"
    mkdir -p "$ppa_dir"
    curl -fsSL --retry 3 "$PPA_KEY_URL" | grep -v '^Comment:' >"$ppa_key" || die "download failed: $PPA_KEY_URL"
  fi
  echo "$PPA_KEY_SHA  $ppa_key" | sha256sum -c --status || die "sha256 mismatch: $PPA_KEY_URL"
  mkdir -p "$root"
  # Device nodes cannot be made without root; the namespace mounts its own /dev.
  tar -xzf "$base" -C "$root" --exclude='./dev/*' 2>/dev/null || tar -xzf "$base" -C "$root" --exclude='./dev/*'
  rm -f "$root/etc/resolv.conf"
  touch "$root/etc/resolv.conf"
  mkdir -p "$root/etc/apt/keyrings"
  cp "$key" "$root/etc/apt/keyrings/llvm.asc"
  cp "$ppa_key" "$root/etc/apt/keyrings/toolchain-ppa.asc"
  # apt drops to the _apt user to download; a one-uid namespace has no such user.
  echo 'APT::Sandbox::User "root";' >"$root/etc/apt/apt.conf.d/99aom-sandbox"
  in_root "$root" -- apt-get update
  in_root "$root" -- apt-get install -y --no-install-recommends ca-certificates
  echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] https://apt.llvm.org/jammy/ llvm-toolchain-jammy-$LLVM_VERSION main" \
    >"$root/etc/apt/sources.list.d/llvm.list"
  echo "deb [signed-by=/etc/apt/keyrings/toolchain-ppa.asc] https://ppa.launchpadcontent.net/ubuntu-toolchain-r/test/ubuntu jammy main" \
    >"$root/etc/apt/sources.list.d/toolchain-ppa.list"
  in_root "$root" -- apt-get update
  # shellcheck disable=SC2086
  in_root "$root" -- apt-get install -y --no-install-recommends git cmake ninja-build python3 \
    pkg-config make binutils file "clang-$LLVM_VERSION" "lld-$LLVM_VERSION" "libstdc++-$GCC_VERSION-dev" "libgcc-$GCC_VERSION-dev" \
    wayland-protocols $DEV_LIBS
  in_root "$root" -- apt-get clean
}

cmd_build() {
  local root=${1:?rootfs dir} src=${2:?source checkout} build=${3:?build dir} jobs=${4:-2}
  shift 4 2>/dev/null || shift $#
  local targets=("$@")
  [ ${#targets[@]} -eq 0 ] && targets=(awakening_of_mono)
  [ -d "$root/usr/bin" ] || die "$root is not a rootfs (run: $0 rootfs $root)"
  local cross=(-DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc")
  if [ "$ARCH" = aarch64 ]; then
    [ -d "$root/usr/lib/$TRIPLE" ] || die "$root has no arm64 libraries (run: $0 --arch aarch64 rootfs $root)"
    # The root's binutils link x86-64 only: lld links the arm64 exe.
    cross=(-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_LIBRARY_ARCHITECTURE="$TRIPLE"
      -DCMAKE_C_COMPILER_TARGET="$TRIPLE" -DCMAKE_CXX_COMPILER_TARGET="$TRIPLE" -DCMAKE_ASM_COMPILER_TARGET="$TRIPLE"
      -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld -static-libstdc++ -static-libgcc" -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld
      -DCMAKE_AR="/usr/bin/llvm-ar-$LLVM_VERSION" -DCMAKE_RANLIB="/usr/bin/llvm-ranlib-$LLVM_VERSION")
  fi
  git -C "$src" rev-parse --git-dir >/dev/null || die "$src is not a git checkout (the version comes from git describe)"
  [ $KIND = auto ] || check_release "$src"
  src=$(cd "$src" && pwd)
  mkdir -p "$build"
  build=$(cd "$build" && pwd)
  # Another kind's exe goes first, so a failed build cannot leave it to be packed.
  grep -qs "^AOM_BUILD_KIND:STRING=$KIND\$" "$build/CMakeCache.txt" || rm -f "$build/awakening_of_mono"
  # CMake runs git describe for the version: a clone that borrows objects (alternates) needs them visible.
  local alt objs
  objs=$(git -C "$src" rev-parse --git-path objects)
  [[ $objs = /* ]] || objs="$src/$objs"
  if [ -f "$objs/info/alternates" ]; then
    while IFS= read -r alt; do
      [ -d "$alt" ] && RO_BINDS+=(--ro-bind "$alt" "$alt")
    done <"$objs/info/alternates"
  fi
  # A repository with no tag yet is version 0.0.0 everywhere; a tag seen only outside the rootfs is an error.
  if git -C "$src" describe --tags --long --match 'v[0-9]*' >/dev/null 2>&1; then
    in_root "$root" "$src" /src -- git -C /src describe --tags --long --match 'v[0-9]*' >/dev/null ||
      die "git describe fails inside the rootfs; the version would read 0.0.0"
  fi
  in_root "$root" "$src" /src "$build" /build -- env PKG_CONFIG_LIBDIR="/usr/lib/$TRIPLE/pkgconfig:/usr/share/pkgconfig" \
    cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="clang-$LLVM_VERSION" -DCMAKE_CXX_COMPILER="clang++-$LLVM_VERSION" -DAOM_MOD_HOOKS=ON -DAOM_TRIM_PATHS=ON \
    -DAOM_BUILD_KIND=$KIND "${cross[@]}"
  in_root "$root" "$src" /src "$build" /build -- ninja -C /build -j "$jobs" "${targets[@]}"
  if [ $KIND = release ]; then
    local t exe=()
    for t in "${targets[@]}"; do
      [ "$t" = awakening_of_mono ] && exe=("$build/$t")
    done
    check_release "$src" "$build" "${exe[@]}"
  fi
}

cmd_run() {
  local root=${1:?rootfs dir} dir=${2:?working dir}
  shift 2
  [ "${1:-}" = -- ] && shift
  [ $# -gt 0 ] || die "run: no command"
  dir=$(cd "$dir" && pwd)
  local qemu=()
  [ "$ARCH" = aarch64 ] && qemu=(/opt/qemu/usr/bin/qemu-aarch64)
  in_root "$root" "$dir" "$dir" -- sh -c 'cd "$1" && shift && exec "$@"' sh "$dir" "${qemu[@]}" "$@"
}

# The version CMakeLists writes: v1.2.3 at a tag, else v1.2.3-dev.<commits>+<commit>. The file name drops the v.
version_of() {
  local src=$1 desc tag n commit
  commit=$(git -C "$src" rev-parse --short=9 HEAD)
  if desc=$(git -C "$src" describe --tags --long --match 'v[0-9]*' 2>/dev/null) &&
    [[ $desc =~ ^(.+)-([0-9]+)-g[0-9a-f]+$ ]]; then
    tag=${BASH_REMATCH[1]}
    n=${BASH_REMATCH[2]}
  else
    tag=v0.0.0
    n=0
  fi
  if git -C "$src" describe --tags --exact-match --match 'v[0-9]*' HEAD >/dev/null 2>&1; then
    echo "${tag#v}"
  else
    echo "${tag#v}-dev.$n+$commit"
  fi
}

cmd_pack() {
  local build=${1:?build dir} src=${2:?source checkout} out=${3:?out dir} root=${4:-}
  [ -x "$build/awakening_of_mono" ] || die "$build/awakening_of_mono missing (build it: $0 build)"
  grep -qsE '^AOM_MOD_HOOKS:[A-Z]+=ON$' "$build/CMakeCache.txt" || die "$build is built without the mod hooks: build it again"
  if [ $KIND = release ]; then
    check_release "$src" "$build" "$build/awakening_of_mono"
  elif grep -qs '^AOM_BUILD_KIND:STRING=release$' "$build/CMakeCache.txt"; then
    die "$build is a release build: pack it with --release"
  fi
  local ver name app
  ver=$(version_of "$src")
  name="awakening_of_mono-$ver-linux-$ARCH"
  mkdir -p "$out"
  out=$(cd "$out" && pwd)
  build=$(cd "$build" && pwd)
  # The host's binutils read x86-64 only: the arm64 exe goes through the root's llvm tools.
  local strip=(strip) readelf=(readelf) objdump=(objdump)
  if [ "$ARCH" = aarch64 ]; then
    [ -n "$root" ] || die "--arch aarch64 pack needs the rootfs (4th argument)"
    strip=(in_root "$root" "$build" "$build" "$out" "$out" -- "llvm-strip-$LLVM_VERSION")
    readelf=(in_root "$root" "$out" "$out" -- "llvm-readelf-$LLVM_VERSION")
    objdump=(in_root "$root" "$out" "$out" -- "llvm-objdump-$LLVM_VERSION")
  fi
  stage=$(mktemp -d "$out/.stage.XXXXXX")
  trap 'rm -rf "$stage"' EXIT
  app="$stage/$name"

  mkdir -p "$app/usr/bin/assets" "$app/usr/share/applications" "$app/usr/share/icons/hicolor/256x256/apps"
  # Debug info only: the crash handler names frames from the dynamic symbol table (-rdynamic).
  "${strip[@]}" --strip-debug -o "$app/usr/bin/awakening_of_mono" "$build/awakening_of_mono"
  # gameover: the re-rendered game-over images, encrypted. map: Sad Origami's map art. title: the Japanese title logo.
  local a
  for a in text achievements licenses gameover map title; do
    [ -d "$build/assets/$a" ] || die "$build/assets/$a missing"
    cp -r "$build/assets/$a" "$app/usr/bin/assets/$a"
  done
  cp "$src/packaging/linux/awakening-of-mono.desktop" "$app/usr/share/applications/"
  cp "$src/packaging/linux/awakening-of-mono.desktop" "$app/"
  cp "$src/tools/data/app_icon/awakening_of_mono.png" "$app/usr/share/icons/hicolor/256x256/apps/awakening-of-mono.png"
  cp "$src/tools/data/app_icon/awakening_of_mono.png" "$app/awakening-of-mono.png"
  ln -s awakening-of-mono.png "$app/.DirIcon"

  # Libraries outside the system ABI, resolved where the exe was built.
  local lib path
  for lib in $("${readelf[@]}" -d "$app/usr/bin/awakening_of_mono" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | sort -u); do
    [[ $lib =~ $SYSTEM_LIBS ]] && continue
    if [ "$ARCH" = aarch64 ]; then
      path=$(ls "$root/usr/lib/$TRIPLE/$lib" "$root/lib/$TRIPLE/$lib" 2>/dev/null | head -1)
    elif [ -n "$root" ]; then
      path=$(in_root "$root" "$build" /build -- ldd /build/awakening_of_mono | awk -v l="$lib" '$1 == l { print $3 }')
      [ -n "$path" ] && path="$root$path"
    else
      path=$(ldd "$build/awakening_of_mono" | awk -v l="$lib" '$1 == l { print $3 }')
    fi
    [ -n "$path" ] && [ -f "$path" ] || die "cannot find $lib to bundle"
    mkdir -p "$app/usr/lib"
    cp -L "$path" "$app/usr/lib/$lib"
    echo "bundled $lib"
  done

  cat >"$app/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
if [ -d "$HERE/usr/lib" ]; then
  LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export LD_LIBRARY_PATH
fi
exec "$HERE/usr/bin/awakening_of_mono" "$@"
EOF
  chmod +x "$app/AppRun"

  # The tarball: the same tree plus how to start it.
  cat >"$stage/README.txt" <<EOF
Awakening of Mono $ver (Linux $ARCH)

Start the game with ./AppRun from this folder. The game's files are not included: on the
first start the game asks for your own copy of the disc and keeps what it needs beside the
program, so keep this folder writable.
EOF
  cp "$stage/README.txt" "$app/README.txt"
  tar -C "$stage" -czf "$out/$name.tar.gz" "$name"
  # The AppImage holds the same tree.
  python3 -I "$(dirname "${BASH_SOURCE[0]}")/scan_package.py" "$out/$name.tar.gz" "$src" "$build" || {
    rm -f "$out/$name.tar.gz"
    exit 1
  }
  rm "$app/README.txt"

  local tool runtime
  tool=$(fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA" appimagetool-1.9.1)
  if [ "$ARCH" = aarch64 ]; then
    runtime=$(fetch "$RUNTIME_ARM64_URL" "$RUNTIME_ARM64_SHA" type2-runtime-20251108-aarch64)
  else
    runtime=$(fetch "$RUNTIME_URL" "$RUNTIME_SHA" type2-runtime-20251108)
  fi
  chmod +x "$tool"
  if [ ! -x "$(dirname "$tool")/squashfs-root/AppRun" ]; then
    (cd "$(dirname "$tool")" && "$tool" --appimage-extract >/dev/null)
  fi
  ARCH=$ARCH VERSION="$ver" "$(dirname "$tool")/squashfs-root/AppRun" --no-appstream --runtime-file "$runtime" \
    "$app" "$out/$name.AppImage"

  local glibc
  glibc=$("${objdump[@]}" -T "$app/usr/bin/awakening_of_mono" | grep -oE 'GLIBC_[0-9.]+' | sort -uV | tail -1)
  echo "version $ver"
  echo "highest glibc symbol: $glibc"
  ls -l "$out/$name.AppImage" "$out/$name.tar.gz"
}

case "${1:-}" in
rootfs | build | pack | run)
  c=$1
  shift
  "cmd_$c" "$@"
  ;;
*)
  sed -n '2,7p;13,14p' "$0" >&2
  exit 64
  ;;
esac
