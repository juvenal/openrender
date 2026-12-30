#!/usr/bin/env python3
"""timing.py: the timing harness of spec 064 (tasks.md T008, contracts/tests.md "The timing gate"), copied from spec 063's (T017) and retargeted.

Times `orender -t:1` and `orender -t:4` on the fourteen timing scenes (spec 063's nine, the deep-shadow scene, the continuous-filter scenes on reyes and raytrace and the composited-AOV scenes on reyes and raytrace), wall clock, one render at a time, each in a scratch directory
of its scene (the oracle's staging, so the environment is the oracle's). Run it as `python3 -I` under `cpujob`, alone on an idle
machine; it uses the standard library only and calls no git.

  timing.py --spread BUILD --repeat 3 --out FILE
        the starting tree alone (B-8): REPEAT runs per scene and thread count, then the median and the spread (max - min)
  timing.py BASE_BUILD NEW_BUILD --repeat 3 --out FILE [--against SPREAD_FILE]
        the gate: the two builds run ALTERNATELY (A B A B A B) per scene and thread count, in one session; the report gives each
        build's median and spread, and whether NEW's median lies inside the range of the three base runs (this session's, and the
        recorded B-8 range of --against when it is given)
  --threads 1,4         thread counts (default both)
  --only NAME ...       a subset of the scenes by name (a long scene can be run on its own, within the 2700 s cpujob limit)
  --out FILE            JSON; the entries of the scenes run replace those of the same scenes already in FILE
  --list                the scenes and their paths; renders nothing
  --dry-run             the argv of every run, in order; renders nothing
  --timeout S           per render (default 1800)
  --rss                 also record each run's peak resident set (macOS `/usr/bin/time -l`, Linux `/usr/bin/time -v`) for the scenes of RSS_SCENES
                        (the deep-shadow scene): the buffered deep tile's cost (Phase 5)

Every run records its wall time (seconds, perf_counter), its exit status, the 1-minute load average and the CPU idle percentage (a 3 s `top` sample, macOS) at its start (a run on a busy
machine is not a measurement: read the loads). A run that does not exit 0 is reported and left out of the median.
"""

import argparse
import importlib.util
import json
import os
import shutil
import statistics
import subprocess
import sys
import time

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(TOOLS)))
ORACLE_PY = os.path.join(ROOT, "tools", "oracle.py")  # the shared oracle: the staging and the environment of a render are its own
PLATFORM = "macos" if sys.platform == "darwin" else "linux"

# the scene list of contracts/tests.md; the photon scene is copied from spec 063 (it was written by that spec's gen_scenes.py --timing-photons 3000000) outside the oracle's globs
SCENES = [
    ("csg-sphere-cube-difference-reyes-1600", "examples/rib/tests/csg-sphere-cube-difference-reyes-1600.rib"),
    ("camera-motion-huge-reyes", "examples/rib/tests/camera-motion-huge-reyes.rib"),
    ("motion-3-reyes", "examples/rib/tests/motion-3-reyes.rib"),
    ("csg-sphere-cube-difference-zbuffer-1600", "examples/rib/tests/csg-sphere-cube-difference-zbuffer-1600.rib"),
    ("csg-open-quadric-caps-zbuffer", "examples/rib/tests/csg-open-quadric-caps-zbuffer.rib"),
    ("teapot-motion-raytrace", "examples/rib/tests/teapot-motion-raytrace.rib"),
    ("csg-sphere-cube-difference-raytrace-1600", "examples/rib/tests/csg-sphere-cube-difference-raytrace-1600.rib"),
    ("cell-perf-displaced-raytrace", "examples/rib/tests/cell-perf-displaced-raytrace.rib"),
    ("timing-photon", "specs/064-hider-host-interface/tools/timing/timing-photon.rib"),
    # spec 064: the scenes of the host, film layout, filter and deep-tile phases (gen_scenes.py writes them; --timing-scale sizes them)
    ("timing-deep", "specs/064-hider-host-interface/tools/timing/timing-deep.rib"),
    ("timing-filter-reyes", "specs/064-hider-host-interface/tools/timing/timing-filter-reyes.rib"),
    ("timing-filter-raytrace", "specs/064-hider-host-interface/tools/timing/timing-filter-raytrace.rib"),
    ("timing-aov-reyes", "specs/064-hider-host-interface/tools/timing/timing-aov-reyes.rib"),
    ("timing-aov-raytrace", "specs/064-hider-host-interface/tools/timing/timing-aov-raytrace.rib"),
]
RSS_SCENES = {"timing-deep"}


