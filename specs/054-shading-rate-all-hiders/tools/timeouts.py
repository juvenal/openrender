#!/usr/bin/env python3
"""timeouts.py: spec 054 Phase 5 (tasks.md T105). The tests of the everyday run whose projected time with cells exceeds their TIMEOUT.

Reads `ctest --show-only=json-v1` of a build tree (each test's command line and TIMEOUT), an everyday-run log (`ctest` output lines
"N/M Test #K: name ... Passed  12.34 sec": each test's time today, with hits) and the perf.py `--set reyes-motion` table (a ratio per
scene). A test that names a scene of the table is projected at its time today times that scene's ratio; the tests whose projection
exceeds their TIMEOUT are listed. Standard library only, no git.

  python3 -I timeouts.py <build dir> <everyday log> <perf table.md>
"""
import json
import os
import re
import subprocess
import sys

build, log, table = sys.argv[1:4]
ratios = {}
for line in open(table):
    m = re.match(r"\| (\S+\.rib) \| [\d.]+ \| [\d.]+ \| [\d.]+ \| [\d.]+ \| ([\d.]+) \|", line)
    if m:
        ratios[os.path.basename(m.group(1))] = float(m.group(2))
times = {}
for line in open(log, errors="replace"):
    m = re.search(r"Test +#\d+: (\S+) \.+ +\S*Passed\S* +([\d.]+) sec", line)
    if m:
        times[m.group(1)] = float(m.group(2))
out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True).stdout
tests = json.loads(out)["tests"]
rows = []
for t in tests:
    name = t["name"]
    cmd = " ".join(t.get("command", []))
    timeout = None
    for p in t.get("properties", []):
        if p["name"] == "TIMEOUT":
            timeout = float(p["value"])
    hit = [r for sc, r in ratios.items() if sc in cmd or sc[:-4] in name]
    if not hit or name not in times:
        continue
    ratio = max(hit)
    proj = times[name] * ratio
    rows.append((name, times[name], ratio, proj, timeout))
print("| test | time today s | ratio | projected s | TIMEOUT s | exceeds |")
print("|---|---|---|---|---|---|")
for name, t, r, p, to in sorted(rows, key=lambda x: -x[3]):
    print("| %s | %.1f | %.2f | %.1f | %s | %s |" % (name, t, r, p, "%g" % to if to else "default", "YES" if (to and p > to) else ""))
