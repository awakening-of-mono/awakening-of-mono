#!/usr/bin/env bash
# Prints docs_only=true if every file that differs between two commits is documentation, else docs_only=false.
#   bash docs_only.sh BASE HEAD
set -euo pipefail
files=$(git -c core.quotePath=false diff --name-only --no-renames "$1" "$2")
other=$(grep -vE '^([^/]+\.md|docs_site/.*|\.github/[^/]+\.md)$' <<<"$files" || true)
if [ -n "$files" ] && [ -z "$other" ]; then echo docs_only=true; else echo docs_only=false; fi
