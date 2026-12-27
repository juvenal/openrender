#!/usr/bin/env python3
"""bench.py: the benchmark of spec 044 (tasks.md T010; SC-008, research R16 item 7). Standard library only; it calls no git and takes
no lock itself: run it under `~/.claude/bin/cpujob <label> python3 -I bench.py ...` on an idle machine.

Compiles bench/array_loop.sl2 with each build's own `oshader` (.rslo, and .slo with --jit), renders bench/array_loop.rib with that
build's `orender -t:1` once per run in the order A B A B ... (repeat runs of each), and records the wall time of each run, the median
and the spread (max - min) / median, for each build and each format.

  --a DIR --b DIR      the two build directories (the same directory twice measures the machine's own spread: T014)
  --repeat N           runs of each build per format (default 5)
  --warmup N           untimed runs of each build per format before the timed ones (default 0)
  --formats rslo,slo   default both; slo is skipped (and said so) when the build's oshader cannot --jit
  --out FILE           a JSON record
  --compile-time       instead: time `oshader` over every .sl of shaders/ and tests/shaders/probes/ in --a, --repeat runs, per format
"""
import argparse
import glob
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
BENCH = os.path.join(HERE, "bench")


def build_path(d):
    return os.path.abspath(os.path.join(ROOT, d))


def compile_shader(build, src, out, jit):
    cmd = [os.path.join(build, "src", "oshader", "oshader")] + (["--jit"] if jit else []) + ["-o", out, src]
    p = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return p.returncode, p.stdout


def render_env(build, shaderdir):
    disp = [os.path.join(build, "src", "display", d) for d in ("file", "rgbe", "framebuffer", "openexr")]
    env = dict(os.environ)
    env.update({
        "SHADERS": ":".join([shaderdir, os.path.join(build, "shaders")]),
        "ORENDERHOME": os.path.join(build, "tests", "visual", "_home"),
        "DISPLAYS": ":".join(d for d in disp if os.path.isdir(d)),
        "GEOMETRIES": os.path.join(ROOT, "geometry"),
    })
    return env


def run_once(build, shaderdir, workdir, fmt):
    rib = os.path.join(workdir, "array_loop.rib")
    with open(os.path.join(BENCH, "array_loop.rib")) as f:
        text = f.read()
    text = 'Option "shaderformat" "default"["%s"]\n' % fmt + text
    with open(rib, "w") as f:
        f.write(text)
    t0 = time.perf_counter()
    p = subprocess.run([os.path.join(build, "src", "orender", "orender"), "-t:1", "array_loop.rib"], cwd=workdir,
                       env=render_env(build, shaderdir), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
    dt = time.perf_counter() - t0
    if p.returncode != 0:
        raise SystemExit("orender exit %d (%s, %s)" % (p.returncode, build, fmt))
    return dt


def summarise(times):
    med = statistics.median(times)
    return {"times": [round(t, 3) for t in times], "median": round(med, 3),
            "spread": round((max(times) - min(times)) / med, 4)}


def bench(args):
    a, b = build_path(args.a), build_path(args.b)
    out = {"load_average": os.getloadavg(), "repeat": args.repeat, "a": args.a, "b": args.b, "formats": {}}
    scratch = tempfile.mkdtemp(prefix="044-bench-")
    try:
        shaders = {}
        for name, build in (("a", a), ("b", b)):
            for fmt in args.formats.split(","):
                d = os.path.join(scratch, "sh-%s-%s" % (name, fmt))
                os.makedirs(d)
                rc, text = compile_shader(build, os.path.join(BENCH, "array_loop.sl2"), os.path.join(d, "array_loop.%s" % fmt), fmt == "slo")
                if rc != 0:
                    print("skipping %s for %s: oshader exit %d: %s" % (fmt, args.a if name == "a" else args.b, rc, text.strip()[:200]))
                    shaders[(name, fmt)] = None
                else:
                    shaders[(name, fmt)] = d
        for fmt in args.formats.split(","):
            if shaders[("a", fmt)] is None or shaders[("b", fmt)] is None:
                continue
            times = {"a": [], "b": []}
            for _ in range(args.warmup):  # untimed runs of both builds first: the first render after a build or a pause is slow (disk cache), see validation.md T170
                for name, build in (("a", a), ("b", b)):
                    w = tempfile.mkdtemp(prefix="warm-", dir=scratch)
                    run_once(build, shaders[(name, fmt)], w, fmt)
                    shutil.rmtree(w, ignore_errors=True)
            for _ in range(args.repeat):
                for name, build in (("a", a), ("b", b)):
                    w = tempfile.mkdtemp(prefix="run-", dir=scratch)
                    times[name].append(run_once(build, shaders[(name, fmt)], w, fmt))
                    shutil.rmtree(w, ignore_errors=True)
            out["formats"][fmt] = {"a": summarise(times["a"]), "b": summarise(times["b"])}
            print("%s: A median %.3f s spread %.1f%%, B median %.3f s spread %.1f%%" % (
                fmt, out["formats"][fmt]["a"]["median"], 100 * out["formats"][fmt]["a"]["spread"],
                out["formats"][fmt]["b"]["median"], 100 * out["formats"][fmt]["b"]["spread"]))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    return out


def compile_time(args):
    build = build_path(args.a)
    srcs = sorted(glob.glob(os.path.join(ROOT, "shaders", "*.sl")) + glob.glob(os.path.join(ROOT, "tests", "shaders", "probes", "*.sl")))
    inc = os.path.join(ROOT, "shaders", "includes")
    out = {"load_average": os.getloadavg(), "build": args.a, "shaders": len(srcs), "formats": {}}
    scratch = tempfile.mkdtemp(prefix="044-compile-")
    try:
        for fmt in ("rslo", "slo"):
            runs = []
            for _ in range(args.repeat):
                t0 = time.perf_counter()
                for src in srcs:
                    cmd = [os.path.join(build, "src", "oshader", "oshader")] + (["--jit"] if fmt == "slo" else []) + [
                        "-I", inc, "-o", os.path.join(scratch, "x." + fmt), src]
                    p = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    if p.returncode != 0:
                        raise SystemExit("oshader failed on %s (%s)" % (src, fmt))
                runs.append(time.perf_counter() - t0)
            out["formats"][fmt] = summarise(runs)
            print("compile %s: %d shaders, median %.3f s, spread %.1f%%" % (fmt, len(srcs), out["formats"][fmt]["median"], 100 * out["formats"][fmt]["spread"]))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--a", required=True)
    ap.add_argument("--b")
    ap.add_argument("--repeat", type=int, default=5)
    ap.add_argument("--formats", default="rslo,slo")
    ap.add_argument("--warmup", type=int, default=0, help="untimed runs of each build before the timed ones (default 0: the records of T014 and T170 have none)")
    ap.add_argument("--out")
    ap.add_argument("--compile-time", action="store_true")
    args = ap.parse_args()
    if args.compile_time:
        rec = compile_time(args)
    else:
        if not args.b:
            ap.error("--b is required")
        rec = bench(args)
    if args.out:
        with open(args.out, "w") as f:
            json.dump(rec, f, indent=1, sort_keys=True)
            f.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
