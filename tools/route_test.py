#!/usr/bin/env python3
"""Run a colossus mod's route file headless with the test pilot and report each step.

    python tools/route_test.py MOD_DIR [--route FILE] [--exe EXE] [--disc DIR] [--frames N] [--timeout S]
                               [--work DIR] [--keep] [--place] [--no-top-up] [--judge LOG]

MOD_DIR is a colossus mod folder with its asset groups built (groups/, make_mod.py). The route file (default
MOD_DIR/tests/route.json) is the pilot's plan: the way up the body, step by step, and the stabs. Its format is in
docs_site/docs/tutorials/route-tests.md.

The tool makes a fresh data root (the mod, and the pilot from tests/mods/dormin_pilot pointed at it), runs the
exe in it headless, silent and with no window, for at most --frames frames, and stops it once the pilot
is done. It then prints, from the run's log:

  step N  done | FAILED  what the step did, and for a failure why (grip lost, slipped, fell off, out of reach,
                         stuck window ended, out of time, ...)
  stab    each stab on a weak point: the life it took
  felled  yes or no, and whether a test aid ran (placements, drops, the hp and grip top-up, death off)
  story   the save-backed story bytes at the start of play and once the colossus is gone: same or DIFFERS
  health  CRASH lines, a stopped run ([recover]), mod errors

The pilot is a test aid, not a player: see the docs page for what it can and cannot do that a person can.
--judge LOG re-reads a saved log without running. Exit: 0 the route complete, felled, story same, no crash / 1 any
of those not / 2 bad arguments / 3 UNMEASURED (no exe, no game files, or the run never reached play).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
PILOT = os.path.join(REPO, "tests", "mods", "dormin_pilot")
PILOT_ID = "dormin_pilot"
EXE_NAME = "awakening_of_mono" + (".exe" if os.name == "nt" else "")


def find_exe(given):
    for cand in (given, os.environ.get("AOM_EXE_PATH"),
                 os.path.join(REPO, "build_fast", "RelWithDebInfo", EXE_NAME),
                 os.path.join(REPO, "build_fast", EXE_NAME)):
        if cand and os.path.isfile(cand):
            return os.path.abspath(cand)
    return None


def find_disc(given):
    for cand in (given, os.environ.get("AOM_DISC_DIR"), os.path.join(REPO, "isos", "retail"),
                 os.path.join(os.path.dirname(REPO), "isos", "retail"),
                 os.path.join(os.path.dirname(os.path.dirname(REPO)), "isos", "retail")):
        if cand and os.path.isfile(os.path.join(cand, "NICO.DAT")):
            return os.path.abspath(cand)
    return None


def make_root(work, mod_dir, mod_id, plan):
    data = os.path.join(work, "data")
    mods = os.path.join(data, "mods")
    os.makedirs(mods)
    os.makedirs(os.path.join(work, "cwd"))
    shutil.copytree(mod_dir, os.path.join(mods, mod_id), ignore=shutil.ignore_patterns("import", "__pycache__"))
    pdir = os.path.join(mods, PILOT_ID)
    shutil.copytree(PILOT, pdir)
    with open(os.path.join(pdir, "mod.json"), encoding="utf-8") as f:
        pj = json.load(f)
    pj["dependencies"] = [mod_id]
    with open(os.path.join(pdir, "mod.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(pj, f, indent=2)
    os.makedirs(os.path.join(pdir, "data"), exist_ok=True)
    with open(os.path.join(pdir, "data", "plan.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(plan, f, indent=1)
    return data


def run(exe, disc, data, cwd, mod_id, frames, timeout, log_path):
    env = dict(os.environ)
    env.update({"AOM_HEADLESS": "1", "AOM_MUTE": "1", "SDL_AUDIODRIVER": "disk", "AOM_NO_FPS_CAP": "1",
                "AOM_CHARACTER_CACHE": "0", "AOM_DEVELOPER_MODE": "1", "AOM_DISC_DIR": disc, "AOM_DATA_ROOT": data,
                "AOM_MODS_ENABLED": "%s,%s" % (mod_id, PILOT_ID),
                # The first-start screen (language, control style) takes a cross at 650 and 700.
                "AOM_PAD_SCRIPT": "650:cross,700:cross"})
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    t0 = time.time()
    with open(log_path, "wb") as out:
        p = subprocess.Popen([exe, "--exit-frames", str(frames)], cwd=cwd, env=env, stdout=out,
                             stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, creationflags=flags)
        ended = None
        while p.poll() is None:
            time.sleep(2)
            if time.time() - t0 > timeout:
                ended = "timed out after %d s" % timeout
                break
            with open(log_path, "rb") as f:
                text = f.read().decode("utf-8", "replace")
            # The STORY line is the pilot's last word on the fight; what follows is the title.
            if "STORY hash" in text or "PILOT done" in text or "PILOT failed" in text or \
                    "parked permanently" in text or "ending the run" in text:
                time.sleep(2)
                ended = "stopped once the pilot was done"
                break
        if p.poll() is None:
            p.kill()
            p.wait()
        rc = p.returncode
    return rc, ended or "exited by itself", time.time() - t0


def optional_steps(plan):
    """The route's step numbers (1-based, as the pilot logs them) marked "optional": a failure there lets it go on."""
    return {k + 1 for k, st in enumerate(plan.get("route") or []) if isinstance(st, dict) and st.get("optional")}


