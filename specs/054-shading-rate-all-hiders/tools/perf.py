#!/usr/bin/env python3
"""perf.py: the performance baseline of spec 054 (tasks.md T010/T011, research R14). Standard library only, no git.

Renders each scene three times through the oracle's environment under `/usr/bin/time -l` (macOS) or `-v` (Linux), prints
the minimum of three of wall time, user time and peak resident size, and the machine load. One render at a time;
every render uses `-t:1` (the oracle's choice) so the figures do not depend on the other jobs' load; `--threads N`
overrides it.

  python3 -I tools/perf.py --out perf-baseline.md [--scenes a.rib b.rib ...] [--repeat 3] [--threads 1]
Default scenes: examples/rib/tests/cell-perf-*.rib and the reyes motion scenes the flip will slow
(examples/rib/motion-{1,2,3}-reyes.rib and the open-shutter reyes scenes of shutter-scenes.md).
"""

import argparse
import glob
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("oracle", os.path.join(HERE, "oracle.py"))
oracle = importlib.util.module_from_spec(spec)
spec.loader.exec_module(oracle)
ROOT = oracle.ROOT


def default_scenes():
    scenes = sorted(os.path.relpath(p, ROOT) for p in glob.glob(os.path.join(ROOT, "examples/rib/tests/cell-perf-*.rib")))
    md = os.path.join(oracle.SPEC, "shutter-scenes.md")
    extra = []
    if os.path.exists(md):
        for line in open(md):
            m = re.match(r"\| (\S+\.rib) \| reyes \|", line)
            if m:
                extra.append(m.group(1))
    return scenes + sorted(set(extra))


def one_run(scene, threads, cells=False):
    scratch = tempfile.mkdtemp(prefix="054-perf-")
    try:
        src = os.path.join(ROOT, scene)
        sdir = os.path.dirname(src)
        for entry in os.listdir(sdir):
            if entry != os.path.basename(src):
                os.symlink(os.path.join(sdir, entry), os.path.join(scratch, entry))
        rib = os.path.join(scratch, "perf-" + os.path.basename(src))
        shutil.copyfile(src, rib)
        if cells:
            text = open(rib).read()
            open(rib, "w").write(text.replace("WorldBegin\n", 'Option "shadingrate" "string camerahits" ["cells"]\nWorldBegin\n', 1))
        if sys.platform == "darwin":
            timer = ["/usr/bin/time", "-l"]
        else:
            timer = ["/usr/bin/time", "-v"]
        p = subprocess.run(timer + [os.path.join(oracle.BUILD, "src", "orender", "orender"), "-t:%d" % threads, os.path.basename(rib)],
                           cwd=scratch, env=oracle.env_for_render(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                           stderr=subprocess.PIPE, text=True, errors="replace")
        err = p.stderr
        if sys.platform == "darwin":
            wall = float(re.search(r"([\d.]+)\s+real", err).group(1))
            user = float(re.search(r"([\d.]+)\s+user", err).group(1))
            rss = int(re.search(r"(\d+)\s+maximum resident set size", err).group(1)) / (1024 * 1024)
        else:
            parts = re.search(r"Elapsed \(wall clock\) time.*: ([\d:.]+)", err).group(1).split(":")
            wall = 0.0
            for part in parts:
                wall = wall * 60 + float(part)
            user = float(re.search(r"User time \(seconds\): ([\d.]+)", err).group(1))
            rss = int(re.search(r"Maximum resident set size \(kbytes\): (\d+)", err).group(1)) / 1024
        return wall, user, rss, p.returncode
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def reyes_motion(args):
    lst = os.path.join(oracle.SPEC, "oracle", "nonstatic-scenes.txt")
    scenes = []
    for line in open(lst):
        line = line.split("#", 1)[0].split()
        if line and os.path.exists(os.path.join(ROOT, line[0])):
            scenes.append(line[0])
    rows = []
    for sc in scenes:
        res = {}
        for cells in (False, True):
            runs = [one_run(sc, args.threads, cells) for _ in range(args.repeat)]
            res[cells] = (min(r[0] for r in runs), min(r[1] for r in runs), min(r[2] for r in runs), max(r[3] for r in runs))
        h, c = res[False], res[True]
        ratio = c[1] / h[1] if h[1] > 0 else float("nan")
        rows.append((sc, h, c, ratio, os.getloadavg()[0]))
        print("%-70s hits %7.2f s %6.1f MB   cells %7.2f s %6.1f MB   ratio %5.2f  exit %d/%d  load %.1f" % (sc, h[1], h[2], c[1], c[2], ratio, h[3], c[3], os.getloadavg()[0]), flush=True)
    with open(args.out, "w") as f:
        f.write("# REYES motion cost, hits against cells (T105)\n\nPlatform %s. Each figure is the minimum of %d renders, `orender -t:%d`, one render at a time; ratio = user time with cells over user time with hits.\n\n" %
                (oracle.PLATFORM, args.repeat, args.threads))
        f.write("| scene | hits user s | hits peak MB | cells user s | cells peak MB | ratio | exit hits/cells | load |\n|---|---|---|---|---|---|---|---|\n")
        for sc, h, c, ratio, l in rows:
            f.write("| %s | %.2f | %.1f | %.2f | %.1f | %.2f | %d/%d | %.1f |\n" % (sc, h[1], h[2], c[1], c[2], ratio, h[3], c[3], l))
    print("wrote", args.out)
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--scenes", nargs="*")
    ap.add_argument("--repeat", type=int, default=3)
    ap.add_argument("--threads", type=int, default=1)
    ap.add_argument("--set", choices=["reyes-motion"], help="reyes-motion: every reyes scene of oracle/nonstatic-scenes.txt (the open-shutter reyes frames that are not static for shading) with hits and with cells, "
                    "the ratio of the two (spec 054 Phase 5, T105)")
    ap.add_argument("--cells", action="store_true", help="render each scene with Option \"shadingrate\" \"camerahits\" \"cells\" added before WorldBegin (spec 054 Phase 4)")
    args = ap.parse_args()
    if args.set == "reyes-motion":
        return reyes_motion(args)
    scenes = args.scenes or default_scenes()
    rows = []
    for s in scenes:
        runs = [one_run(s, args.threads, args.cells) for _ in range(args.repeat)]
        wall = min(r[0] for r in runs)
        user = min(r[1] for r in runs)
        rss = min(r[2] for r in runs)
        rc = max(r[3] for r in runs)
        load = os.getloadavg()[0]
        rows.append((s, wall, user, rss, rc, load))
        print("%-70s wall %8.2f s  user %8.2f s  rss %8.1f MB  exit %d  load %.1f" % (s, wall, user, rss, rc, load), flush=True)
    with open(args.out, "w") as f:
        f.write("# Performance baseline (T011)\n\n")
        f.write("Platform %s. Each figure is the minimum of %d renders, `orender -t:%d`, one render at a time; the load average is at the end of a scene's runs.\n\n" %
                (oracle.PLATFORM, args.repeat, args.threads))
        f.write("| scene | wall s | user s | peak RSS MB | exit | load |\n|---|---|---|---|---|---|\n")
        for s, w, u, r, rc, l in rows:
            f.write("| %s | %.2f | %.2f | %.1f | %d | %.1f |\n" % (s, w, u, r, rc, l))
    print("wrote", args.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
