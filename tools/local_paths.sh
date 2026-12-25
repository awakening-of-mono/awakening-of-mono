# Sourced: where the inputs that no repository holds are, as tools/local_paths.py. Works in sh and bash.
#
#   find_local CHECKOUT NAME   NAME (isos/retail, android_sdk) in the checkout or the nearest folder above it; a git
#                              worktree also looks from its main checkout. Nothing found: the path in the checkout,
#                              which does not exist
find_local() (
  main=$(cd "$1" 2>/dev/null && git rev-parse --path-format=absolute --git-common-dir 2>/dev/null) || main=
  for d in "$1" ${main:+"$main"}; do
    d=$(cd "$d" 2>/dev/null && pwd) || continue
    while :; do
      [ -e "$d/$2" ] && { echo "$d/$2"; exit 0; }
      [ "$d" = / ] && break
      d=$(dirname "$d")
    done
  done
  echo "$1/$2"
)

# The Visual Studio 2022 folder that has the C++ compiler, as C:/...: AOM_VS, else what Microsoft's vswhere finds.
find_vs() {
  vs=${AOM_VS:-}
  [ -n "$vs" ] || vs=$("$(cygpath -u "$(printenv 'ProgramFiles(x86)')")/Microsoft Visual Studio/Installer/vswhere.exe" \
    -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest \
    -property installationPath 2>/dev/null | tr -d '\r')
  [ -n "$vs" ] || { echo "no Visual Studio 2022 with C++: install it, or set AOM_VS to its folder" >&2; return 1; }
  cygpath -m "$vs"
}
