#!/usr/bin/env bash
# Proves an official release build, for the --release switch of package_linux.sh, package_windows.sh, build_pgo.sh and android/apk/build.sh.
#
#   bash tools/check_release_build.sh CHECKOUT                  HEAD is exactly at a v* tag, the version a release shows,
#                                                               and nothing is uncommitted
#   bash tools/check_release_build.sh CHECKOUT BUILD [EXE...]   and BUILD was configured with AOM_BUILD_KIND=release at
#                                                               that tag, with the mod hooks in, and each EXE holds
#                                                               that version string
#
# Exit 0 when it holds, 1 with the reason when not.
set -u
SRC=${1:?usage: check_release_build.sh CHECKOUT [BUILD [EXE...]]}
BUILD=${2:-}
die() {
  echo "check_release_build: $*" >&2
  exit 1
}
# Off a tag, CMakeLists.txt would give a release build the name of the last tag, an older version.
TAG=$(git -C "$SRC" describe --tags --exact-match --match 'v[0-9]*' HEAD 2>/dev/null) ||
  die "HEAD of $SRC is not at a v* tag ($(git -C "$SRC" describe --tags --match 'v[0-9]*' 2>&1)): check out the release tag"
# Changed tracked files, and new files where a build reads them. Other new files (logs, build folders) reach no program,
# nor does the one submodule, the documentation's pictures, which may be left empty.
DIRTY=$(git -C "$SRC" status --porcelain --untracked-files=no --ignore-submodules=all &&
  git -C "$SRC" ls-files --others --exclude-standard -- src cmake third_party packaging tools/data | sed 's/^/?? /') ||
  die "git status fails in $SRC"
[ -z "$DIRTY" ] || die "$SRC has uncommitted changes, which the tag's version would hide; commit or remove them:
$DIRTY"
[ -n "$BUILD" ] || exit 0
shift 2
grep -qE '^AOM_BUILD_KIND:[A-Z]+=release\s*$' "$BUILD/CMakeCache.txt" ||
  die "$BUILD is not configured with AOM_BUILD_KIND=release: build it with --release"
grep -qE '^AOM_MOD_HOOKS:[A-Z]+=ON\s*$' "$BUILD/CMakeCache.txt" ||
  die "$BUILD is built without the mod hooks (AOM_MOD_HOOKS), a developer's measurement build"
VERSION="Awakening of Mono $TAG"
grep -qF "\"$VERSION\"" "$BUILD/generated/aom_version.h" || die "$BUILD/generated/aom_version.h does not say $VERSION"
for exe in "$@"; do
  # The closing NUL tells v1.2.3 from v1.2.3-dev.<n>.
  [ -f "$exe" ] || die "no $exe"
  tr '\0' '\n' <"$exe" | grep -a "${VERSION//./\\.}\$" >/dev/null || die "$exe does not hold the version $VERSION: build it again"
done
echo "release build: $VERSION"
