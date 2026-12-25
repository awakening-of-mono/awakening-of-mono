#!/usr/bin/env python3
"""Time the game tick of several exes on the fast New Game route.

Each variant runs --rounds times, alternated (ABC, CBA, ABC...), headless, uncapped and silent, in a fresh cwd with
its own AOM_DATA_ROOT (no card, so the first-start screen takes the 650/700 crosses), AOM_FRAME_TIMING on, and the
pad script and frame cap of a fast New Game. AOM_CHARACTER_CACHE=0: in a fresh data root the character
cache would build Mono's folder during the run, and the New Game popup its row opens would take the 1920 cross. With
--slots, a run holds one run slot (an owner_ file in an empty slot folder) only while the game runs. Before each run the script records the other build/game processes and the CPU load.

  python tools/measure_hook_cost.py --out DIR --rounds 3 \
      --variant off build_hooks_off/RelWithDebInfo/awakening_of_mono.exe \
      --variant on build_fast/RelWithDebInfo/awakening_of_mono.exe \
      --variant on_hot build_fast/RelWithDebInfo/awakening_of_mono.exe MODS_DIR MOD_ID
  python tools/measure_hook_cost.py --summarize DIR

The off exe is a build with -DAOM_MOD_HOOKS=OFF. MODS_DIR is copied into the run's data root as mods/ and AOM_MODS_ENABLED=MOD_ID. Exit 0 when every run exited 0
with no CRASH and reached stage 999, 1 otherwise, 2 when nothing was measured.
"""
import argparse
import csv
import json
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
import run_mod_probes  # noqa: E402

PAD = "650:cross,700:cross,1920:cross,2250:start"
FRAMES = 3600
SEGMENTS = {"title_op1": (200, 1919), "new_game": (1920, FRAMES - 1), "all": (200, FRAMES - 1)}
BUSY = ("cl.exe", "link.exe", "msbuild.exe", "awakening_of_mono.exe", "ninja.exe")
NO_WINDOW = 0x08000000 if os.name == "nt" else 0


def take_slot(slots, tag):
    if not slots:
        return None
    while True:
        for s in slots:
            try:
                if not os.listdir(s):
                    p = os.path.join(s, "owner_" + tag)
                    with open(p, "w") as f:
                        f.write(str(os.getpid()))
                    if os.listdir(s) == ["owner_" + tag]:
                        return p
                    os.remove(p)
            except OSError:
                pass
        time.sleep(20)


def machine_state(own_pids):
    state = {"busy": [], "cpu_load": None, "free_gb": None}
    if os.name != "nt":
        return state
    out = subprocess.run(["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True,
                         creationflags=NO_WINDOW).stdout
    for row in csv.reader(out.splitlines()):
        if len(row) >= 2 and row[0].lower() in BUSY and int(row[1]) not in own_pids:
            state["busy"].append(row[0] + ":" + row[1])
    ps = ("$c=(Get-CimInstance Win32_Processor | Measure-Object -Property LoadPercentage -Average).Average;"
          "$m=(Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory/1MB; \"$c $m\"")
    r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ps], capture_output=True,
                       text=True, creationflags=NO_WINDOW).stdout.split()
    if len(r) == 2:
        state["cpu_load"], state["free_gb"] = float(r[0].replace(",", ".")), float(r[1].replace(",", "."))
    return state


def pct(values, q):
    v = sorted(values)
    if not v:
        return float("nan")
    k = (len(v) - 1) * q
    lo = int(k)
    hi = min(lo + 1, len(v) - 1)
    return v[lo] + (v[hi] - v[lo]) * (k - lo)


def summarize_csv(path):
    rows = []
    with open(path, newline="") as f:
        lines = [ln for ln in f if not ln.startswith("#")]
    for r in csv.DictReader(lines):
        rows.append(r)
    out = {"rows": len(rows)}
    if not rows:
        return out
    last = rows[-1]
    out["loop_s"] = (float(last["t_ms"]) + float(last["frame_ms"])) / 1000.0
    for seg, (a, b) in SEGMENTS.items():
        tick = [float(r["tick_ms"]) for r in rows if a <= int(r["frame"]) <= b]
        frame = [float(r["frame_ms"]) for r in rows if a <= int(r["frame"]) <= b]
        if tick:
            out[seg] = {"n": len(tick), "tick_mean": sum(tick) / len(tick), "tick_p95": pct(tick, 0.95),
                        "tick_median": pct(tick, 0.5), "frame_mean": sum(frame) / len(frame),
                        "frame_p95": pct(frame, 0.95)}
    return out


