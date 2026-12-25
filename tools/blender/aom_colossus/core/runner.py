"""The tools the add-on runs, as command lines. No bpy here.

The repo's tools (tools/import_gltf.py, extract_mod_assets.py, export_game_textures.py) run out of process with
Blender's own Python, which ships numpy; Pillow and xxhash (PACKAGES) are installed into a folder of the add-on's own
(its user folder, site-packages) by the preferences' button. Each tool starts through LAUNCH, which puts that folder on the path and
runs the tool as its own __main__, isolated (-I) from the user's environment.
"""
import os
import subprocess
import sys

from . import kinds

LAUNCH = ("import sys, runpy; d = sys.argv[1]; d and sys.path.insert(0, d); sys.argv = sys.argv[2:]; "
          "runpy.run_path(sys.argv[0], run_name='__main__')")
NO_WINDOW = 0x08000000 if os.name == "nt" else 0  # CREATE_NO_WINDOW: no console window pops up on Windows


def tool_path(tools_dir, name):
    return os.path.join(tools_dir, name)


def find_tools_dir(start):
    """The repo's tools folder above `start` (the add-on run from tools/blender/aom_colossus), or ""."""
    d = os.path.abspath(start)
    for _ in range(6):
        if os.path.exists(os.path.join(d, "import_gltf.py")) and os.path.exists(os.path.join(d, "encode_mod_assets.py")):
            return d
        d = os.path.dirname(d)
    return ""


def tool_cmd(python, deps_dir, tools_dir, tool, *args):
    return [python, "-I", "-c", LAUNCH, deps_dir or "", tool_path(tools_dir, tool)] + [str(a) for a in args]


def import_cmd(python, deps_dir, tools_dir, glb, map_path, template, out, nico, report, dry_run=False):
    cmd = tool_cmd(python, deps_dir, tools_dir, "import_gltf.py", glb, "--map", map_path, "--template", template,
                   "--out", out, "--report", report)
    if nico:
        cmd += ["--nico", nico]
    if dry_run:
        cmd.append("--dry-run")
    return cmd


def slots_cmd(python, deps_dir, tools_dir):
    """The importer's slot table as JSON (kinds.load_slot_table)."""
    return tool_cmd(python, deps_dir, tools_dir, "import_gltf.py", "--slots")


def template_cmd(python, deps_dir, tools_dir, out, nico):
    cmd = tool_cmd(python, deps_dir, tools_dir, "extract_mod_assets.py", "extract", "--group", kinds.TEMPLATE_GROUP,
                   "--object", kinds.TEMPLATE_OBJECT, out)
    if nico:
        cmd += ["--nico", nico]
    return cmd


def textures_cmd(python, deps_dir, tools_dir, out, nico, model="", name="", kind=""):
    cmd = tool_cmd(python, deps_dir, tools_dir, "export_game_textures.py", "--out", out)
    for flag, v in (("--nico", nico), ("--model", model), ("--name", name), ("--kind", kind)):
        if v:
            cmd += [flag, v]
    return cmd


# What the tools need beyond Blender's numpy: Pillow (import_gltf.py's textures), xxhash (export_game_textures.py
# decodes through hash_pcsx2_texture.py, which imports it).
PACKAGES = ("Pillow", "xxhash")


INSTALL = ("import subprocess, sys; py, target, pk = sys.executable, sys.argv[1], sys.argv[2:]\n"
           "print('step: pip: checking pip', flush=True)\n"
           "if subprocess.call([py, '-I', '-m', 'pip', '--version']) != 0:\n"
           "    print('step: pip: installing pip (ensurepip)', flush=True)\n"
           "    subprocess.check_call([py, '-I', '-m', 'ensurepip', '--user'])\n"
           "print('step: pip: downloading and installing ' + ', '.join(pk), flush=True)\n"
           "sys.exit(subprocess.call([py, '-I', '-m', 'pip', 'install', '--disable-pip-version-check', '--no-input',"
           " '--upgrade', '--progress-bar', 'off', '--target', target] + pk))\n")


def install_cmd(python, target):
    """pip (after ensurepip when Blender's Python has none) installs PACKAGES into target, printing step lines."""
    return [python, "-I", "-c", INSTALL, target] + list(PACKAGES)


def rmtree_cmd(python, path):
    return [python, "-I", "-c", "import shutil, sys; shutil.rmtree(sys.argv[1], ignore_errors=True)", path]


def pillow_cmd(python, target):
    """pip installs PACKAGES into `target`, not into Blender's own folder (often not writable)."""
    return [python, "-I", "-m", "pip", "install", "--disable-pip-version-check", "--no-input", "--upgrade",
            "--target", target] + list(PACKAGES)


def ensurepip_cmd(python):
    return [python, "-I", "-m", "ensurepip", "--user"]


def has_pillow_cmd(python, deps_dir):
    return [python, "-I", "-c", "import sys; d = sys.argv[1]; d and sys.path.insert(0, d); import PIL, numpy, "
            "xxhash; print(PIL.__version__, numpy.__version__, xxhash.VERSION)", deps_dir or ""]


def start(cmd, log_path, cwd=None):
    """Runs cmd in the background, its output into log_path; -> the Popen."""
    log = open(log_path, "w", encoding="utf-8")
    env = dict(os.environ, PYTHONIOENCODING="utf-8", PYTHONUNBUFFERED="1")
    return subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, cwd=cwd, env=env,
                            creationflags=NO_WINDOW, stdin=subprocess.DEVNULL)


def run(cmd, cwd=None, timeout=None):
    """Runs cmd to its end; -> (exit code, output text)."""
    env = dict(os.environ, PYTHONIOENCODING="utf-8", PYTHONUNBUFFERED="1")
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=cwd, env=env, timeout=timeout,
                       creationflags=NO_WINDOW, stdin=subprocess.DEVNULL)
    return p.returncode, p.stdout.decode("utf-8", "replace")


def default_python():
    """Blender's own Python: sys.executable inside Blender (Blender 4.x and later point it at the bundled one)."""
    return sys.executable
