#!/bin/bash
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
llvm=${LLVM_ROOT:-$(brew --prefix llvm@22)}
jobs=${CMAKE_BUILD_PARALLEL_LEVEL:-8}
if [[ ! -x "$llvm/bin/clang++" ]]; then
    echo "Install llvm@22 or set LLVM_ROOT to its prefix." >&2
    exit 1
fi

cmake -S . -B build/intel -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64
cmake --build build/intel --parallel "$jobs" --target awakening_of_mono
cmake -S . -B build/arm -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_CXX_COMPILER="$llvm/bin/clang++"
cmake --build build/arm --parallel "$jobs" --target awakening_of_mono

out=build/universal
mkdir -p "$out/texture_packs"
cmake -E copy_directory build/arm/assets "$out/assets"
lipo -create build/intel/awakening_of_mono build/arm/awakening_of_mono -output "$out/awakening_of_mono"
codesign --force --sign - "$out/awakening_of_mono"
codesign --verify --all-architectures "$out/awakening_of_mono"
lipo "$out/awakening_of_mono" -verify_arch x86_64
lipo "$out/awakening_of_mono" -verify_arch arm64
file "$out/awakening_of_mono"
