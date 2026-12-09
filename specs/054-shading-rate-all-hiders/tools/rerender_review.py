#!/usr/bin/env python3
"""rerender_review.py: the before/after review of the line-up's re-render rows (spec 054, the T127 decision 4). Writes nothing under
examples/ or tests/: the references stay as they are until the maintainer approves each row.

For every scene of `lineup.md` whose proposed action is `re-render`, and every Visual_ test that names it (read from ctest --show-only=json-v1):
render the scene with `Option "shadingrate" "camerahits" ["hits"]` and with `["cells"]` prepended (the oracle's scratch-directory render,
-t:1), measure each against the test's reference with the visual suite's 8 x 8 block metric (test_hider_parity's diff-only mode) and print it
with the test's threshold; for every Parity_ test that names the scene, render both of its scenes with cells and measure them against each other.
PNGs of the reference, the cells render and |cells - reference| x 4 go to --out (default specs/054-shading-rate-all-hiders/rerender-review).

  python3 -I tools/rerender_review.py <build dir> [--out DIR] [--jobs 2]
"""
import argparse, concurrent.futures, importlib.util, json, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
def load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, name + ".py"))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m
oracle = load("oracle"); lineup = load("lineup")
ROOT = oracle.ROOT


def render(scene, value, out_tif, keep):
    src = os.path.join(ROOT, scene); d = os.path.dirname(src)
    text = oracle.prepend_option(open(src, errors="surrogateescape").read(), value)
    outs = set(oracle.DISPLAY_RE.findall(oracle.strip_comments(text)))
    sc = tempfile.mkdtemp(prefix="054-review-")
    try:
        for e in os.listdir(d):
            if e not in outs and e != os.path.basename(src):
                os.symlink(os.path.join(d, e), os.path.join(sc, e))
        open(os.path.join(sc, os.path.basename(src)), "w", errors="surrogateescape").write(text)
        subprocess.run([os.path.join(oracle.BUILD, "src", "orender", "orender"), "-t:1", os.path.basename(src)], cwd=sc,
                       env=oracle.env_for_render(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=1800)
        got = os.path.join(sc, out_tif)
        if os.path.exists(got):
            shutil.copyfile(got, keep)
            return keep
        return None
    finally:
        shutil.rmtree(sc, ignore_errors=True)


def png(tif, out):
    return subprocess.run(["sips", "-s", "format", "png", tif, "--out", out], capture_output=True).returncode == 0


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("build"); ap.add_argument("--out", default=os.path.join(oracle.SPEC, "rerender-review")); ap.add_argument("--jobs", type=int, default=2)
    a = ap.parse_args(); build = os.path.abspath(a.build); oracle.BUILD = build; lineup.oracle.BUILD = build
    rows = []
    for line in open(os.path.join(oracle.SPEC, "lineup.md")):
        c = [x.strip() for x in line.split("|")]
        if len(c) > 10 and c[8] == "re-render":
            rows.append(re.sub(r" \[.*", "", c[1]))
    tests = json.loads(subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True).stdout)["tests"]
    os.makedirs(a.out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="054-review-imgs-")

    def one(scene):
        res = []
        for t in tests:
            cmd = t.get("command", [])
            joined = " ".join(cmd)
            if scene not in joined:
                continue
            if t["name"].startswith("Visual_") and len(cmd) > 5:
                rib, out_tif, ref, thr = cmd[2], cmd[3], cmd[4], float(cmd[5])
                if os.path.relpath(rib, ROOT) != scene:
                    continue
                tag = t["name"][len("Visual_"):]
                h = render(scene, "hits", out_tif, os.path.join(work, tag + "-hits.tif"))
                cimg = render(scene, "cells", out_tif, os.path.join(work, tag + "-cells.tif"))
                dh = lineup.block_diff(build, ref, h) if h else None
                dc = lineup.block_diff(build, ref, cimg) if cimg else None
                d = os.path.join(a.out, tag); os.makedirs(d, exist_ok=True)
                if cimg:
                    png(ref, os.path.join(d, "reference.png")); png(cimg, os.path.join(d, "after-cells.png"))
                    lineup.difference_map(ref, cimg, os.path.join(d, "diff4x.png"))
                res.append(("visual", t["name"], thr, dh, dc, os.path.relpath(d, oracle.SPEC)))
            elif t["name"].startswith("Parity_") and len(cmd) > 6:
                ribA, outA, ribB, outB, thr = cmd[2], cmd[3], cmd[4], cmd[5], float(cmd[6])
                ia = render(os.path.relpath(ribA, ROOT), "cells", outA, os.path.join(work, t["name"] + "-A.tif"))
                ib = render(os.path.relpath(ribB, ROOT), "cells", outB, os.path.join(work, t["name"] + "-B.tif"))
                hA = render(os.path.relpath(ribA, ROOT), "hits", outA, os.path.join(work, t["name"] + "-hA.tif"))
                hB = render(os.path.relpath(ribB, ROOT), "hits", outB, os.path.join(work, t["name"] + "-hB.tif"))
                res.append(("parity", t["name"], thr, lineup.block_diff(build, hA, hB) if hA and hB else None, lineup.block_diff(build, ia, ib) if ia and ib else None, "-"))
        return scene, res

    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as ex:
        results = sorted(ex.map(one, rows))
    out = ["# The re-render rows of the line-up: before and after (spec 054, T127 decision 4)", "",
           "Generated by `tools/rerender_review.py` (macOS, `-t:1`). Nothing is replaced: each row waits for the maintainer's approval. `hits vs ref` is today's value "
           "of the test (the starting tree's behaviour), `cells vs ref` the value the test would read after the flip with the reference unchanged; both are the visual suite's "
           "8 x 8 block metric (a float image: the largest per-sample difference, `f`). A parity row gives the two hiders against each other, `hits` on both and `cells` on both.", "",
           "| scene | test | threshold | hits vs ref (or hits/hits) | cells vs ref (or cells/cells) | passes after the flip without a re-render | images |", "|---|---|---|---|---|---|---|"]
    for scene, res in results:
        for kind, name, thr, dh, dc, imgs in res:
            m = lambda v: lineup.mag(v) if v is not None else None
            ok = "-" if dc is None else ("yes" if m(dc) <= thr else "**no**")
            out.append("| %s | %s | %g | %s | %s | %s | %s |" % (scene, name, thr, lineup.fmt(dh), lineup.fmt(dc), ok, imgs))
    open(os.path.join(a.out, "review.md"), "w").write("\n".join(out) + "\n")
    shutil.rmtree(work, ignore_errors=True)
    print("\n".join(out[6:]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
