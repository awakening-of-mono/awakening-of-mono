#!/usr/bin/env bash
# The lines changed from BASE to HEAD must be as clang-format writes them: check_format.sh BASE HEAD
# Exit 0 clean, 1 with the difference to apply, 2 when the check could not run.
set -euo pipefail
base=${1:?usage: check_format.sh BASE HEAD}
head=${2:?usage: check_format.sh BASE HEAD}
for commit in "$base" "$head"; do
  git rev-parse --verify --quiet "$commit^{commit}" >/dev/null || {
    echo "check_format: no commit $commit here" >&2
    exit 2
  }
done
clang-format --version
mapfile -t files < <(git diff --name-only --diff-filter=d "$base" "$head" -- '*.c' '*.cpp' '*.h' \
  ':(exclude)third_party' ':(exclude)src/shaders' ':(exclude)src/kernel/platform/mod_data_tables_backend.h' \
  ':(exclude)src/kernel/platform/mod_sound_tables_backend.h' \
  ':(exclude)src/kernel/platform/mod_bindings_backend.h' ':(exclude)src/kernel/platform/mod_hook_ids_backend.h')
if [ ${#files[@]} -eq 0 ]; then
  echo "No C++ file changed."
  exit 0
fi
code=0
out=$(git clang-format --diff "$base" "$head" --extensions c,cpp,h -- "${files[@]}") || code=$?
case $out in
"" | "no modified files to format" | *"did not modify any files")
  [ "$code" -eq 0 ] || exit 2
  echo "${#files[@]} file(s): the changed lines are formatted."
  ;;
*"diff --git"*)
  echo "$out"
  echo "::error::Some changed lines are not formatted. Run: git clang-format origin/main"
  exit 1
  ;;
*)
  echo "$out"
  exit 2
  ;;
esac
