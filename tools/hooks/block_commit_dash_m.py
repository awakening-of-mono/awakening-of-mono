#!/usr/bin/env python3
"""PreToolUse(Bash) hook: refuse `git commit -m` and friends.

Backticks and $(...) inside a shell argument run as command substitution, so a
message passed with -m can be silently rewritten -- the commit succeeds and the
text is simply false. The rule is `git commit -F <file>` every time.

Exit 0 allow / 2 block (stderr goes back to the model).
A hook that cannot parse its input allows; it must never block by accident.
"""
import json
import re
import shlex
import sys

# `git commit -m X`, `-mX`, `--message X`, `--message=X`, and bundled short
# flags such as `-am` / `-sm`.
SHORT_M = re.compile(r"^-[a-ln-zA-Z]*m")


def offends(command):
    try:
        words = shlex.split(command, posix=True)
    except ValueError:
        words = command.split()
    seen_git = False
    seen_commit = False
    for w in words:
        if w in (";", "&&", "||", "|"):
            seen_git = seen_commit = False
            continue
        if not seen_git:
            if w == "git" or w.endswith("/git") or w.endswith("\\git.exe"):
                seen_git = True
            continue
        if not seen_commit:
            if w == "commit":
                seen_commit = True
            elif not w.startswith("-"):
                seen_git = False
            continue
        if w == "--message" or w.startswith("--message="):
            return w
        if w.startswith("--"):
            continue
        if w.startswith("-") and SHORT_M.match(w):
            return w
    return None


def main():
    try:
        payload = json.load(sys.stdin)
    except Exception:
        return 0
    if payload.get("tool_name") != "Bash":
        return 0
    command = (payload.get("tool_input") or {}).get("command") or ""
    # shlex chokes on multi-line shell; check each line on its own.
    for line in command.splitlines():
        flag = offends(line)
        if flag:
            sys.stderr.write(
                "Blocked: `git commit {}` passes prose through a shell argument, "
                "where backticks and $(...) run as command substitution and fail "
                "silently.\n"
                "Write the message to a file and use:\n"
                "  git commit -F <msgfile> -- <paths>\n".format(flag)
            )
            return 2
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception:
        sys.exit(0)
