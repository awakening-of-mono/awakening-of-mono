#!/usr/bin/env python3
"""Run the test mods (tests/mods) and the example mods (mods_examples) headless and print one line each.

    python tools/run_mod_probes.py --quick | --full | --all | --only NAME[,NAME...] | --list
                                   [--exe EXE] [--disc DIR] [--music FILE] [--work DIR] [--slots DIR ...]
                                   [--jobs N] [--rebuild] [--keep]

Each test mod may hold a manifest, tests/mods/<name>/probe.json; the examples' are in tests/mods/examples.json. A
manifest says what a run needs: the mods enabled beside it ("with"), the build of its asset groups ("build", run once
and kept in WORK/cache until the mod's files change), the data files it reads ("data"), the command line ("args"),
environment ("env"), pad script ("pad"), frame and time limits, the log lines that end it ("end"), and the runs of a
save then load ("runs"). Every field is optional:

  kind          check (default), measure (numbers, no check: --all and --only run it), companion (runs beside another
                mod), fixture (the load check alone)
  full, why     false leaves a check out of --full, with the reason;  skip  why it cannot run here at all
  quick         one of --quick's probes;  covers  the examples it exercises without enabling them
  build         steps run once into the cache: {"cmd": [...]} ({py}, {repo}, {mod}, {out}, {nico}, {preview},
                {music_args}), "collect": ["groups"], {"copy": [src, dst]};  build_inputs  other folders it is built from
  args, env, pad, frames (12000), timeout (900 s)
  end, fail, pass   regexes: the end line, failing lines, lines that must appear
  watch         {"when": FILE, "copy": [[FROM, TO]], "run": [...], "write": FILE}: done once when the file appears
  runs          several launches in one data root ("reuse": true for a load), each with its own overrides
  load, load_lines, load_allow, load_conflicts   what the load check expects: refused or skip, lines, problem lines,
                mods that want the same one slot;  pilot  a plan for tests/mods/dormin_pilot (examples);
                its "file" names a plan in the example's folder (its tests/route.json), the other keys laid over it

  --quick  one launch with every test mod and example enabled, to the title: each loads (or is refused as its
           manifest expects) with no error; then the probes marked "quick".
  --full   every probe whose manifest sets "full" (the probes with checks), the example colossus fight's pilot run,
           and a line for each example from the probes that run it.
  --all    every runnable probe, measurement-only ones included.
  --only   the named probes or examples, whatever their set.

Every run is headless, silent and hidden (AOM_HEADLESS, AOM_MUTE, SDL_AUDIODRIVER=disk, AOM_NO_VSYNC, no window) in a
fresh data root and an empty cwd under WORK (default <temp>/aom_mod_probes), on the exe
(default build_fast/RelWithDebInfo/awakening_of_mono). A run holds a run slot (an owner_ file in an empty slot
folder) while the game runs; two run at once at most, the second only with more than 10 GB of memory free.

One line per mod: PASS, FAIL (the first failing check), CRASH (the exit code, the dump), TIMEOUT, SKIP (why).
Exit: 0 when nothing failed, 1 on any FAIL, CRASH or TIMEOUT, 2 bad arguments, 3 nothing could run (no exe or disc, or --only named
nothing but SKIPs).
"""
import argparse
import concurrent.futures
import ctypes
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
TESTS = os.path.join(REPO, "tests", "mods")
EXAMPLES = os.path.join(REPO, "mods_examples")
EXE_NAME = "awakening_of_mono" + (".exe" if os.name == "nt" else "")
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
NEW_GAME = "650:cross,700:cross,1920:cross,2250:start"
TITLE = "650:cross,700:cross"
END = r"STAGE done|PROBE done|SPEED PROBE DONE|LOOK DONE|PATH PROBE DONE"
FAIL = r"\bFAIL(ED)?\b|STAGE failed|\bfails=[1-9]"
SLOT_NAMES = ("aom_mods_run_slot1", "aom_mods_run_slot2")


def default_slots():
    """The mods session's run slot folders, in the first folder above the checkout that holds them."""
    d = REPO
    while os.path.dirname(d) != d:
        d = os.path.dirname(d)
        found = [os.path.join(d, n) for n in SLOT_NAMES if os.path.isdir(os.path.join(d, n))]
        if found:
            return found
    return []
STAGE_IGNORE = shutil.ignore_patterns("probe.json", "import", "__pycache__", "groups_build", "*.pyc")


def say(*a):
    print(*a, flush=True)


# ---------------------------------------------------------------------------------------------------------------- the mods


def load_json(path, default=None):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except FileNotFoundError:
        return default


class Entry:
    def __init__(self, name, folder, kind, man):
        self.name, self.folder, self.kind, self.man = name, folder, kind, man or {}
        mj = load_json(os.path.join(folder, "mod.json"), {}) or {}
        self.id = mj.get("id", name)
        self.has_manifest = man is not None

    @property
    def rel(self):
        return os.path.relpath(self.folder, REPO).replace("\\", "/")


