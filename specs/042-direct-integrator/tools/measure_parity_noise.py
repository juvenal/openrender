#!/usr/bin/env python3
"""measure_parity_noise.py: the noise measurement of tasks.md T117 (spec 042, Phase 6). Python 3 standard library only; calls no git.

For each camera hider it renders tests/direct/parity/direct-diffuse-<hider>.rib 30 times with the frame seeds 4242 .. 4271 (the scene's own seed is 4242, so seed 0 is the
test's frame), with `orender -t:2`, into a scratch directory, and measures with the visual tests' metric (tests/visual/test_hider_parity in diff-only mode: 8 x 8 block
averages of the 8-bit values, the largest per-channel block difference):
  * the run-to-run noise N of a hider: metric(hider seed i, hider seed 0) for i = 1 .. 29 (29 values per hider, pooled over the pair's two hiders: 58),
  * the cross-hider figure M: metric(A seed i, B seed i) for i = 0 .. 29 (30 values per pair).
The threshold rule was written before the measurement (validation.md, "T117"): threshold = max(1.0, ceil_to_0.05(mean_N + 4 sigma_N)) over the pooled noise of the pair's two
hiders; the 1.0 is one 8-bit level (a block average of differences of at most one level cannot exceed 1, so the floor is the quantization of the display, not a tolerance).
M is then reported against it: a pair whose M exceeds the threshold is a finding, never a reason to change the rule.

  measure_parity_noise.py --orender <orender> --metric <test_hider_parity> --scratch <dir> --parity-dir <tests/direct/parity>
Prints one `row` line per pair, in the format of tests/direct/parity/thresholds.txt, and the figures it was computed from.
"""
import argparse
import math
import os
import re
import statistics
import subprocess
import sys

HIDERS = ("reyes", "zbuffer", "raytrace")
SEEDS = 30
SEED0 = 4242


def render(orender, parity_dir, scratch, hider, seed, env):
    rib = open(os.path.join(parity_dir, "direct-diffuse-%s.rib" % hider)).read()
    rib = re.sub(r'Option "sampling" "int seed" \[\d+\]', 'Option "sampling" "int seed" [%d]' % seed, rib)
    work = os.path.join(scratch, "%s-%d" % (hider, seed))
    os.makedirs(work, exist_ok=True)
    path = os.path.join(work, "scene.rib")
    open(path, "w").write(rib)
    r = subprocess.run([orender, "-t:2", path], cwd=work, env=env, capture_output=True, text=True, timeout=300)
    out = os.path.join(work, "direct-diffuse-%s.tif" % hider)
    if r.returncode != 0 or not os.path.exists(out):
        sys.exit("render failed: %s seed %d: exit %d\n%s%s" % (hider, seed, r.returncode, r.stdout, r.stderr))
    return out


def metric(tool, a, b):
    r = subprocess.run([tool, a, b, "1000"], capture_output=True, text=True)
    m = re.search(r"MaxBlockAvgDiff: ([0-9.]+)", r.stdout)
    if not m:
        sys.exit("no metric from %s %s: %s%s" % (a, b, r.stdout, r.stderr))
    return float(m.group(1))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--orender", required=True)
    ap.add_argument("--metric", required=True)
    ap.add_argument("--scratch", required=True)
    ap.add_argument("--parity-dir", required=True)
    ap.add_argument("--seeds", type=int, default=SEEDS)
    args = ap.parse_args()
    env = dict(os.environ)
    images = {h: [render(args.orender, args.parity_dir, args.scratch, h, SEED0 + i, env) for i in range(args.seeds)] for h in HIDERS}
    noise = {h: [metric(args.metric, images[h][i], images[h][0]) for i in range(1, args.seeds)] for h in HIDERS}
    for h in HIDERS:
        print("noise %-8s n=%d mean %.4f sigma %.4f max %.4f" % (h, len(noise[h]), statistics.mean(noise[h]), statistics.stdev(noise[h]), max(noise[h])))
    for a, b in (("reyes", "zbuffer"), ("reyes", "raytrace"), ("zbuffer", "raytrace")):
        pooled = noise[a] + noise[b]
        mean, sigma, mx = statistics.mean(pooled), statistics.stdev(pooled), max(pooled)
        threshold = max(1.0, math.ceil((mean + 4 * sigma) / 0.05 - 1e-9) * 0.05)
        cross = [metric(args.metric, images[a][i], images[b][i]) for i in range(args.seeds)]
        print("cross %s-%s: seed0 %.4f, over %d seeds mean %.4f sigma %.4f max %.4f (threshold %.2f%s)" %
              (a, b, cross[0], len(cross), statistics.mean(cross), statistics.stdev(cross), max(cross), threshold, "" if max(cross) <= threshold else "  *** M EXCEEDS THE THRESHOLD ***"))
        print("row Parity_direct-diffuse-%s-%s %.4f %.4f %.4f %.2f" % (a, b, mean, sigma, mx, threshold))


if __name__ == "__main__":
    main()