def run_one(variant, rnd, args, out_dir):
    label, exe = variant[0], os.path.abspath(variant[1])
    run = os.path.join(out_dir, "%s_r%d" % (label, rnd))
    if os.path.isdir(run):
        shutil.rmtree(run)
    data = os.path.join(run, "data")
    os.makedirs(data)
    env = dict(os.environ)
    env.update({"AOM_HEADLESS": "1", "AOM_NO_FPS_CAP": "1", "AOM_MUTE": "1", "SDL_AUDIODRIVER": "disk",
                "AOM_DISC_DIR": args.disc, "AOM_PAD_SCRIPT": PAD, "AOM_DATA_ROOT": data,
                "AOM_FRAME_TIMING": os.path.join(run, "ft.csv"), "AOM_CHARACTER_CACHE": "0"})
    env.pop("AOM_MODS_ENABLED", None)
    if len(variant) == 4:
        shutil.copytree(os.path.abspath(variant[2]), os.path.join(data, "mods"))
        env["AOM_MODS_ENABLED"] = variant[3]
    waited = time.perf_counter()
    while True:
        state = machine_state({os.getpid()})
        loud = [b for b in state["busy"] if not b.lower().startswith("msbuild")]
        if not loud or time.perf_counter() - waited > args.wait_quiet:
            break
        time.sleep(30)
    state["waited_s"] = round(time.perf_counter() - waited)
    slot = take_slot(args.slots, args.tag)
    try:
        t0 = time.perf_counter()
        with open(os.path.join(run, "game.log"), "w") as log:
            p = subprocess.Popen([exe, "--cutscene-fast", "--exit-frames", str(FRAMES)], cwd=run, env=env,
                                 stdout=log, stderr=subprocess.STDOUT, creationflags=NO_WINDOW)
            try:
                rc = p.wait(timeout=900)
            except subprocess.TimeoutExpired:
                p.kill()
                rc = p.wait()
        wall = time.perf_counter() - t0
    finally:
        if slot:
            os.remove(slot)
    for junk in ("sdlaudio.raw",):
        jp = os.path.join(run, junk)
        if os.path.exists(jp):
            os.remove(jp)
    with open(os.path.join(run, "game.log"), errors="replace") as f:
        text = f.read()
    res = {"label": label, "round": rnd, "exe": exe, "exe_bytes": os.path.getsize(exe), "rc": rc, "wall_s": wall,
           "crash": text.count("CRASH"), "stage999": "[initstage] stage=999 " in text,
           "title": "titlemenu fiber DISPATCHED" in text, "before": state,
           "mod_lines": [ln for ln in text.splitlines() if "hot_observe" in ln][-3:]}
    ft = os.path.join(run, "ft.csv")
    if os.path.exists(ft):
        res.update(summarize_csv(ft))
        if "loop_s" in res:
            res["startup_exit_s"] = wall - res["loop_s"]
    with open(os.path.join(run, "result.json"), "w") as f:
        json.dump(res, f, indent=1)
    return res


def report(results):
    by = {}
    for r in results:
        by.setdefault(r["label"], []).append(r)
    ok = bool(results)
    for label, rs in by.items():
        print("== %s  exe %d bytes" % (label, rs[0]["exe_bytes"]))
        for r in sorted(rs, key=lambda x: x["round"]):
            good = r["rc"] == 0 and r["crash"] == 0 and r["stage999"] and "all" in r
            ok = ok and good
            line = "  r%d rc=%d crash=%d s999=%d wall=%.1fs startup+exit=%.2fs busy=%s cpu=%s waited=%ss" % (
                r["round"], r["rc"], r["crash"], r["stage999"], r["wall_s"], r.get("startup_exit_s", float("nan")),
                ",".join(r["before"]["busy"]) or "-", r["before"]["cpu_load"], r["before"].get("waited_s"))
            print(line)
            for seg in SEGMENTS:
                if seg in r:
                    s = r[seg]
                    print("     %-9s n=%4d tick mean %.3f p95 %.3f median %.3f | frame mean %.3f p95 %.3f" % (
                        seg, s["n"], s["tick_mean"], s["tick_p95"], s["tick_median"], s["frame_mean"],
                        s["frame_p95"]))
            for ln in r["mod_lines"]:
                print("     " + ln.strip())
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--variant", nargs="+", action="append", default=[],
                    help="LABEL EXE [MODS_DIR MOD_ID]")
    ap.add_argument("--rounds", type=int, default=3)
    ap.add_argument("--first-round", type=int, default=1, help="number the rounds from here (to add rounds to --out)")
    ap.add_argument("--out")
    ap.add_argument("--summarize", metavar="DIR")
    ap.add_argument("--disc", default=local_paths.disc_dir())
    ap.add_argument("--slots", nargs="+", default=run_mod_probes.default_slots(),
                    help="run slot folders, one of which each run holds (default as tools/run_mod_probes.py; none: no waiting)")
    ap.add_argument("--wait-quiet", type=float, default=1800,
                    help="seconds to wait before a run for other compiles (cl, link) and games to end; idle MSBuild "
                         "nodes do not count. The run then goes ahead and its result records what was running")
    ap.add_argument("--tag", default="hookcost_%d" % os.getpid())
    args = ap.parse_args()
    if args.summarize:
        results = []
        if not os.path.isdir(args.summarize):
            print("UNMEASURED: no such directory: " + args.summarize)
            sys.exit(2)
        for d in sorted(os.listdir(args.summarize)):
            p = os.path.join(args.summarize, d, "result.json")
            if os.path.exists(p):
                with open(p) as f:
                    results.append(json.load(f))
        sys.exit(0 if report(results) else (2 if not results else 1))
    if not args.out or not args.variant:
        ap.error("--out and at least one --variant, or --summarize")
    for v in args.variant:
        if len(v) not in (2, 4) or not os.path.isfile(v[1]):
            ap.error("bad --variant %r" % v)
    os.makedirs(args.out, exist_ok=True)
    results = []
    for rnd in range(args.first_round, args.first_round + args.rounds):
        order = args.variant if rnd % 2 else list(reversed(args.variant))
        for v in order:
            r = run_one(v, rnd, args, args.out)
            results.append(r)
            print("%s r%d rc=%d tick mean %.3f" % (r["label"], rnd, r["rc"], r.get("all", {}).get("tick_mean", -1)),
                  flush=True)
    sys.exit(0 if report(results) else 1)


if __name__ == "__main__":
    main()
