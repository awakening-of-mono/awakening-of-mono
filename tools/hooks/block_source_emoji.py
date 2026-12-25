#!/usr/bin/env python3
"""PreToolUse(Write|Edit) hook: refuse emoji in ported source.

The 'no emoji in code comments' rule. Emoji have no place anywhere in a C++
file in this tree, so the check is not restricted to comment lines -- that
keeps it free of false positives from `//` inside a string literal.

Applies to .h/.hpp/.cpp/.c under src/. Everything else is allowed: the markers
are deliberate in CLAUDE.md, skills, agents and docs.

Exit 0 allow / 2 block (stderr goes back to the model).
A hook that cannot parse its input allows; it must never block by accident.
"""
import json
import re
import sys

SOURCE = re.compile(r"[\\/]?src[\\/].*\.(h|hpp|cpp|c)$", re.IGNORECASE)

# Pictographic ranges. Deliberately excludes Latin-1, CJK and the EUC-JP
# decoded text that legitimately appears in this game's debug strings.
EMOJI = re.compile(
    "["
    "\U0001F000-\U0001FAFF"   # emoji, pictographs, symbols
    "\U00002600-\U000027BF"   # misc symbols + dingbats
    "\U00002B00-\U00002BFF"   # arrows and stars
    "\U0001F1E6-\U0001F1FF"   # regional indicators
    "\U0000FE0F"              # variation selector-16
    "\U000024C2\U0000203C\U00002049\U000021A9\U000021AA"
    "]"
)


def texts(tool_name, tool_input):
    if tool_name == "Write":
        yield tool_input.get("content") or ""
    elif tool_name == "Edit":
        yield tool_input.get("new_string") or ""


def main():
    try:
        payload = json.load(sys.stdin)
    except Exception:
        return 0
    tool_name = payload.get("tool_name")
    if tool_name not in ("Write", "Edit"):
        return 0
    tool_input = payload.get("tool_input") or {}
    path = (tool_input.get("file_path") or "").replace("\\", "/")
    if not SOURCE.search(path):
        return 0

    for text in texts(tool_name, tool_input):
        for n, line in enumerate(text.splitlines(), 1):
            hits = EMOJI.findall(line)
            if hits:
                sys.stderr.write(
                    "Blocked: emoji {} in {} (line {} of the new text).\n"
                    "No emoji in code comments -- plain text only. The marker "
                    "characters belong in CLAUDE.md, not in src/.\n".format(
                        " ".join(sorted(set(hits))), path, n
                    )
                )
                return 2
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception:
        sys.exit(0)