def find_entries():
    out = {}
    examples = load_json(os.path.join(TESTS, "examples.json"), {}) or {}
    for base, kind in ((TESTS, "probe"), (EXAMPLES, "example")):
        for name in sorted(os.listdir(base)):
            d = os.path.join(base, name)
            if not os.path.isfile(os.path.join(d, "mod.json")):
                continue
            man = load_json(os.path.join(d, "probe.json")) if kind == "probe" else examples.get(name)
            out[name] = Entry(name, d, kind, man)
    return out


# --------------------------------------------------------------------------------------------------------------- the builds


class Ctx:
    def __init__(self, a, entries):
        self.a, self.entries = a, entries
        self.exe, self.disc = a.exe, a.disc
        self.nico = os.path.join(a.disc, "NICO.DAT")
        self.work = a.work
        self.cache = os.path.join(a.work, "cache")
        self.lock = threading.Lock()
        self.built = {}
        self.slots = a.slots
        self.running = 0
        self.cond = threading.Condition()


def subst(v, ctx, entry, out):
    music = ctx.a.music or ""
    rep = {"{py}": sys.executable, "{repo}": REPO, "{mod}": entry.folder, "{out}": out, "{nico}": ctx.nico,
           "{music}": music, "{preview}": os.path.join(os.path.dirname(ctx.disc), "preview", "NICO.DAT")}
    if isinstance(v, list):
        res = []
        for x in v:
            if x == "{music_args}":
                res += ["--music", music] if music else []
            else:
                res.append(subst(x, ctx, entry, out))
        return res
    for k, r in rep.items():
        v = v.replace(k, r)
    return v


def tree_hash(folder, h):
    skip = {"groups", "groups_build", "music", "__pycache__", "text", "build.json"}
    for root, dirs, files in os.walk(folder):
        dirs[:] = sorted(d for d in dirs if d not in skip or root != folder)
        for f in sorted(files):
            if f.endswith(".pyc"):
                continue
            p = os.path.join(root, f)
            h.update(os.path.relpath(p, folder).replace("\\", "/").encode())
            with open(p, "rb") as fh:
                h.update(hashlib.sha1(fh.read()).digest())


def build(ctx, entry):
    """-> (overlay folder or None, error or None). The overlay holds what the build made, laid over the mod's copy."""
    steps = entry.man.get("build") or []
    if not steps:
        return None, None
    with ctx.lock:
        if entry.name in ctx.built:
            return ctx.built[entry.name]
        h = hashlib.sha1(json.dumps(steps, sort_keys=True).encode())
        tree_hash(entry.folder, h)
        for src in entry.man.get("build_inputs", []):
            tree_hash(os.path.join(REPO, src), h)
        if any("{music" in json.dumps(s) for s in steps) and ctx.a.music:
            h.update(("%s:%d" % (os.path.basename(ctx.a.music), os.path.getsize(ctx.a.music))).encode())
        out = os.path.join(ctx.cache, "%s-%s" % (entry.name, h.hexdigest()[:12]))
        done = os.path.join(out, ".built")
        if os.path.isfile(done) and not ctx.a.rebuild:
            ctx.built[entry.name] = (out, None)
            return out, None
        for old in os.listdir(ctx.cache) if os.path.isdir(ctx.cache) else []:
            if old.startswith(entry.name + "-"):
                shutil.rmtree(os.path.join(ctx.cache, old), ignore_errors=True)
        os.makedirs(os.path.join(out, ".tmp"), exist_ok=True)  # a step's scratch files; never staged
        log = os.path.join(ctx.cache, entry.name + ".build.log")
        t0 = time.time()
        err = None
        with open(log, "w", encoding="utf-8") as lf:
            for st in steps:
                if "copy" in st:
                    src, dst = subst(st["copy"][0], ctx, entry, out), os.path.join(out, st["copy"][1])
                    if not os.path.exists(src):
                        err = "missing %s" % os.path.relpath(src, REPO)
                        break
                    if os.path.isdir(dst):
                        shutil.rmtree(dst)
                    shutil.copytree(src, dst) if os.path.isdir(src) else shutil.copyfile(src, dst)
                    continue
                if "write" in st:
                    p = os.path.join(out, st["write"])
                    os.makedirs(os.path.dirname(p), exist_ok=True)
                    with open(p, "w", encoding="utf-8", newline="\n") as f:
                        json.dump(st["data"], f, indent=1)
                    continue
                cmd = subst(st["cmd"], ctx, entry, out)
                lf.write("$ %s\n" % " ".join(cmd))
                lf.flush()
                rc = subprocess.call(cmd, cwd=REPO, stdout=lf, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                     creationflags=NO_WINDOW)
                if rc:
                    script = next((os.path.basename(x) for x in cmd[1:] if x.endswith(".py")), cmd[0])
                    err = "build step %s exited %d (%s)" % (script, rc, log)
                    break
                for c in st.get("collect", []):
                    if isinstance(c, list):  # [made where, into the build's folder at]
                        src, dst = subst(c[0], ctx, entry, out), os.path.join(out, c[1])
                    else:
                        src, dst = os.path.join(entry.folder, c), os.path.join(out, c)
                    if not os.path.exists(src):
                        err = "the build made no %s" % src
                        break
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    if os.path.isdir(dst):
                        shutil.rmtree(dst)
                    shutil.move(src, dst)
                if err:
                    break
        if err is None:
            with open(done, "w") as f:
                f.write("%.0f s\n" % (time.time() - t0))
        ctx.built[entry.name] = (out if err is None else None, err)
        return ctx.built[entry.name]


