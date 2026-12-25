# Building

## What you need

- Windows with Visual Studio 2022 (the C++ workload, which brings CMake). This page is about the Windows build unless it
  says otherwise. [Linux](#linux), [macOS](#macos) and [Android](#android) have their own scripts. Keep host code portable
  (Win32 calls only inside `#ifdef _WIN32`, with a real `#else`).
- Python 3, for the tools in `tools/`. The build itself does not need it.
- Git. The first configure clones the dependencies: SDL2, bgfx, Dear ImGui, Lua 5.4 and sol2, each pinned in
  `CMakeLists.txt`.
- The game data from the European PlayStation 2 release (SCES-53326), to run anything you build. The repository holds
  none.

## CMake

```
cmake -B build
cmake --build build --config RelWithDebInfo --target awakening_of_mono
```

| Target | Is |
|---|---|
| `awakening_of_mono` | The game |
| `test_*` | Small checks of single parts: memory, the GIF interpreter, the disc reader, VU0 maths, texture pack keys |

| Option | Default | Does |
|---|---|---|
| `AOM_DEBUG_TOOLS` | ON | The debug tools in `src/debug/` (ImGui panels, free camera, pad scripts). OFF compiles them away |
| `AOM_BUILD_KIND` | auto | The version shown: `release`, `dev`, or `auto` (`release` when HEAD is at a `v*` tag). Only an explicit `-DAOM_BUILD_KIND=release` also compiles in the ways to GitHub: **Report**, **See on GitHub** and **Report a Problem** (see [Crash reports](../play/crash-reports.md)). An official release is built with it, through the scripts' `--release` (see [Release builds](#release-builds)): off a tag, a bare `release` shows the last tag's version |
| `AOM_MOD_HOOKS` | ON | The lines that let a mod hook the game's functions. OFF is only for measuring what they cost: mods then load without hooks or `game.call`, and the packaging scripts refuse the build |
| `AOM_TRIM_PATHS` | OFF | Keeps the build machine's folder paths out of the programs. The packaging scripts turn it on |
| `AOM_LTO` | ON (OFF on Android) | Link-time optimization in Release and RelWithDebInfo: MSVC `/GL` + `/LTCG`, Clang ThinLTO with lld. The game runs the same, its main thread faster; a change to a `.cpp` other than `main.cpp` then relinks for minutes |

Debug builds with `/RTC1`, which catches stack overruns that a release build hides. RelWithDebInfo is 3-5 times
faster and keeps a PDB, so a crash stack still names functions.

The compiled shaders in `src/shaders/compiled/` are committed, so the game build needs no shader compiler. To change a
shader, build bgfx's `shaderc` once, at the game's bgfx pin and with the repository's patch applied, into
`build_shaderc/bin/`; `tools/build_shader.sh` then finds it:

```
cmake -S tools/shaderc -B build_shaderc
cmake --build build_shaderc --config Release --target shaderc
```

## build_fast

`tools\build_fast.bat [--debug]` configures and builds the checkout it is in, into its own `build_fast/`:
`build_fast/RelWithDebInfo/awakening_of_mono.exe`, or `build_fast/Debug/` with `--debug`.
A git worktree reuses the main checkout's downloaded dependencies. It builds with `AOM_LTO=OFF`, so an edit
to a small `.cpp` relinks in seconds.

!!! warning "Its exit code is always 0"
    `build_fast.bat` writes everything to `build_fast_out.log`, which ends `ExitCode: N`. Read that line, and check
    that the exe's time changed, before trusting a build. Never redirect the script's output into its
    own log: that runs nothing and still exits 0.

A running game locks its exe, so the link fails (LNK1168) until it is closed.

## Release builds

The packaging scripts make test packages unless told otherwise. `--release`, on every command of a script that builds or
packs, makes an official release: it passes `-DAOM_BUILD_KIND=release`, refuses to start unless HEAD is exactly at a
`v*` tag with nothing uncommitted, and checks what it built (`tools/check_release_build.sh`) before it says it is done. A folder built one way is
never packed the other way.

Every package, test or release, is read back when it is finished (`tools/scan_package.py`): one with a file that does not
belong there, without one of the game-over images, or naming a folder of the machine that built it, is refused. The licence texts of the libraries inside are in
its `assets/licenses/`, listed in `THIRD_PARTY_NOTICES.txt`; `CMakeLists.txt` collects them, and a new library needs a line
there.

| Platform | Release commands |
|---|---|
| Windows | `bash tools/package_windows.sh --release build`, then `--release pack ...` ([Windows package](#windows-package)) |
| Linux | `bash tools/package_linux.sh --release build ...`, then `--release pack ...` ([Linux](#linux)) |
| Android | `bash tools/android/apk/build.sh --release lib ...`, then `--release apk ...` ([Android](#android)) |

## Windows package

`tools/package_windows.sh`, from Git Bash, builds the game and packs it as one portable `.zip`: unpack it anywhere
and start `awakening_of_mono.exe`. There is no installer.

```
bash tools/package_windows.sh build
bash tools/package_windows.sh pack <output folder>
```

`build` makes a test package's program in `build_package/`, with link-time optimization, so it takes a while. With
`--release` it comes from `tools/build_pgo.sh`, optimized by a profile it trains on the disc `AOM_DISC_DIR` names.

`pack` does not ship the Visual C++ runtime: the player installs Microsoft's (see
[If the game does not open on Windows](../play/first-start.md#if-the-game-does-not-open-on-windows)). It prints which of
the runtime's DLLs the program needs, and refuses it if it needs any other DLL that is not part of Windows 10.

## Linux

`tools/package_linux.sh` builds the game and packs it as an AppImage and a `.tar.gz`. It needs `bwrap` (the
`bubblewrap` package), `curl`, `tar`, `binutils`, Python 3 and Git, but no root: the compiler and the libraries go into an Ubuntu
22.04 folder of its own, about 1.3 GB. Clone with full history and tags, since the version comes from `git describe`;
under WSL, clone inside the Linux file system, not under `/mnt/c`.

```
bash tools/package_linux.sh rootfs <root folder>
bash tools/package_linux.sh build <root folder> <checkout> <build folder>
bash tools/package_linux.sh pack <build folder> <checkout> <output folder> <root folder>
```

`build` makes a Release build and takes a number of jobs as a fourth argument (2 without it). `--arch aarch64`
before each command's name builds for 64-bit ARM, and `--release` before `build` and `pack` makes an official release. What comes out needs glibc 2.35, the version of Ubuntu 22.04.

It has run only under WSL, and the ARM build only under emulation: never yet on a Linux desktop with its own graphics
card.

## macOS

The experimental Universal build uses Metal on Apple Silicon and Intel. Build it on Apple Silicon with the Xcode
Command Line Tools, CMake, Ninja and Homebrew `llvm@22`. If LLVM 22 is installed elsewhere, set `LLVM_ROOT` to its
installation prefix. The arm64 build uses an LLVM pass to translate the game's 32-bit addresses. The Intel build
uses a fixed executable address, which disables address randomization for the main executable.

From the repository root, run

```sh
bash tools/macos/universal.sh
./build/universal/awakening_of_mono
```

The script builds each architecture separately, combines them and signs the result locally. Keep the executable
beside its `assets` directory. A plain CMake configure on macOS defaults to Intel.

To test both slices on Apple Silicon with Rosetta installed, set `AOM_DISC_DIR` to the imported directory containing
`NICO.DAT` and run

```sh
bash tools/macos/smoke.sh arm64 x86_64
```

Omit both arguments to test only the current shell's architecture. The script checks the Universal binary and its
signature, then runs 120 frames with a hidden Metal window and 600 headless frames for each requested architecture.
Logs go in `build/verify/`.

## Android

The APK is built on Windows, from Git Bash, with no Gradle. Beyond the Windows build's needs it takes a JDK (17 or
newer) on the `PATH` and Python's Pillow.

```
bash tools/android/memprobe/build.sh fetch
export AOM_DEPS="$PWD/build/_deps"
bash tools/android/apk/build.sh lib <build folder>
bash tools/android/apk/build.sh apk <build folder> <output folder>
bash tools/android/apk/run.sh install <output folder>/aom.apk
```

- `fetch` downloads the Android SDK parts and the NDK, each pinned, into the folder `AOM_ANDROID_SDK` names. Without it,
  that is `android_sdk` in the checkout, or one that is already in a folder above it.
- `AOM_DEPS` names the dependencies a Windows configure has already downloaded: `build/_deps` after the `cmake -B build`
  above.
- `--release` before `lib` and `apk` makes an official release. `apk` then needs the release's own key:
  `AOM_APK_KEYSTORE` names its file and `AOM_APK_KEYSTORE_PASSWORD` holds its password. Any other build is signed with a
  debug key, which `build.sh` makes when there is none; that key never signs a release.
- `install` puts the APK on the device connected over USB, with USB debugging on. Android refuses it over an app signed
  with another key, and uninstalling that app deletes its game data and saves.

The app needs Android 10 and a 64-bit ARM device with 6 GB of memory. It has run on one device, a Retroid Pocket 6.

## Running

The game reads `NICO.DAT` from `disc_dir` in `aom_settings.ini`, or from the `AOM_DISC_DIR` environment variable; each
setting has such a variable, `AOM_` and its key in capitals, which wins over the file. Without either it opens the
[first-start import](../play/first-start.md). `AOM_HEADLESS=1` runs with no window; a headless or hidden run
reads and writes no settings file and earns no achievements, so one run cannot change what the next one sees.

## The tools

`tools/` holds the scripts, each with its use and exit codes in its docstring or header comment. The ones
met every day:

| Tool | For |
|---|---|
| `tools/build_fast.bat` | Building |
| `tools/check_shader_provenance.py`, and the `--check` of the `gen_mod_*` tools | [Checking a change](gates.md) |
| `tools/check_lost_bodies.py` | Addresses that had a ported body at a base commit and have none now |
| `tools/gen_mod_docs.py` | These pages' reference section |