def load_oracle():
    spec = importlib.util.spec_from_file_location("oracle_shared", ORACLE_PY)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def build_dir(arg):
    return arg if os.path.isabs(arg) else os.path.join(ROOT, arg)


def cpu_idle():
    """The CPU idle percentage over a 3 s `top` sample (macOS), or None where top does not print one. Taken before the timer starts."""
    try:
        out = subprocess.run(["top", "-l", "2", "-n", "0", "-s", "3"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                             timeout=30).stdout.decode("utf-8", "replace")
    except (OSError, subprocess.TimeoutExpired):
        return None
    last = [l for l in out.splitlines() if l.startswith("CPU usage")]
    if not last:
        return None
    try:
        return float(last[-1].split(",")[-1].split("%")[0])
    except ValueError:
        return None


GATE = {"min_idle": None, "lock_label": None, "max_wait": 1800}


def lock_ok():
    """True when `cpujob --status` shows no holder, or the holder is this job (the harness runs under cpujob itself)."""
    try:
        out = subprocess.run([os.path.expanduser("~/.claude/bin/cpujob"), "--status"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                             timeout=30).stdout.decode("utf-8", "replace").strip().splitlines()
    except (OSError, subprocess.TimeoutExpired):
        return False
    line = out[-1] if out else ""
    return line == "free" or (GATE["lock_label"] is not None and line.startswith("busy: %s " % GATE["lock_label"]))


def wait_gate():
    """The idle gate (--min-idle): returns the idle percentage of the 3 s sample that passed, taken immediately before the run; waits (re-sampling)
    until the sample shows at least --min-idle percent idle and the lock is free (or this job's); gives up after --max-wait seconds."""
    start = time.time()
    while True:
        idle = cpu_idle()
        if idle is not None and idle >= GATE["min_idle"] and lock_ok():
            return idle
        if time.time() - start > GATE["max_wait"]:
            sys.exit("timing.py: the machine was not idle (>= %s%%) for %d s: stopping instead of timing a loaded machine" % (GATE["min_idle"], GATE["max_wait"]))
        time.sleep(3)


def peak_rss_bytes(stderr_text):
    """The peak resident set of a `/usr/bin/time -l` (macOS, bytes) or `-v` (Linux, kilobytes) report, or None."""
    for line in stderr_text.splitlines():
        t = line.strip()
        if t.endswith("maximum resident set size"):
            try:
                return int(t.split()[0])
            except ValueError:
                return None
        if t.startswith("Maximum resident set size"):
            try:
                return int(t.split(":")[1]) * 1024
            except (ValueError, IndexError):
                return None
    return None


def one_run(oracle, build, scene, threads, timeout, rss=False):
    """One timed render; returns {seconds, status, load, idle}: the 1-minute load average and the CPU idle percentage (3 s sample) at its start."""
    oracle.BUILD = build
    scratch, rib = oracle.stage_scratch(scene)
    try:
        idle = wait_gate() if GATE["min_idle"] is not None else cpu_idle()
        load = os.getloadavg()[0]
        t0 = time.perf_counter()
        try:
            argv = [oracle.orender_path(), "-t:%d" % threads, rib]
            if rss:
                argv = ["/usr/bin/time", "-l" if sys.platform == "darwin" else "-v"] + argv
            p = subprocess.run(argv, cwd=scratch, env=oracle.env_for_render(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.PIPE if rss else subprocess.DEVNULL, timeout=timeout)
            status = "exit %d" % p.returncode
            peak = peak_rss_bytes(p.stderr.decode("utf-8", "replace")) if rss else None
        except subprocess.TimeoutExpired:
            status = "timeout"
            peak = None
        seconds = time.perf_counter() - t0
        res = {"seconds": round(seconds, 3), "status": status, "load": round(load, 2), "idle": idle}
        if rss:
            res["peak_rss_bytes"] = peak
        if GATE["min_idle"] is not None:
            res["idle_after"] = cpu_idle()  # a 3 s sample right after the run: recorded, not gated
        return res
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def stats(runs):
    ok = [r["seconds"] for r in runs if r["status"] == "exit 0"]
    if not ok:
        return {"runs": runs, "median": None, "min": None, "max": None, "spread": None}
    out = {"runs": runs, "median": round(statistics.median(ok), 3), "min": min(ok), "max": max(ok), "spread": round(max(ok) - min(ok), 3)}
    rss = [r["peak_rss_bytes"] for r in runs if r.get("peak_rss_bytes")]
    if rss:
        out["peak_rss_bytes_max"] = max(rss)
    return out


def verdict(median, lo, hi):
    if median is None or lo is None:
        return "no result"
    if median > hi:
        return "SLOWER than the base range"
    if median < lo:
        return "faster than the base range"
    return "within the base range"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("builds", nargs="*", help="BASE_BUILD NEW_BUILD (the gate); with --spread, none")
    ap.add_argument("--spread", metavar="BUILD", help="the starting tree alone (B-8)")
    ap.add_argument("--repeat", type=int, default=3)
    ap.add_argument("--threads", default="1,4")
    ap.add_argument("--only", nargs="+", metavar="NAME")
    ap.add_argument("--out", metavar="FILE")
    ap.add_argument("--against", metavar="SPREAD_FILE", help="a --spread record: the gate also compares NEW with its range")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--timeout", type=int, default=1800)
    ap.add_argument("--rss", action="store_true", help="record each run's peak resident set for the scenes of RSS_SCENES (the deep-shadow scene)")
    ap.add_argument("--min-idle", type=float, default=None, metavar="PCT",
                    help="the idle gate: before every run wait for a 3 s CPU sample of at least PCT percent idle and a free cpujob lock; a run is taken only after such a sample (its idle figure is the sample before it; a sample after it is recorded as idle_after, not gated)")
    ap.add_argument("--lock-label", default=None, help="the label of the cpujob this harness runs under (its own holding of the lock does not count as busy)")
    ap.add_argument("--max-wait", type=int, default=1800, help="with --min-idle: stop after this many seconds without an idle sample (default 1800)")
    args = ap.parse_args()
    GATE.update(min_idle=args.min_idle, lock_label=args.lock_label, max_wait=args.max_wait)

    if args.list:
        for name, path in SCENES:
            print("%-42s %s%s" % (name, path, "" if os.path.exists(os.path.join(ROOT, path)) else "   (MISSING: run gen_scenes.py)"))
        return 0
    if args.spread and args.builds or (not args.spread and len(args.builds) != 2):
        ap.error("give --spread BUILD, or BASE_BUILD and NEW_BUILD")
    if args.repeat < 1:
        ap.error("--repeat must be at least 1")
    threads = [int(t) for t in args.threads.split(",")]
    scenes = [s for s in SCENES if not args.only or s[0] in args.only]
    unknown = set(args.only or []) - {n for n, _ in SCENES}
    if unknown:
        ap.error("unknown scene(s): %s" % ", ".join(sorted(unknown)))
    for name, path in scenes:
        if not os.path.exists(os.path.join(ROOT, path)):
            ap.error("%s does not exist (run specs/064-hider-host-interface/tools/gen_scenes.py)" % path)

    if args.spread:
        builds = [("base", build_dir(args.spread))]
    else:
        builds = [("base", build_dir(args.builds[0])), ("new", build_dir(args.builds[1]))]
    oracle = load_oracle()
    for label, b in builds:
        oracle.BUILD = b
        if not os.path.exists(oracle.orender_path()) and not args.dry_run:
            ap.error("%s is not built (%s)" % (label, oracle.orender_path()))

    if args.dry_run:
        for name, path in scenes:
            for t in threads:
                for r in range(args.repeat):
                    for label, b in builds:
                        oracle.BUILD = b
                        print("%s -t:%d   scene %s   run %d of %d   build %s" % (oracle.orender_path(), t, path, r + 1, args.repeat, label))
        return 0

    against = None
    if args.against:
        with open(args.against) as f:
            against = json.load(f)

    out = {"platform": PLATFORM, "repeat": args.repeat, "builds": {l: b for l, b in builds}, "scenes": {}}
    if args.out and os.path.exists(args.out):
        with open(args.out) as f:
            out = json.load(f)
        out["builds"] = {l: b for l, b in builds}
        out["repeat"] = args.repeat
    bad = 0
    for name, path in scenes:
        entry = {}
        for t in threads:
            runs = {label: [] for label, _ in builds}
            for r in range(args.repeat):
                for label, b in builds:  # alternately: base, new, base, new, ...
                    res = one_run(oracle, b, path, t, args.timeout, rss=args.rss and name in RSS_SCENES)
                    tries = 1
                    res["tries"] = tries
                    runs[label].append(res)
                    rss_text = "" if res.get("peak_rss_bytes") is None else "  peak RSS %.1f MB" % (res["peak_rss_bytes"] / 1048576.0)
                    print("  %-42s -t:%d %-4s run %d: %8.3f s  %s  load %.2f  idle %s%% (after %s%%, tries %d)%s" % (name, t, label, r + 1, res["seconds"], res["status"], res["load"], res["idle"], res.get("idle_after"), res["tries"], rss_text), flush=True)
                    if res["status"] != "exit 0":
                        bad += 1
            entry["t%d" % t] = {label: stats(runs[label]) for label, _ in builds}
        out["scenes"][name] = entry
        if args.out:
            os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
            with open(args.out, "w") as f:  # written after every scene: a job killed at the time limit keeps what it finished
                json.dump(out, f, indent=1, sort_keys=True)
                f.write("\n")

    print()
    print("%-42s %-4s %-5s %9s %9s %9s" % ("scene", "thr", "build", "median", "min", "spread") + ("   verdict" if not args.spread else ""))
    slower = 0
    for name, _ in scenes:
        for t in threads:
            cell = out["scenes"][name]["t%d" % t]
            for label, _b in builds:
                c = cell[label]
                line = "%-42s -t:%-1d %-5s %9s %9s %9s" % (name, t, label, c["median"], c["min"], c["spread"])
                if label == "new":
                    v = verdict(c["median"], cell["base"]["min"], cell["base"]["max"])
                    line += "   vs this session's base: %s" % v
                    if against and name in against["scenes"] and ("t%d" % t) in against["scenes"][name]:
                        rec = against["scenes"][name]["t%d" % t].get("base") or {}
                        v2 = verdict(c["median"], rec.get("min"), rec.get("max"))
                        line += "; vs the recorded B-8 range [%s, %s]: %s" % (rec.get("min"), rec.get("max"), v2)
                        if v2.startswith("SLOWER"):
                            slower += 1
                    if v.startswith("SLOWER"):
                        slower += 1
                print(line)
    if bad:
        print("%d run(s) did not exit 0" % bad)
    return 1 if (bad or slower) else 0


if __name__ == "__main__":
    sys.exit(main())