def stage(ctx, entry, mods_dir, data=None):
    """Copies the mod (and its build) into mods_dir; data: {file name in data/: content or "@<file of the mod>"}."""
    out, err = build(ctx, entry)
    if err:
        return None, err
    dst = os.path.join(mods_dir, entry.id)
    shutil.copytree(entry.folder, dst, ignore=STAGE_IGNORE)
    if out:
        for n in os.listdir(out):
            if n.startswith("."):
                continue
            s = os.path.join(out, n)
            if os.path.isdir(s):
                shutil.copytree(s, os.path.join(dst, n), dirs_exist_ok=True)
            else:
                shutil.copyfile(s, os.path.join(dst, n))
    for name, content in (data or {}).items():
        p = os.path.join(dst, "data", name)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        if isinstance(content, str) and content.startswith("@"):
            shutil.copyfile(os.path.join(entry.folder, content[1:]), p)
        else:
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                json.dump(content, f, indent=1)
    return dst, None


# ----------------------------------------------------------------------------------------------------------------- the runs


def free_gb():
    if os.name == "nt":
        class MS(ctypes.Structure):
            _fields_ = [("dwLength", ctypes.c_uint32), ("dwMemoryLoad", ctypes.c_uint32)] + \
                       [(n, ctypes.c_uint64) for n in ("tp", "ap", "tpf", "apf", "tv", "av", "aev")]
        m = MS()
        m.dwLength = ctypes.sizeof(MS)
        ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
        return m.ap / 2 ** 30
    try:
        with open("/proc/meminfo") as f:
            for ln in f:
                if ln.startswith("MemAvailable:"):
                    return int(ln.split()[1]) / 2 ** 20
    except OSError:
        pass
    return 0.0


def take_slot(ctx, tag):
    """Waits for an empty slot folder and writes owner_<tag> into it; with no slot folders, waits for a turn."""
    limit = min(ctx.a.jobs, len(ctx.slots)) if ctx.slots else 1
    with ctx.cond:
        while ctx.running >= 1 and (ctx.running >= limit or free_gb() < 10.0):
            ctx.cond.wait(15)
        ctx.running += 1
    if not ctx.slots:
        return None
    while True:
        for s in ctx.slots:
            try:
                if os.path.isdir(s) and not os.listdir(s):
                    p = os.path.join(s, "owner_" + tag)
                    with open(p, "w") as f:
                        f.write(str(os.getpid()))
                    if os.listdir(s) == ["owner_" + tag]:
                        return p
                    os.remove(p)
            except OSError:
                pass
        time.sleep(10)


def give_slot(ctx, p):
    if p:
        try:
            os.remove(p)
        except OSError:
            pass
    with ctx.cond:
        ctx.running -= 1
        ctx.cond.notify_all()


def game_env(ctx, data, enabled, spec):
    env = {k: v for k, v in os.environ.items() if not k.startswith("AOM_")}
    # AOM_FRAME_RATE=60: an empty frame_rate is Match Screen; the probes were written for 60.
    env.update({"AOM_HEADLESS": "1", "AOM_MUTE": "1", "SDL_AUDIODRIVER": "disk", "AOM_NO_VSYNC": "1",
                "AOM_NO_FPS_CAP": "1", "AOM_CHARACTER_CACHE": "0", "AOM_DEVELOPER_MODE": "1", "AOM_FRAME_RATE": "60",
                "AOM_DISC_DIR": ctx.disc, "AOM_DATA_ROOT": data, "AOM_MODS_ENABLED": ",".join(enabled)})
    pad = spec.get("pad", NEW_GAME)
    if pad:
        env["AOM_PAD_SCRIPT"] = pad
    for k, v in (spec.get("env") or {}).items():
        if v is None:
            env.pop(k, None)
        else:
            env[k] = str(v)
    return env


