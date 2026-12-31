#!/usr/bin/env bash
# Windows packaging, from Git Bash: one portable .zip with one folder in it (tools/package_linux.sh is the Linux one).
#
#   bash tools/package_windows.sh [--release [--no-pgo]] [--profile PGD] [--m1] build      the exe of this checkout, RelWithDebInfo
#   bash tools/package_windows.sh [--release [--no-pgo]] [--profile PGD] pack <out_dir>    awakening_of_mono-<version>-windows-x86_64.zip
#
# --release, on both build and pack: an official release (AOM_BUILD_KIND=release: the plain version, the game's GitHub
# choices). It needs HEAD at a v* tag with nothing uncommitted and is checked (tools/check_release_build.sh). Without
# it, a test package. --m1: one msbuild job, as in build_fast.bat.
#
# build: a test package is a plain optimized exe (AOM_LTO=ON) in build_package/. A release takes the exe from
# tools/build_pgo.sh --release (it trains on the disc, AOM_DISC_DIR), in build_pgo/. --no-pgo, on both build and pack,
# is a release without the disc (CI): built as a test package is, in build_package/.
# --profile, on both build and pack, for a test package or a release: the exe is tuned without the disc by a profile that
# tools/build_pgo.sh made elsewhere, in build_pgo/ (tools/data/pgo_profile.txt).
# AOM_VS names the Visual Studio 2022 folder when it is not the one vswhere finds.
# pack: the exe, in a release its PDB beside it (a crash report names its functions from it), assets/ text, achievements, licenses, gameover (the re-rendered game-over images, encrypted), map (Sad Origami's map art) and title (the Japanese title logo),
# README.txt. The exe links the Visual C++ runtime dynamically and it is not shipped: README.txt says where to get it.
# Any import that is neither its nor Windows 10's refuses the package. The build machine's folders are masked in the packed
# copy of a PDB (tools/pdb_paths.py). The finished zip is read back and refused if a game-over image is missing, if the exe
# and its PDB are not a pair, or if it holds any other file or a path of the build machine (tools/scan_package.py). No game data is ever packed: the player imports their own
# disc.
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(dirname "$HERE")
. "$HERE/local_paths.sh"
VS=$(find_vs)
CMAKE="$VS/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
PY=${AOM_PYTHON:-python}
EXE=awakening_of_mono.exe

die() {
  echo "package_windows: $*" >&2
  exit 1
}
usage() {
  sed -n '2,5p' "$0" >&2
  exit 64
}
KIND=auto
M1=
PGO=1
PROFILE=
while [[ ${1:-} = --* ]]; do
  case $1 in
  --release) KIND=release ;;
  --no-pgo) PGO= ;;
  --profile) PROFILE=${2:?--profile needs a .pgd}; shift ;;
  --m1) M1=--m1 ;;
  *) die "unknown option $1 (--release, --no-pgo, --profile or --m1)" ;;
  esac
  shift
done
BUILD=$ROOT/build_package
{ [ $KIND = auto ] || [ -z "$PGO" ]; } && [ -z "$PROFILE" ] || BUILD=$ROOT/build_pgo
BIN=$BUILD/RelWithDebInfo

check_release() { bash "$HERE/check_release_build.sh" "$ROOT" "$@" || exit 1; }
# Native programs get their arguments as written: Git Bash would turn /Zi into a path.
native() { MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' "$@"; }

cmd_build() {
  local b
  b=$(cygpath -m "$BUILD")
  [ $KIND = auto ] || check_release
  if [ -n "$PROFILE" ]; then
    local release=
    [ $KIND = auto ] || release=--release
    bash "$HERE/build_pgo.sh" $release $M1 --profile "$PROFILE" use || {
      tail -n 40 "$ROOT/build_pgo_out.log" >&2
      die "tools/build_pgo.sh failed (build_pgo_out.log)"
    }
  elif [ $KIND = release ] && [ -n "$PGO" ]; then
    bash "$HERE/build_pgo.sh" --release $M1 all || die "tools/build_pgo.sh failed (build_pgo_out.log)"
  else
    local deps=() common d
    common=$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)/..
    for d in "$ROOT" "$common"; do
      [ -d "$d/build_player1/_deps/sdl2-src" ] || continue
      d=$(cd "$d" && pwd -W)/build_player1/_deps
      deps=(-DFETCHCONTENT_SOURCE_DIR_SDL2="$d/sdl2-src" -DFETCHCONTENT_SOURCE_DIR_BGFX="$d/bgfx-src"
        -DFETCHCONTENT_SOURCE_DIR_IMGUI="$d/imgui-src")
      break
    done
    native "$CMAKE" -S "$(cygpath -m "$ROOT")" -B "$b" "${deps[@]}" -DAOM_BUILD_KIND=$KIND -DAOM_LTO=ON \
      -DAOM_MOD_HOOKS=ON -DAOM_TRIM_PATHS=ON "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=/Zi /O2 /Ob2 /DNDEBUG"
    native "$CMAKE" --build "$b" --config RelWithDebInfo --target awakening_of_mono -- "/m${M1:+:1}"
  fi
  [ $KIND = auto ] || check_release "$BUILD" "$BIN/$EXE"
}

