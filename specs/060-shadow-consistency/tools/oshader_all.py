#!/usr/bin/env python3
"""Compile every .sl of the tree with one oshader and record each compile's result (spec 060, M9, T009 and T093).

    python3 -I specs/060-shadow-consistency/tools/oshader_all.py --oshader <path> --out <scratch dir> --json <result.json> [--no-slo]

Run from the worktree root. Standard library only, no git. Every `.sl` under shaders/ and tests/ (not includes/, not a build*
directory) is compiled to .rslo and, unless --no-slo, to .slo (`--jit`), with `-I shaders/includes`, `-I <the shader's own directory>`
and `-I tests/shaders/probes`. The JSON maps "<relative path>|<rslo|slo>" to {"status": int, "output": text} with oshader's two
progress lines ("Compiling", "... compiled") removed; a shader that fails for a reason other than a warning is recorded as it is.
It is a light job (about 430 compiles of about a second each at most) and never runs alongside a build.
"""
import argparse
import json
import os
import re
import subprocess
import sys

SKIP = ("build", ".git", "includes")


def find_shaders():
    found = []
    for root in ("shaders", "tests"):
        for dirpath, dirnames, filenames in os.walk(root):
            dirnames[:] = sorted(d for d in dirnames if not (d.startswith("build") or d in SKIP))
            for fn in sorted(filenames):
                if fn.endswith(".sl"):
                    found.append(os.path.join(dirpath, fn))
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--oshader", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--json", required=True)
    ap.add_argument("--no-slo", action="store_true")
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)
    os.makedirs(a.out, exist_ok=True)
    oshader = os.path.abspath(a.oshader)
    root = os.getcwd()
    results = {}
    env = {k: v for k, v in os.environ.items() if k not in ("SHADERS_INCLUDE", "PPINC")}
    for sl in find_shaders():
        fmts = [("rslo", [])] + ([] if a.no_slo else [("slo", ["--jit"])])
        for fmt, flags in fmts:
            outdir = os.path.join(a.out, fmt, os.path.dirname(sl))
            os.makedirs(outdir, exist_ok=True)
            out = os.path.join(outdir, os.path.splitext(os.path.basename(sl))[0] + "." + fmt)
            cmd = [oshader] + flags + ["-I", os.path.join(root, "shaders", "includes"),
                                       "-I", os.path.join(root, os.path.dirname(sl)),
                                       "-I", os.path.join(root, "tests", "shaders", "probes"),
                                       "-o", out, os.path.join(root, sl)]
            p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env, cwd=outdir)
            text = "\n" + p.stdout.replace(root + "/", "")
            text = re.sub(r"\n(Compiling [^\n]*|\.\.\. compiled [^\n]*)", "", text).strip()
            results["%s|%s" % (sl, fmt)] = {"status": p.returncode, "output": text}
    with open(a.json, "w") as f:
        json.dump(results, f, indent=1, sort_keys=True)
    failed = sorted(k for k, v in results.items() if v["status"] != 0)
    warned = sorted(k for k, v in results.items() if v["status"] == 0 and v["output"])
    print("compiled %d (%d failed, %d with output)" % (len(results), len(failed), len(warned)))
    for k in failed:
        print("FAILED", k, results[k]["status"])


if __name__ == "__main__":
    sys.exit(main())