def run_game(ctx, name, run_dir, enabled, spec, ids, mod_dir, watch_ok):
    """One launch. -> dict(rc, how, secs, log)."""
    data, cwd = os.path.join(run_dir, "data"), os.path.join(run_dir, "cwd")
    os.makedirs(cwd, exist_ok=True)
    log_path = os.path.join(ctx.work, "logs", name + ".log")
    os.makedirs(os.path.dirname(log_path), exist_ok=True)
    args = list(spec.get("args", ["--cutscene-fast"])) + ["--exit-frames", str(spec.get("frames", 12000))]
    env = game_env(ctx, data, enabled, spec)
    end_re = re.compile(spec.get("end", END))
    anchored = spec.get("end", END).startswith("^")  # an end line of the game's, not the probe's
    stop_re = re.compile(spec.get("stop", r"STAGE failed|parked permanently|ending the run|========== CRASH"))
    mine = tuple("[mod %s]" % i for i in ids)
    watches = [dict(w) for w in spec.get("watch", [])]
    timeout = spec.get("timeout", 900)
    slot = take_slot(ctx, "probe_runner_%d_%s" % (os.getpid(), name))
    t0 = time.time()
    how = "exited by itself"
    try:
        with open(log_path, "wb") as out:
            p = subprocess.Popen([ctx.exe] + args, cwd=cwd, env=env, stdout=out, stderr=subprocess.STDOUT,
                                 stdin=subprocess.DEVNULL, creationflags=NO_WINDOW)
            pos, tail = 0, b""
            ended_at = None
            while p.poll() is None:
                time.sleep(1)
                with open(log_path, "rb") as f:
                    f.seek(pos)
                    chunk = f.read()
                pos += len(chunk)
                parts = (tail + chunk).split(b"\n")
                tail = parts.pop()
                lines = [x.decode("utf-8", "replace").rstrip("\r") for x in parts]
                for ln in lines:
                    if ended_at is None and (((anchored or ln.startswith(mine)) and end_re.search(ln)) or
                                             stop_re.search(ln)):
                        ended_at = time.time()
                for w in watches:
                    if not w.get("done") and os.path.isfile(os.path.join(mod_dir, w["when"])):
                        time.sleep(0.5)
                        watch_ok.append(do_watch(ctx, w, mod_dir))
                        w["done"] = True
                if ended_at and time.time() - ended_at > spec.get("linger", 3):
                    how = "stopped at the end line"
                    break
                if time.time() - t0 > timeout:
                    how = "timed out after %d s" % timeout
                    break
            if p.poll() is None:
                p.kill()
                p.wait()
    finally:
        give_slot(ctx, slot)
    for junk in ("sdlaudio.raw",):
        jp = os.path.join(cwd, junk)
        if os.path.exists(jp):
            os.remove(jp)
    return {"rc": p.returncode, "how": how, "secs": time.time() - t0, "log": log_path, "pid": p.pid}


def do_watch(ctx, w, mod_dir):
    for src, dst in w.get("copy", []):
        shutil.copyfile(os.path.join(mod_dir, src), os.path.join(mod_dir, dst))
    if w.get("run"):
        cmd = [x.replace("{py}", sys.executable).replace("{repo}", REPO).replace("{staged}", mod_dir)
               for x in w["run"]]
        rc = subprocess.call(cmd, cwd=REPO, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT,
                             stdin=subprocess.DEVNULL, creationflags=NO_WINDOW)
        if rc:
            return "watch step %s exited %d" % (os.path.basename(cmd[1]), rc)
    if w.get("write"):
        p = os.path.join(mod_dir, w["write"])
        with open(p, "w", encoding="utf-8") as f:
            json.dump({"by": "run_mod_probes"}, f)
    return None


def dump_of(text, pid):
    m = re.search(r"Minidump: (\S+)", text)
    if m:
        return os.path.basename(m.group(1))
    base = os.path.join(os.environ.get("LOCALAPPDATA", ""), "CrashDumps")
    for n in ("awakening_of_mono.exe.%d.dmp" % pid, "%s.%d.dmp" % (EXE_NAME, pid)):
        if os.path.isfile(os.path.join(base, n)):
            return n
    return "no dump"