def judge(text, optional=()):
    """-> (report lines, verdict 0/1/3). optional: step numbers whose failure does not fail the route."""
    lines = text.splitlines()
    out = []
    pilot = [ln for ln in lines if "[pilot]" in ln]
    disc = [ln for ln in lines if ln.startswith("[disc]")]
    if disc:
        out.append(disc[0])
    crash = sum(1 for ln in lines if "CRASH" in ln)
    parks = sum(1 for ln in lines if "parked permanently" in ln or "ending the run" in ln)
    errors = [ln for ln in lines if re.match(r"\[mod [^\]]+\] error:", ln)]
    played = any("PILOT in-play" in ln for ln in pilot)
    if not played:
        out.append("never reached play: the pilot's PILOT in-play line is missing")
    steps = []
    for ln in pilot:
        m = re.search(r"ROUTE step (\d+) \((.*)\): (done|FAILED); (.*)$", ln)
        if m:
            k, what, st, rest = m.groups()
            why = rest.split("; why: ", 1)[1] if "; why: " in rest else ""
            where = rest.split("; why: ", 1)[0]
            steps.append(st == "done" or int(k) in optional)
            out.append("step %s  %-6s %s" % (k, st, what))
            out.append("         %s%s" % (where, ("\n         why: " + why) if why else ""))
            continue
        m = re.search(r"stab on point (\d+) \(raised (\d+) ticks, charge ([\d.]+)\): ([\d.]+) -> ([\d.]+)", ln)
        if m:
            out.append("stab    point %s: %s -> %s (charge %s)" % (m.group(1), m.group(4), m.group(5), m.group(3)))
            continue
        if "ROUTE complete" in ln or "ROUTE stopped" in ln:
            out.append("route   " + ("complete" if "complete" in ln else "stopped"))
    result = next((ln.split("RESULT ", 1)[1] for ln in pilot if "RESULT route" in ln), None)
    story = next((ln.split("STORY ", 1)[1] for ln in pilot if "STORY hash" in ln), None)
    out.append("result  " + (result or "no RESULT line (the fight never ended in the run)"))
    out.append("story   " + (story or "no STORY line"))
    out.append("health  %d CRASH, %d stopped run, %d mod error(s)" % (crash, parks, len(errors)))
    out.extend("        " + e for e in errors[:10])
    felled = bool(result and "felled yes" in result)
    aided = bool(result and (re.search(r"(?<!ground )placements [1-9]|drops [1-9]|topped up [1-9]|largest loss in a tick [1-9]",
                                       result)))
    complete = bool(steps) and all(steps) and any("ROUTE complete" in ln for ln in pilot)
    same = bool(story and "(same)" in story)
    if result:
        out.append("felled  %s%s" % ("yes" if felled else "no",
                                     (" (with test aids: see result)" if aided else " (without test aids)")
                                     if felled else ""))
    if not played:
        return out, 3
    ok = complete and felled and same and crash == 0 and parks == 0 and not errors
    out.append("ROUTE_TEST_VERDICT: %s" % ("PASS" if ok else "FAIL"))
    return out, 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mod", nargs="?", help="the colossus mod's folder (its groups built)")
    ap.add_argument("--route", help="the route file (default MOD/tests/route.json)")
    ap.add_argument("--exe", help="the exe (default build_fast/RelWithDebInfo/%s)" % EXE_NAME)
    ap.add_argument("--disc", help="the folder holding the game's NICO.DAT (default AOM_DISC_DIR)")
    ap.add_argument("--frames", type=int, default=40000, help="the most frames the run may take (default 40000)")
    ap.add_argument("--timeout", type=int, default=3600, help="the most seconds the run may take (default 3600)")
    ap.add_argument("--work", help="the folder the data root and the log go in (default a new temporary folder)")
    ap.add_argument("--keep", action="store_true", help="keep the work folder (the log is kept either way with --work)")
    ap.add_argument("--place", action="store_true",
                    help="after the route, let the pilot finish the fight with placements (test aids)")
    ap.add_argument("--no-top-up", action="store_true",
                    help="no hp and grip top-up and death left on: life and grip as a person has them")
    ap.add_argument("--judge", metavar="LOG", help="report on a saved log; run nothing")
    a = ap.parse_args()
    if a.judge:
        opt = set()
        if a.route:
            with open(a.route, encoding="utf-8") as f:
                opt = optional_steps(json.load(f))
        with open(a.judge, encoding="utf-8", errors="replace") as f:
            rep, v = judge(f.read(), opt)
        print("\n".join(rep))
        return v
    if not a.mod:
        ap.error("name a mod folder, or --judge LOG")
    mod_dir = os.path.abspath(a.mod)
    try:
        with open(os.path.join(mod_dir, "mod.json"), encoding="utf-8") as f:
            mod_id = json.load(f)["id"]
    except (OSError, ValueError, KeyError) as e:
        ap.error("%s has no readable mod.json with an id (%s)" % (mod_dir, e))
    route = a.route or os.path.join(mod_dir, "tests", "route.json")
    try:
        with open(route, encoding="utf-8") as f:
            plan = json.load(f)
    except (OSError, ValueError) as e:
        ap.error("the route file %s: %s" % (route, e))
    if not isinstance(plan.get("route"), list) or not plan["route"]:
        ap.error("the route file has no \"route\" list")
    plan.setdefault("fights", ["win"])
    plan.setdefault("idle", 60)
    if a.no_top_up:
        plan["top_up"] = False
    if a.place:
        plan["route_only"] = False
    else:
        plan.setdefault("route_only", True)
    if not os.path.isdir(os.path.join(mod_dir, "groups")):
        print("UNMEASURED: %s has no groups/ (build it first: make_mod.py)" % mod_dir)
        return 3
    exe = find_exe(a.exe)
    if exe is None:
        print("UNMEASURED: no exe (%s); pass --exe" % EXE_NAME)
        return 3
    disc = find_disc(a.disc)
    if disc is None:
        print("UNMEASURED: no NICO.DAT found; pass --disc or set AOM_DISC_DIR")
        return 3
    work = os.path.abspath(a.work) if a.work else tempfile.mkdtemp(prefix="route_test_")
    if a.work:
        if os.path.exists(work) and os.listdir(work):
            ap.error("--work %s is not empty" % work)
        os.makedirs(work, exist_ok=True)
    log_path = os.path.join(work, "log.txt")
    data = make_root(work, mod_dir, mod_id, plan)
    print("route test: %s (%s), route %s, %d steps, %s" % (mod_id, mod_dir, route, len(plan["route"]),
                                                        "route only" if plan["route_only"] else "placements after"))
    rc, how, secs = run(exe, disc, data, os.path.join(work, "cwd"), mod_id, a.frames, a.timeout, log_path)
    print("run: exit %s, %s, %.0f s; log %s" % (rc, how, secs, log_path))
    with open(log_path, encoding="utf-8", errors="replace") as f:
        rep, v = judge(f.read(), optional_steps(plan))
    print("\n".join(rep))
    if not a.keep and not a.work:
        keep_log = os.path.join(tempfile.gettempdir(), "route_test_%s_last.log" % mod_id)
        shutil.copyfile(log_path, keep_log)
        shutil.rmtree(work, ignore_errors=True)
        print("log kept as %s" % keep_log)
    elif a.work and not a.keep:
        shutil.rmtree(os.path.join(work, "data"), ignore_errors=True)
        shutil.rmtree(os.path.join(work, "cwd"), ignore_errors=True)
    return v


if __name__ == "__main__":
    sys.exit(main())