cmd_pack() {
  local out=${1:?out dir} ver name dumpbin common
  [ -f "$BIN/$EXE" ] || die "$BIN/$EXE missing (build it: $0${M1:+ $M1} build, with --release for a release)"
  grep -qE '^AOM_MOD_HOOKS:[A-Z]+=ON' "$BUILD/CMakeCache.txt" || die "$BUILD is built without the mod hooks: build it again"
  if [ $KIND = release ]; then
    check_release "$BUILD" "$BIN/$EXE"
  elif grep -q '^AOM_BUILD_KIND:STRING=release' "$BUILD/CMakeCache.txt"; then
    die "$BUILD is a release build: pack it with --release"
  fi
  "$PY" -I "$(cygpath -m "$HERE/check_stack_probes.py")" "$(cygpath -m "$BIN/$EXE")" || die "$EXE has functions without a stack probe"
  ver=$(sed -n 's/^#define AOM_VERSION_STRING "Awakening of Mono v\(.*\)".*/\1/p' "$BUILD/generated/aom_version.h")
  [ -n "$ver" ] || die "$BUILD/generated/aom_version.h: unreadable version"
  dumpbin=$(ls -d "$VS/VC/Tools/MSVC/"*/bin/Hostx64/x64/dumpbin.exe | tail -1)
  name="awakening_of_mono-$ver-windows-x86_64"
  mkdir -p "$out"
  out=$(cd "$out" && pwd)
  # The libraries may come from the main checkout (cmd_build).
  common=$(cd "$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)/.." && pwd -W)
  "$PY" -I - "$(cygpath -m "$HERE")" "$KIND" "$(cygpath -m "$ROOT")" "$common" \
    "$(cygpath -m "$BIN")" "$(cygpath -m "$out/$name.zip")" "$ver" \
    "$(cygpath -m "$dumpbin")" "$EXE" <<'PYEOF'
import os, re, subprocess, sys, zipfile

tools, kind, root, common, bin_dir, zip_path, ver, dumpbin, exe = sys.argv[1:10]
sys.path.insert(0, tools)
import pdb_paths
top = os.path.basename(zip_path)[:-4]


def die(msg):
    sys.exit("package_windows: " + msg)


# The closing NUL tells v1.2.3 from v1.2.3-dev.<n>.
if f"Awakening of Mono v{ver}\0".encode() not in open(f"{bin_dir}/{exe}", "rb").read():
    die(f"{exe} does not hold the version {ver} of its build folder: build it again")

# Part of Windows 10 and newer.
SYSTEM = re.compile(
    r"(api-ms-win-.*|advapi32|bcrypt|comdlg32|dbghelp|gdi32|imm32|iphlpapi|kernel32|ole32|oleaut32|setupapi|shell32"
    r"|shlwapi|ucrtbase|user32|version|winhttp|winmm|ws2_32)\.dll$", re.I)
# Installed by the Visual C++ v14 Redistributable (which has no debug DLL, such as msvcp140d).
RUNTIME = re.compile(r"(concrt|msvcp|vccorlib|vcruntime)140(_\w+)?\.dll$", re.I)
files = {exe: f"{bin_dir}/{exe}"}
pdb = exe[:-4] + ".pdb"
if kind == "release" and not os.path.isfile(f"{bin_dir}/{pdb}"):
    die(f"{bin_dir}/{pdb} missing")
runtime = set()
text = subprocess.run([dumpbin, "/nologo", "/dependents", files[exe]], capture_output=True, text=True, check=True).stdout
imports = re.findall(r"^    (\S+\.dll)\s*$", text, re.I | re.M)
if not imports:
    die(f"dumpbin names no import of {exe}")
for dll in imports:
    if RUNTIME.match(dll):
        runtime.add(dll.lower())
    elif not SYSTEM.match(dll):
        die(f"{exe} needs {dll}, which is neither Windows' nor the Visual C++ runtime's")
print("needs the Visual C++ runtime:", ", ".join(sorted(runtime)))
for folder in ("text", "achievements", "licenses", "gameover", "map", "title"):
    if not os.path.isdir(f"{bin_dir}/assets/{folder}"):
        die(f"{bin_dir}/assets/{folder} missing")
    for f in sorted(os.listdir(f"{bin_dir}/assets/{folder}")):
        files[f"assets/{folder}/{f}"] = f"{bin_dir}/assets/{folder}/{f}"

readme = f"""Awakening of Mono {ver} (Windows, 64-bit)

Unpack the whole folder and start awakening_of_mono.exe. The game's files are not included: on the
first start the game asks for your own copy of the disc and keeps what it needs beside the program,
so keep this folder writable.

The game needs the latest Microsoft Visual C++ v14 Redistributable (x64), which older installers call
"Visual C++ 2015-2022 Redistributable (x64)". Most gaming PCs already have it. If Windows says that
VCRUNTIME140.dll, VCRUNTIME140_1.dll or MSVCP140.dll was not found, it is missing. If the game closes
as soon as it starts, the installed one may be too old. Either way, install the latest from Microsoft:

https://aka.ms/vc14/vc_redist.x64.exe
"""
with zipfile.ZipFile(zip_path + ".part", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for name in sorted(files):
        # An encrypted image does not compress.
        z.write(files[name], f"{top}/{name}", zipfile.ZIP_STORED if name.endswith(".bin") else None)
    if kind == "release":
        with open(f"{bin_dir}/{pdb}", "rb") as f:
            z.writestr(f"{top}/{pdb}", pdb_paths.mask(f.read(), [root, common]))
    z.writestr(f"{top}/README.txt", readme.replace("\n", "\r\n"))
PYEOF
  if ! "$PY" -I "$(cygpath -m "$HERE/scan_package.py")" "$(cygpath -m "$out/$name.zip.part")" "$(cygpath -m "$ROOT")"; then
    rm -f "$out/$name.zip.part"
    exit 1
  fi
  mv -f "$out/$name.zip.part" "$out/$name.zip"
  echo "version $ver"
  ls -l "$out/$name.zip"
}

case "${1:-}" in
build | pack)
  c=$1
  shift
  "cmd_$c" "$@"
  ;;
*) usage ;;
esac