def judge(text, res, spec, ids, all_ids):
    """-> (status, detail, passes)."""
    lines = text.splitlines()
    mine = tuple("[mod %s]" % i for i in ids)
    own = [ln for ln in lines if ln.startswith(mine)]
    end_re, fail_re = re.compile(spec.get("end", END)), re.compile(spec.get("fail", FAIL))
    passes = sum(1 for ln in own if re.search(r": PASS\b", ln))
    crash = next((i for i, ln in enumerate(lines) if "========== CRASH" in ln), None)
    if crash is not None:
        exc = next((ln for ln in lines[crash:crash + 4] if ln.startswith("Exception")), "")
        return "CRASH", "%s; exit %s; dump %s" % (exc[:120] or "the crash handler ran", res["rc"],
                                                   dump_of(text, res["pid"])), passes
    errors = [ln for ln in lines if re.match(r"\[mod [^\]]+\] error:", ln) and
              ln.split("]")[0][5:] in all_ids]
    errors += [ln for ln in lines if re.match(r"\[mods\] (\S+) (refused|not loaded):", ln)]
    if errors:
        return "FAIL", errors[0][:200], passes
    park = next((ln for ln in lines if "parked permanently" in ln), None)
    if park:
        return "FAIL", "a task parked: " + park.strip()[:160], passes
    fails = [ln for ln in own if fail_re.search(ln.split(":", 1)[1] if ":" in ln else ln)]
    if fails:
        body = fails[0].split("] info: ", 1)[-1]
        return "FAIL", "%s (%d failing line(s), %d PASS)" % (body.strip()[:170], len(fails), passes), passes
    end = next((ln for ln in (lines if spec.get("end", END).startswith("^") else own) if end_re.search(ln)), None)
    for rx in spec.get("pass", []) if end is not None else []:
        if not any(re.search(rx, ln) for ln in lines):
            return "FAIL", "no line matches %r" % rx, passes
    if end is None:
        if res["how"].startswith("timed out"):
            return "TIMEOUT", "no end line (%s) in %s" % (spec.get("end", END), res["how"]), passes
        if res["rc"] not in (0, None):
            return "CRASH", "exit %s before the end line; dump %s" % (res["rc"], dump_of(text, res["pid"])), passes
        return "TIMEOUT", "--exit-frames %s reached before the end line" % spec.get("frames", 12000), passes
    body = end.split("] info: ", 1)[-1].strip()
    return "PASS", ("%d checks PASS; " % passes if passes else "") + body[:100], passes


def run_entry(ctx, entry, jobs_override=None):
    """Runs a probe (all its runs) -> (status, detail, launches, seconds)."""
    man = entry.man
    runs = man.get("runs") or [{}]
    base = {k: v for k, v in man.items() if k != "runs"}
    run_dir = os.path.join(ctx.work, "runs", entry.name)
    if os.path.isdir(run_dir):
        shutil.rmtree(run_dir, ignore_errors=True)
    mods_dir = os.path.join(run_dir, "data", "mods")
    os.makedirs(mods_dir)
    enabled, ids = [], [entry.id]
    for w in man.get("with", []):
        other = ctx.entries.get(os.path.basename(w))
        if other is None:
            return "SKIP", "no mod %s" % w, 0, 0.0
        _, err = stage(ctx, other, mods_dir, other.man.get("data") if other.kind == "example" else None)
        if err:
            return "FAIL", "%s's build: %s" % (other.name, err), 0, 0.0
        enabled.append(other.id)
    pilot = man.get("pilot")
    if pilot and "file" in pilot:
        plan = load_json(os.path.join(entry.folder, pilot["file"]))
        if not plan:
            return "FAIL", "the pilot's plan %s is missing or empty" % pilot["file"], 0, 0.0
        pilot = dict(plan, **{k: v for k, v in pilot.items() if k != "file"})
    if entry.kind == "example":
        _, err = stage(ctx, entry, mods_dir)
        if err:
            return "FAIL", "build: " + err, 0, 0.0
        pdir, err = stage(ctx, ctx.entries["dormin_pilot"], mods_dir, {"plan.json": pilot})
        mj = load_json(os.path.join(pdir, "mod.json"))
        mj["dependencies"] = [entry.id]
        with open(os.path.join(pdir, "mod.json"), "w", encoding="utf-8", newline="\n") as f:
            json.dump(mj, f, indent=2)
        enabled += [entry.id, "dormin_pilot"]
        ids = ["dormin_pilot"]
        mod_dir = pdir
    else:
        mod_dir, err = stage(ctx, entry, mods_dir, man.get("data"))
        if err:
            return "FAIL", "build: " + err, 0, 0.0
        enabled.append(entry.id)
    total, passes, launches = 0.0, 0, 0
    detail, first_bad = "", None
    for i, r in enumerate(runs):
        spec = dict(base)
        spec.update(r)
        for name, content in (r.get("data") or {}).items():
            p = os.path.join(mod_dir, "data", name)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            if isinstance(content, str) and content.startswith("@"):
                shutil.copyfile(os.path.join(entry.folder, content[1:]), p)
            else:
                with open(p, "w", encoding="utf-8", newline="\n") as f:
                    json.dump(content, f, indent=1)
        if not r.get("reuse") and i:
            shutil.rmtree(os.path.join(run_dir, "cwd"), ignore_errors=True)
        watch_ok = []
        label = entry.name + ("" if len(runs) == 1 else "." + r.get("name", str(i + 1)))
        res = run_game(ctx, label, run_dir, enabled, spec, ids, mod_dir, watch_ok)
        launches += 1
        total += res["secs"]
        with open(res["log"], encoding="utf-8", errors="replace") as f:
            text = f.read()
        if "[disc] SCES_533.26" not in text:
            st, why, n = "FAIL", "the log names no retail PAL disc ([disc] SCES_533.26)", 0
        else:
            st, why, n = judge(text, res, spec, ids, set(enabled))
        bad = next((w for w in watch_ok if w), None)
        if st == "PASS" and bad:
            st, why = "FAIL", bad
        passes += n
        tag = "" if len(runs) == 1 else "%s: " % r.get("name", str(i + 1))
        if st != "PASS":
            why += " [log %s]" % res["log"]
            if first_bad is None:
                first_bad = st
            # A later run on its own data root still runs; one that reuses this run's card cannot.
            if i + 1 < len(runs) and runs[i + 1].get("reuse"):
                detail = (detail + "; " if detail else "") + tag + why
                break
        detail = (detail + "; " if detail else "") + tag + why
    if not ctx.a.keep:
        shutil.rmtree(run_dir, ignore_errors=True)
    return first_bad or "PASS", detail, launches, total


