"""Where the inputs that no repository holds are: the game's disc and the Android SDK. tools/local_paths.sh is the same
for shell scripts.

An environment variable that is set wins. Without one, the folder of that name in the checkout or in the nearest folder
above it; a git worktree also looks from its main checkout.

  AOM_DISC_DIR      isos/retail     the files of the European disc: NICO.DAT, XAB .. XAE
  AOM_ANDROID_SDK   android_sdk     what tools/android/memprobe/build.sh fetch downloads
                    isos/<ISO>      the European disc's image, for the tools that read NICO.DAT inside it
                    isos/preview    the files of the preview disc, for the few tools that compare the two

Nothing found gives the path in the checkout, which does not exist: the caller says so and stops.
"""
import os

RETAIL_ISO_NAME = "Shadow of the Colossus (Europe, Australia) (En,Fr,De,Es,It).iso"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def _starts():
    yield ROOT
    git = os.path.join(ROOT, ".git")
    if os.path.isfile(git):  # a worktree: "gitdir: <main checkout>/.git/worktrees/<name>"
        with open(git, encoding="utf-8") as f:
            main, found, _ = f.read().strip().replace("\\", "/").partition("/.git/worktrees/")
        if found:
            yield main.partition("gitdir:")[2].strip()


def find_local(name):
    """NAME (a path like isos/retail) in the checkout or the nearest folder above it."""
    for folder in _starts():
        while True:
            path = os.path.join(folder, *name.split("/"))
            if os.path.exists(path):
                return path
            up = os.path.dirname(folder)
            if up == folder:
                break
            folder = up
    return os.path.join(ROOT, *name.split("/"))


def disc_dir():
    return os.environ.get("AOM_DISC_DIR") or find_local("isos/retail")


def retail_nico():
    return os.path.join(disc_dir(), "NICO.DAT")


def retail_iso():
    return find_local("isos/" + RETAIL_ISO_NAME)


def preview_nico():
    return os.path.join(find_local("isos/preview"), "NICO.DAT")


def android_sdk():
    return os.environ.get("AOM_ANDROID_SDK") or find_local("android_sdk")
