#!/usr/bin/env python3
"""Run the CTest selection of a CI gate.

    run_ctest.py gate|full <build directory> [--list]

gate  what a pull request into master must pass: every test except tests/ci/nightly-only.txt, the opt-in
      long labels and tests/ci/skips.txt
full  every test except tests/ci/skips.txt

--list checks the two files against the build's tests and prints the selection without running it.
Any bad line in either file is an error, so a renamed test cannot leave a stale entry behind.
"""
import argparse
import os
import platform
import re
import subprocess
import sys
from pathlib import Path

LISTS = Path(__file__).resolve().parents[2] / "tests" / "ci"
LONG_LABELS = "^(determinism-sweep|gi_determinism_long|gi_split_threads)$"
PLATFORMS = ("linux", "macos", "all")


def rows(path, fields):
    for number, line in enumerate(path.read_text().splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|")]
        if len(parts) != fields or not all(parts):
            sys.exit(f"{path.name}:{number}: expected {fields} fields separated by '|'")
        yield number, parts


def read_nightly_only(path):
    return {name: reason for _, (name, reason) in rows(path, 2)}


def read_skips(path, here):
    skips = {}
    for number, (name, where, issue, reason) in rows(path, 4):
        if where not in PLATFORMS:
            sys.exit(f"{path.name}:{number}: platform must be one of {', '.join(PLATFORMS)}")
        if not re.fullmatch(r"#[0-9]+", issue):
            sys.exit(f"{path.name}:{number}: an issue such as #45 is required, got '{issue}'")
        if where in ("all", here):
            skips[name] = f"{issue} {reason}"
    return skips


def registered_tests(build):
    out = subprocess.run(["ctest", "--test-dir", build, "-N"], check=True, capture_output=True, text=True).stdout
    return set(re.findall(r"^\s*Test\s+#\d+: (\S+)", out, re.M))


def exactly(names):
    return "^(" + "|".join(re.escape(name) for name in sorted(names)) + ")$"


def has_label(build, labels):
    out = subprocess.run(["ctest", "--test-dir", build, "-N", "-L", labels], check=True, capture_output=True, text=True).stdout
    return re.search(r"^Total Tests: 0$", out, re.M) is None


def excluding(names):
    return ["-E", exactly(names)] if names else []


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=("gate", "full"))
    parser.add_argument("build")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()

    here = "macos" if platform.system() == "Darwin" else "linux"
    nightly = read_nightly_only(LISTS / "nightly-only.txt")
    skips = read_skips(LISTS / "skips.txt", here)
    tests = registered_tests(args.build)
    unknown = sorted((set(nightly) | set(skips)) - tests)
    if unknown:
        sys.exit("tests/ci names tests this build does not have: " + ", ".join(unknown))

    for name, why in sorted(skips.items()):
        print(f"SKIPPED {name}: {why}", flush=True)
    if args.mode == "gate":
        for name, why in sorted(nightly.items()):
            print(f"NIGHTLY ONLY {name}: {why}", flush=True)

    cores = str(min(os.cpu_count() or 2, 4))
    passes = [["-j", cores, "-LE", LONG_LABELS] + excluding(set(nightly) | set(skips))]
    if args.mode == "full":
        # The slow tests run alone: their timeouts assume a machine that is not shared.
        alone = set(nightly) - set(skips)
        if alone:
            passes.append(["-j", "1", "-R", exactly(alone)])
        # 1.0 predates the determinism sweep (spec 039, 1.1): a build with no test under the long labels has no long pass,
        # which --no-tests=error would otherwise report as a failure.
        if has_label(args.build, LONG_LABELS):
            passes.append(["-j", "2", "-L", LONG_LABELS] + excluding(skips))

    failed = False
    for selection in passes:
        command = ["ctest", "--test-dir", args.build, "--no-tests=error"] + selection
        command += ["-N"] if args.list else ["--output-on-failure"]
        failed |= subprocess.run(command).returncode != 0
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
