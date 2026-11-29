#!/usr/bin/env python3
"""rerender.py: re-render the approved references of spec 054's line-up (tasks.md T131). Standard library only, no git.

Reads `lineup.md` and takes only the rows whose action reads `re-render (approved <date>)`; every other row is refused. For each one it runs
the scene's Visual_ test through ctest (the visual suite's own render path: the test's scene, environment and working directory), which renders
the image into the test's scratch directory and compares it with the old reference (the comparison is expected to fail), then copies that image
over the reference and runs the test again, which must pass. It prints the before and after numbers for rerendered-references.md.

  python3 -I tools/rerender.py <build dir> [--dry-run]
"""
import json, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(SPEC))
DIFF_RE = re.compile(r"MaxBlockAvgDiff: ([0-9.]+)")


def run_test(build, name):
    p = subprocess.run(["ctest", "--test-dir", build, "-R", "^%s$" % re.escape(name), "-V"], capture_output=True, text=True)
    m = DIFF_RE.findall(p.stdout)
    return p.returncode, (float(m[-1]) if m else None)


def main():
    build = os.path.abspath(sys.argv[1])
    dry = "--dry-run" in sys.argv
    approved = []
    for line in open(os.path.join(SPEC, "lineup.md")):
        c = [x.strip() for x in line.split("|")]
        if len(c) > 10 and c[8].startswith("re-render"):
            if not re.match(r"re-render \(approved \d{4}-\d{2}-\d{2}\)$", c[8]):
                print("refused (not approved): %s" % c[1])
                continue
            approved.append(re.sub(r" \[.*", "", c[1]))
    tests = json.loads(subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True).stdout)["tests"]
    for scene in approved:
        for t in tests:
            cmd = t.get("command", [])
            if not t["name"].startswith("Visual_") or len(cmd) < 6 or os.path.relpath(cmd[2], ROOT) != scene:
                continue
            wd = [p["value"] for p in t.get("properties", []) if p["name"] == "WORKING_DIRECTORY"][0]
            out, ref, thr = os.path.join(wd, cmd[3]), cmd[4], cmd[5]
            rc0, before = run_test(build, t["name"])
            print("%s: %s against the old reference %s (threshold %s, test rc %d)" % (t["name"], scene, before, thr, rc0))
            if dry:
                continue
            shutil.copyfile(out, ref)
            rc1, after = run_test(build, t["name"])
            print("  reference %s replaced; the test now reads %s (rc %d)" % (os.path.relpath(ref, ROOT), after, rc1))
            if rc1 != 0:
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
