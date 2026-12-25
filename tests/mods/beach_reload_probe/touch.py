"""Changes the staged beach_episode's main.lua, so the game reloads it: a line at its end, or data/break.lua at its start.
Usage: touch.py <the staged probe's folder> [break]"""
import os
import sys

here = sys.argv[1]
path = os.path.join(here, "..", "beach_episode", "main.lua")
with open(path, encoding="utf-8") as f:
    text = f.read()
if "break" in sys.argv[2:]:
    with open(os.path.join(here, "data", "break.lua"), encoding="utf-8") as f:
        text = f.read() + text
else:
    text += "\n-- touched\n"
with open(path, "w", encoding="utf-8") as f:
    f.write(text)