# ----------------------------------------------------------------------------------------------------------- the load check


def load_check(ctx):
    """One launch to the title with every mod enabled -> list of (name, status, detail)."""
    run_dir = os.path.join(ctx.work, "runs", "_load_check")
    if os.path.isdir(run_dir):
        shutil.rmtree(run_dir, ignore_errors=True)
    mods_dir = os.path.join(run_dir, "data", "mods")
    os.makedirs(mods_dir)
    rows, staged = [], []
    for e in ctx.entries.values():
        if e.man.get("load") == "skip":
            rows.append((e.name, "SKIP", e.man.get("load_why", "left out of the load check")))
            continue
        try:
            _, err = stage(ctx, e, mods_dir)
        except OSError as ex:
            err = str(ex)
        if err:
            rows.append((e.name, "FAIL", "build: " + err))
            continue
        staged.append(e)
    # At cutscene speed the title is up by frame ~1900; the start counts as good there. That line comes only with a
    # settings file (a headless run has none unless AOM_SETTINGS_FILE names one), so the launch gets its own. A probe's
    # own "STAGE failed" at the title (it is not in a New Game here) does not end this launch; a crash or a park does.
    spec = {"pad": TITLE, "args": ["--cutscene-fast"], "frames": 4000, "timeout": 600,
            "end": r"^\[mods\] this start with mods counts", "linger": 8,
            "stop": r"parked permanently|ending the run|========== CRASH",
            "env": {"AOM_SETTINGS_FILE": os.path.join(run_dir, "data", "aom_settings.ini")}}
    res = run_game(ctx, "_load_check", run_dir, [e.id for e in staged], spec, ["_none_"], mods_dir, [])
    with open(res["log"], encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    good = any(ln.startswith("[mods] this start with mods counts as good") for ln in lines)
    crash = any("========== CRASH" in ln for ln in lines)
    for e in staged:
        want = e.man.get("load", "loaded")
        pre = ("[mods] %s " % e.id, "[mod %s] error:" % e.id, "[mod-groups] %s/" % e.id, "[mod-assets] %s" % e.id)
        mine = [ln for ln in lines if ln.startswith(pre)]
        refused = next((ln for ln in mine if " refused: " in ln or " not loaded: " in ln), None)
        bad_group = re.compile(r"cannot|refused|does not|error|fail|missing|not a |too ")
        errors = [ln for ln in mine if " error:" in ln or "problem" in ln or
                  (ln.startswith("[mod-groups]") and bad_group.search(ln.split(": ", 1)[-1]))]
        allow = re.compile(e.man.get("load_allow", r"^$"))
        errors = [ln for ln in errors if not allow.search(ln)]
        # A group built by hand and not here: the mod's Lua still loads; say so instead of failing it.
        def unbuilt_group(ln):
            m = re.search(r"(?:%s/|Group )(\S+?):? (?:not added: )?group\.json cannot be read" % re.escape(e.id), ln)
            return m.group(1) if m and not os.path.isdir(os.path.join(mods_dir, e.id, "groups", m.group(1))) else None
        unbuilt = sorted({unbuilt_group(ln) for ln in errors} - {None})
        errors = [ln for ln in errors if unbuilt_group(ln) is None]
        if unbuilt and "load_note" not in e.man:
            e.man["load_note"] = "group %s not built here (%s)" % (", ".join(unbuilt), e.man.get("skip", "built by hand"))
        need = [rx for rx in e.man.get("load_lines", []) if not any(re.search(rx, ln) for ln in lines)]
        # Two mods that want the one slot (Agro's mount, the player's motion graft): whichever asks second gives way
        # with a warning naming the first; that is the expected conflict, an error or a crash is not.
        gave_way = next((ln for ln in lines if ln.startswith("[mod %s] warn:" % e.id) and any(
            "mod %s " % o in ln for o in e.man.get("load_conflicts", []))), None)
        if want == "refused":
            rows.append((e.name, "PASS" if refused and not need else "FAIL",
                         (refused or "loaded, but its manifest expects a refusal").split("] ", 1)[-1][:150]))
        elif refused:
            rows.append((e.name, "FAIL", refused.split("] ", 1)[-1][:150]))
        elif errors:
            rows.append((e.name, "FAIL", errors[0][:170]))
        elif need:
            rows.append((e.name, "FAIL", "no line matches %r" % need[0]))
        elif not good and not crash:
            rows.append((e.name, "TIMEOUT", "the title never counted the start as good [log %s]" % res["log"]))
        else:
            note = [e.man["load_note"]] if e.man.get("load_note") else []
            if gave_way:
                note.append("gave way, the expected conflict: " + gave_way.split("] warn: ", 1)[-1][:110])
            rows.append((e.name, "PASS", "; ".join(["loads at the title"] + note)))
    if crash:
        # One line for the launch: each mod's own load lines above came before it.
        at = next(i for i, ln in enumerate(lines) if "========== CRASH" in ln)
        frames = [ln.strip() for ln in lines[at:at + 8] if "!" in ln][:2]
        rows.append(("_load_check", "CRASH", "%s; %s; exit %s, dump %s [log %s]" % (
            lines[at + 1][:90], " <- ".join(f.split("!", 1)[1].split(" (")[0] for f in frames), res["rc"],
            dump_of("\n".join(lines), res["pid"]), res["log"])))
    if not ctx.a.keep:
        shutil.rmtree(run_dir, ignore_errors=True)
    say("load check: %d mods in one launch, %.0f s, %s" % (len(staged), res["secs"], res["how"]))
    return rows


# --------------------------------------------------------------------------------------------------------------------- main


def find_exe(given):
    for cand in (given, os.environ.get("AOM_EXE_PATH"), os.path.join(REPO, "build_fast", "RelWithDebInfo", EXE_NAME),
                 os.path.join(REPO, "build_fast", EXE_NAME)):
        if cand and os.path.isfile(cand):
            return os.path.abspath(cand)
    return None


def find_disc(given):
    """The folder holding the retail NICO.DAT: --disc, AOM_DISC_DIR, or isos/retail in the repo or a folder above it."""
    cands = [given, os.environ.get("AOM_DISC_DIR")]
    d = REPO
    while True:
        cands.append(os.path.join(d, "isos", "retail"))
        if os.path.dirname(d) == d:
            break
        d = os.path.dirname(d)
    for cand in cands:
        if cand and os.path.isfile(os.path.join(cand, "NICO.DAT")):
            return os.path.abspath(cand)
    return None


def why_not(e, mode):
    """The SKIP reason for an entry in this mode, or None when it runs."""
    m = e.man
    if e.kind == "probe" and not e.has_manifest:
        return "no probe.json"
    if m.get("skip"):
        return m["skip"]
    if e.kind == "example" and not m.get("pilot"):
        return None
    if mode == "all":
        return None
    kind = m.get("kind", "check")
    if mode == "full" and not m.get("full", kind == "check"):
        return {"measure": "measurement only, no check of its own (--only runs it)",
                "companion": m.get("why", "runs beside another mod"),
                "fixture": m.get("why", "a fixture, not a probe")}.get(kind, m.get("why", "not in the --full set"))
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--quick", action="store_true")
    g.add_argument("--full", action="store_true")
    g.add_argument("--all", action="store_true")
    g.add_argument("--only")
    g.add_argument("--list", action="store_true")
    ap.add_argument("--exe")
    ap.add_argument("--disc")
    ap.add_argument("--music", help="a music file of your own for beach_episode's make_mod.py --music (only read)")
    ap.add_argument("--work", default=os.path.join(os.environ.get("TEMP", "/tmp"), "aom_mod_probes"))
    ap.add_argument("--slots", nargs="*", default=None, help="run slot folders (default the mods run slots if present)")
    ap.add_argument("--jobs", type=int, default=2, help="games at once, at most 2")
    ap.add_argument("--rebuild", action="store_true", help="build every group again")
    ap.add_argument("--keep", action="store_true", help="keep each run's data root")
    ap.add_argument("--build-only", action="store_true", help="build the selection's groups and stop")
    a = ap.parse_args()
    a.jobs = max(1, min(a.jobs, 2))
    entries = find_entries()
    mode = "quick" if a.quick else "full" if a.full else "all" if a.all else "only" if a.only else "list"
    if a.list:
        for e in entries.values():
            why = why_not(e, "full")
            if e.kind == "example" and not e.man.get("pilot"):
                why = "its line comes from the probes that run it" if why is None else why
                say("%-8s %-28s %s" % (e.kind, e.name, why))
                continue
            say("%-8s %-28s %s" % (e.kind, e.name, ("full" if why is None else "skip: " + why)))
        return 0
    a.exe, a.disc = find_exe(a.exe), find_disc(a.disc)
    if (a.exe is None and not a.build_only) or a.disc is None:
        say("UNMEASURED: exe %s, disc %s" % (a.exe, a.disc))
        return 3
    if a.slots is None:
        a.slots = default_slots()
    say("run slots: %s" % (", ".join(a.slots) or "none (one game at a time, no slot files)"))
    a.work = os.path.abspath(a.work)
    os.makedirs(os.path.join(a.work, "cache"), exist_ok=True)
    if a.music and not os.path.isfile(a.music):
        ap.error("--music %s: no such file" % a.music)
    ctx = Ctx(a, entries)
    if a.exe:
        say("exe %s (%s), disc %s, work %s" % (a.exe, time.strftime("%Y-%m-%d %H:%M", time.localtime(
            os.path.getmtime(a.exe))), a.disc, a.work))
    t0 = time.time()
    rows = []
    if mode == "quick" and a.build_only:
        todo = list(entries.values())
    elif mode == "quick":
        rows += [(n, s, d) for n, s, d in load_check(ctx)]
        todo = [e for e in entries.values() if e.man.get("quick") and why_not(e, "full") is None]
    elif mode == "only":
        names = [n.strip() for n in a.only.split(",") if n.strip()]
        bad = [n for n in names if n not in entries]
        if bad:
            ap.error("no test mod or example named %s" % ", ".join(bad))
        todo = [entries[n] for n in names]
    else:
        todo = []
        for e in entries.values():
            why = why_not(e, mode)
            if e.kind == "example" and not e.man.get("pilot"):
                continue
            if why:
                rows.append((e.name, "SKIP", why))
            else:
                todo.append(e)
    runnable = []
    for e in todo:
        why = why_not(e, "all") if mode == "only" else None
        if why or (e.kind == "example" and not e.man.get("pilot")):
            rows.append((e.name, "SKIP", why or "an example with no run of its own"))
        else:
            runnable.append(e)
    for e in runnable:
        for w in e.man.get("with", []):
            other = entries.get(os.path.basename(w))
            if other:
                build(ctx, other)
        build(ctx, e)
    if a.build_only:
        bad = 0
        sel = todo if mode == "quick" else runnable
        for e in sorted(set(sel) | {entries[os.path.basename(w)] for e in sel for w in e.man.get("with", [])
                                    if os.path.basename(w) in entries}, key=lambda x: x.name):
            if e.man.get("build"):
                out, err = build(ctx, e)
                bad += err is not None
                say("%-7s %-28s %s" % ("FAIL" if err else "BUILT", e.name, err or out))
        return 1 if bad else 0
    launches = 0
    results = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        futs = {pool.submit(run_entry, ctx, e): e for e in runnable}
        for fut in concurrent.futures.as_completed(futs):
            e = futs[fut]
            try:
                st, detail, n, secs = fut.result()
            except Exception as ex:  # a runner fault must not read as a result
                st, detail, n, secs = "FAIL", "runner error: %r" % ex, 0, 0.0
            launches += n
            results[e.name] = st
            rows.append((e.name, st, "%s (%.0f s)" % (detail, secs) if n else detail))
            say("%-7s %-28s %s" % (st, e.name, rows[-1][2]))
    if mode in ("full", "all"):
        for e in entries.values():
            if e.kind != "example" or e.man.get("pilot"):
                continue
            by = [p.name for p in entries.values() if p.kind == "probe" and
                  any(os.path.basename(w) == e.name for w in p.man.get("with", []) + p.man.get("covers", []))]
            ran = [n for n in by if n in results]
            if not ran:
                rows.append((e.name, "SKIP", e.man.get("why", "no probe runs it in this set (--quick loads it)")))
            else:
                bad = [n for n in ran if results[n] != "PASS"]
                rows.append((e.name, results[bad[0]] if bad else "PASS",
                             "by %s" % ", ".join(("%s %s" % (n, results[n])) for n in ran)))
    say("")
    order = {"probe": 0, "example": 1}
    for name, st, detail in sorted(rows, key=lambda r: (order.get(entries[r[0]].kind, 2) if r[0] in entries else 2,
                                                         r[0])):
        say("%-7s %-28s %s" % (st, name, detail))
    counts = {}
    for _, st, _ in rows:
        counts[st] = counts.get(st, 0) + 1
    say("")
    say("%s; %d launches, %.0f min" % (", ".join("%d %s" % (counts.get(k, 0), k) for k in
                                                ("PASS", "FAIL", "CRASH", "TIMEOUT", "SKIP")), launches + (
        1 if mode == "quick" else 0), (time.time() - t0) / 60))
    if any(st in ("FAIL", "CRASH", "TIMEOUT") for _, st, _ in rows):
        return 1
    return 3 if mode == "only" and not counts.get("PASS") else 0


if __name__ == "__main__":
    sys.exit(main())
