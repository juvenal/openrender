#!/usr/bin/env python3
"""oracle.py: the byte oracle of spec 044 (tasks.md T011), copied from spec 042's tool (the newest spec-local copy, FR-028); SPEC, the scratch prefix,
the docstring, `--build DIR`, the scene lists, the stability rule of `--record` and the report of scenes with no base record changed.

Renders scenes through `build/src/orender/orender -t:1` and SHA-256-hashes EVERY file a scene writes (displays: image,
depth, AOV; .gpm photon maps; irradiance cache files; baked textures), found by listing the scratch directory before
and after. Run it as `python3 -I`; it uses the standard library only and calls no git.

  --build DIR                      the build directory whose orender and shaders render (default build; build-base for the base)
  --record <label>                 case A only, every scene rendered twice: one that does not give the same files twice is
                                   recorded "stable": false, listed in oracle/unstable-<label>-<platform>.txt and never compared
                                   (its reason goes into oracle/excluded-scenes.txt by hand); writes oracle/<label>-<platform>.json
  --check <label> --case <ABC...>  A: scene unchanged; B (raytrace scenes) / C (reyes and zbuffer scenes): the same
                                   scene with `Option "shadingrate" "camerahits" ["hits"|"cells"]` prepended, compared
                                   with the case A record of the same scene
  --diff <old> <new>               the scenes and files that moved between two records
  --jobs N                         at most 2 renders at once (the tool refuses more)
  --sample N                       a deterministic subset (filters first, then --scenes, then --sample)
  --scenes <file>                  an explicit list of scene paths (one per line, # comments)
  --filter non-raytrace|raytrace|traces-rays
  --list-traces-rays               writes oracle/traces-rays.txt and exits
  --emit-reference <list> <out>    a sha256 file for a scene list (case A, every output file)
  --expected-change <file>         (case C, from Phase 5) scenes that may differ with `cells`; a line may end in
                                   `must-differ`; every scene not on the list must be identical; zbuffer scenes never differ
  --timeout S                      per render, default 1800 s (a timeout is recorded as a status, never hidden)
  --resume FILE                    checkpoint file: a job killed by the cpujob time limit (exit 124) continues from it
  --override SCENE=FILE            render FILE in the place of SCENE (the self-test's sabotage)

Scenes: examples/rib/*.rib, examples/rib/tests/*.rib (the visual, parity, volume, closure and network scenes), tests/gi_determinism, tests/shading_contract,
tests/direct, tests/arealight and tests/networks scenes, and tests/rsl2/scenes/*.rib when present, minus
oracle/excluded-scenes.txt (each line: a path, optionally `macos` or `linux` to exclude on that platform only, and after `#` the reason).
A scene with no record in the base is reported as new and never compared.
Exit code 0 only with zero differences.
"""

import argparse
import concurrent.futures
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SPEC = os.path.join(ROOT, "specs", "044-rsl2-structs-arrays")
ORACLE_DIR = os.path.join(SPEC, "oracle")
BUILD = os.path.join(ROOT, "build")
OVERRIDES = {}  # scene -> a file rendered in its place (--override, the self-test's sabotage)
PLATFORM = "macos" if sys.platform == "darwin" else "linux"

SCENE_GLOBS = [
    "examples/rib/*.rib",
    "examples/rib/tests/*.rib",
    "tests/gi_determinism/scenes/*.rib",
    "tests/shading_contract/scenes/*.rib",
    "tests/shading_contract/scenes/*/*.rib",
    "tests/direct/scenes/*.rib",
    "tests/direct/matrix/*.rib",
    "tests/direct/parity/*.rib",
    "tests/direct/sweep/*.rib",
    "tests/arealight/scenes/*/*.rib",
    "tests/arealight/scenes/*.rib",
    "tests/networks/scenes/*.rib",
    "tests/rsl2/scenes/*.rib",  # spec 044's own scenes: no base record, reported as new
]

HIDER_RE = re.compile(r'^\s*Hider\s+"([^"]*)"', re.M)
DISPLAY_RE = re.compile(r'^\s*Display\s+"\+?([^"]*)"', re.M)
SHADER_RE = re.compile(
    r'^\s*(?:Surface|Displacement|Atmosphere|Interior|Exterior|LightSource|AreaLightSource|Imager)\s+"([^"]+)"', re.M)
TRACE_CALL_RE = re.compile(r"\b(trace|gather|transmission|occlusion|indirectdiffuse|visibility)\s*\(")
MAP_CALL_RE = re.compile(r"\b(shadow|environment)\s*\(([^;]*?)\)\s*;", re.S)
TRACE_SCENE_RE = re.compile(r'^\s*(?:Attribute\s+"visibility"|Option\s+"trace")', re.M)


def rel(path):
    return os.path.relpath(path, ROOT)


def strip_comments(text):
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))


def hider_of(text):
    """The scene's hider name, normalised; none means reyes, `hidden` and `stochastic` are reyes."""
    m = HIDER_RE.search(strip_comments(text))
    name = m.group(1) if m else "reyes"
    if name in ("hidden", "stochastic", "reyes"):
        return "reyes"
    return name


def read_list(path):
    out = []
    with open(path) as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                out.append(line.split()[0])
    return out


def excluded_scenes():
    """oracle/excluded-scenes.txt: `path [macos|linux] # reason`; a platform word limits the exclusion to that platform."""
    path = os.path.join(ORACLE_DIR, "excluded-scenes.txt")
    out = set()
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                words = line.split("#", 1)[0].split()
                if words and (len(words) == 1 or words[1] == PLATFORM):
                    out.add(words[0])
    return out


def all_scenes():
    names = set()
    for pat in SCENE_GLOBS:
        for p in glob.glob(os.path.join(ROOT, pat)):
            names.add(rel(p))
    # A file with an @NAME@ placeholder is a template a test fills in (tests/gi_determinism/scenes/repeat-point*.rib): not a scene.
    templates = set()
    for n in names:
        with open(os.path.join(ROOT, n), errors="replace") as f:
            if re.search(r"@[A-Z_]+@", f.read()):
                templates.add(n)
    return sorted(names - excluded_scenes() - templates)


def shader_sources():
    """Shader name -> concatenated .sl texts (every .sl under shaders/, tests/ and examples/)."""
    srcs = {}
    for top in ("shaders", "tests", "examples"):
        for dirpath, _dirs, files in os.walk(os.path.join(ROOT, top)):
            for fn in files:
                if fn.endswith(".sl"):
                    with open(os.path.join(dirpath, fn), errors="replace") as f:
                        srcs.setdefault(fn[:-3], []).append(strip_comments(f.read()))
    return srcs


def traces_rays(text, srcs):
    code = strip_comments(text)
    if TRACE_SCENE_RE.search(code):
        return True
    for name in set(SHADER_RE.findall(code)):
        for src in srcs.get(name, []):
            if TRACE_CALL_RE.search(src):
                return True
            for m in MAP_CALL_RE.finditer(src):
                if "raytrace" in m.group(2):
                    return True
    return False


def classify(scene):
    with open(os.path.join(ROOT, scene), errors="replace") as f:
        return hider_of(f.read())


def discovered_shader_dirs():
    """Every build/tests/**/shaders directory (to depth 3), so the scenes of the suites added in spec 044 find their shaders."""
    found = []
    root = os.path.join(BUILD, "tests")
    for dirpath, dirs, _files in os.walk(root):
        depth = os.path.relpath(dirpath, root).count(os.sep) + 1
        if depth >= 3:
            dirs[:] = []
        dirs.sort()
        if os.path.basename(dirpath) == "shaders" and dirpath != os.path.join(root, "shaders"):
            found.append(dirpath)
    return found


def env_for_render():
    disp = [os.path.join(BUILD, "src", "display", d) for d in ("file", "rgbe", "framebuffer", "openexr")]
    env = dict(os.environ)
    env.update({
        # the test-local shader directories first (the scenes of the arealight, lightcategory, shading-contract and
        # cellshading tests bind shaders that live there), then the shipped shaders
        "SHADERS": ":".join([d for d in (
            os.path.join(BUILD, "tests", "arealight", "shaders"),
            os.path.join(BUILD, "tests", "visual", "shaders"),
            os.path.join(BUILD, "tests", "shading_contract", "shaders"),
            os.path.join(BUILD, "tests", "shading_system", "shaders"),
            os.path.join(BUILD, "tests", "plugins", "shadeop", "shaders"),
            os.path.join(BUILD, "tests", "cellshading", "shaders"),
            # spec 034's network scenes (examples/rib/tests/network-*.rib) bind nw_* shaders built here; spec 058's copy of this tool
            # did not list the directory, so those scenes rendered with a missing shader (spec 041, T005, approved by the coordinator; spec 052's copy has the same line)
            os.path.join(BUILD, "tests", "networks", "shaders"),
            # spec 059's lightglobals scenes: their lg_* shaders are built into four directories of the visual tests
            # (added in spec 058, approved by the maintainer; spec 054's copy of this tool predates them)
            os.path.join(BUILD, "tests", "visual", "lightglobals", "rslo"),
            os.path.join(BUILD, "tests", "visual", "lightglobals", "slo"),
            os.path.join(BUILD, "tests", "visual", "lightglobals", "mix-rslolight"),
            os.path.join(BUILD, "tests", "visual", "lightglobals", "mix-slolight")) if os.path.isdir(d)]
            + [d for d in discovered_shader_dirs()]
            + [os.path.join(BUILD, "shaders")]
            # the test-only shaders moved out of shaders/ by GitHub #290 (absent in a build before it, where they are in shaders/)
            + [d for d in (os.path.join(BUILD, "tests", "shaders", "probes"),) if os.path.isdir(d)]),
        "ORENDERHOME": os.path.join(BUILD, "tests", "visual", "_home"),
        "DISPLAYS": ":".join(d for d in disp if os.path.isdir(d)),
        "GEOMETRIES": os.path.join(ROOT, "geometry"),
        "TEXTURES": ":".join([
            os.path.join(ROOT, "examples", "rib", "tests"),
            os.path.join(ROOT, "tests", "unit", "image_input", "fixtures"),
            os.path.join(ROOT, "tests", "unit", "texture_tile", "fixtures"),
        ]),
    })
    return env


def prepend_option(text, value):
    """One Option line after a leading `version` statement if the file has one, else at the top."""
    line = 'Option "shadingrate" "camerahits" ["%s"]\n' % value
    lines = text.splitlines(keepends=True)
    for i, l in enumerate(lines):
        s = l.strip()
        if not s or s.startswith("#"):
            continue
        if re.match(r"version\b", s):
            return "".join(lines[:i + 1]) + line + "".join(lines[i + 1:])
        break
    return line + text


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def snapshot(root):
    out = set()
    for dirpath, dirs, files in os.walk(root, followlinks=False):
        for fn in files + dirs:
            out.add(os.path.relpath(os.path.join(dirpath, fn), root))
    return out


def render(scene, case, timeout):
    """Render one scene in its own scratch directory; returns {status, files: {name: sha256}, seconds}."""
    src_path = os.path.join(ROOT, scene)
    src_dir = os.path.dirname(src_path)
    with open(OVERRIDES.get(scene, src_path), errors="surrogateescape") as f:
        text = f.read()
    if case in ("B", "C"):
        text = prepend_option(text, "hits" if case == "B" else "cells")
    outputs = set(DISPLAY_RE.findall(strip_comments(text)))
    scratch = tempfile.mkdtemp(prefix="044-oracle-")
    try:
        # The scene's sibling entries are linked into the scratch directory so relative archives, textures and
        # fixtures resolve as for the original; an entry the scene writes as a Display is never linked.
        for entry in os.listdir(src_dir):
            if entry in outputs or entry == os.path.basename(src_path) or entry.endswith(".rib"):
                continue
            os.symlink(os.path.join(src_dir, entry), os.path.join(scratch, entry))
        for entry in os.listdir(src_dir):
            if entry.endswith(".rib") and entry not in outputs and entry != os.path.basename(src_path):
                os.symlink(os.path.join(src_dir, entry), os.path.join(scratch, entry))
        rib = os.path.join(scratch, os.path.basename(src_path))
        with open(rib, "w", errors="surrogateescape") as f:
            f.write(text)
        before = snapshot(scratch)
        t0 = time.time()
        try:
            p = subprocess.run([os.path.join(BUILD, "src", "orender", "orender"), "-t:1", os.path.basename(rib)],
                               cwd=scratch, env=env_for_render(), stdin=subprocess.DEVNULL,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=timeout)
            status = "exit %d" % p.returncode
        except subprocess.TimeoutExpired:
            status = "timeout"
        seconds = round(time.time() - t0, 1)
        files = {}
        for name in sorted(snapshot(scratch) - before - {os.path.basename(rib)}):
            full = os.path.join(scratch, name)
            if os.path.isfile(full) and not os.path.islink(full):
                files[name] = sha256_file(full)
        return {"status": status, "files": files, "seconds": seconds}
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def record_path(label):
    return os.path.join(ORACLE_DIR, "%s-%s.json" % (label, PLATFORM))


def select(args):
    scenes = all_scenes()
    kinds = {s: classify(s) for s in scenes}
    if args.filter == "raytrace":
        scenes = [s for s in scenes if kinds[s] == "raytrace"]
    elif args.filter == "non-raytrace":
        scenes = [s for s in scenes if kinds[s] != "raytrace"]
    elif args.filter == "traces-rays":
        listed = set(read_list(os.path.join(ORACLE_DIR, "traces-rays.txt")))
        scenes = [s for s in scenes if s in listed and kinds[s] in ("reyes", "zbuffer")]
    if args.scenes:
        scenes = [rel(os.path.abspath(p)) if os.path.exists(p) else p for p in read_list(args.scenes)]
        for s in scenes:
            kinds.setdefault(s, classify(s))
    if args.sample:
        scenes = sorted(scenes, key=lambda s: hashlib.sha1(s.encode()).hexdigest())[:args.sample]
        scenes.sort()
    return scenes, kinds


def run_all(scenes, case_of, args):
    """case_of: [(scene, case)]. Returns {(scene, case): result} using at most --jobs workers.

    --resume <file>: every finished render is appended to <file> as one JSON line; a later run with the same file skips
    the renders already in it. This lets a job that the 2700 s cpujob limit kills (exit 124) continue where it stopped;
    the file is only valid for an unchanged tree and the same scene list, so it belongs to one run (delete it to start over)."""
    results = {}
    if args.resume and os.path.exists(args.resume):
        with open(args.resume) as f:
            for line in f:
                line = line.strip()
                if line:
                    d = json.loads(line)
                    results[(d["scene"], d["case"])] = d["result"]
        print("  resuming: %d renders already done in %s" % (len(results), args.resume), flush=True)
    todo = [k for k in case_of if k not in results]
    t0 = time.time()
    ckpt = open(args.resume, "a") if args.resume else None
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            futs = {ex.submit(render, s, c, args.timeout): (s, c) for s, c in todo}
            done = 0
            for fut in concurrent.futures.as_completed(futs):
                key = futs[fut]
                results[key] = fut.result()
                if ckpt:
                    ckpt.write(json.dumps({"scene": key[0], "case": key[1], "result": results[key]}, sort_keys=True) + "\n")
                    ckpt.flush()
                done += 1
                if done % 25 == 0 or done == len(futs):
                    print("  %d/%d renders, %.0f s" % (done, len(futs), time.time() - t0), flush=True)
    finally:
        if ckpt:
            ckpt.close()
    return results


def cmd_record(args):
    scenes, kinds = select(args)
    # every scene is rendered twice (case "A" and "A2", both rendered as case A): a scene whose two renders differ is not stable
    # on this tree and is never compared (spec 044, T013)
    res = run_all(scenes, [(s, c) for s in scenes for c in ("A", "A2")], args)
    rec = {"label": args.record, "platform": PLATFORM, "build": os.path.basename(BUILD), "excluded": sorted(excluded_scenes()), "scenes": {}}
    unstable = []
    for s in scenes:
        r = res[(s, "A")]
        stable = not compare(r, res[(s, "A2")])
        rec["scenes"][s] = {"hider": kinds[s], "status": r["status"], "files": r["files"], "seconds": r["seconds"], "stable": stable}
        if not stable:
            unstable.append((s, compare(r, res[(s, "A2")])))
    os.makedirs(ORACLE_DIR, exist_ok=True)
    with open(record_path(args.record), "w") as f:
        json.dump(rec, f, indent=1, sort_keys=True)
        f.write("\n")
    per = {}
    for s in scenes:
        per[kinds[s]] = per.get(kinds[s], 0) + 1
    print("recorded %d scenes into %s: %s" % (len(scenes), rel(record_path(args.record)), per))
    upath = os.path.join(ORACLE_DIR, "unstable-%s-%s.txt" % (args.record, PLATFORM))
    with open(upath, "w") as f:
        f.write("# scenes whose two renders differ on this tree (oracle.py --record %s); each needs a reason in excluded-scenes.txt\n" % args.record)
        for s, d in unstable:
            f.write("%s  # %s\n" % (s, "; ".join(d[:3])))
    print("  unstable scenes (two renders differ): %d, listed in %s" % (len(unstable), rel(upath)))
    bad = [s for s in scenes if rec["scenes"][s]["status"] != "exit 0"]
    print("  scenes with a non-zero status or a timeout: %d" % len(bad))
    for s in bad[:40]:
        print("   ", s, rec["scenes"][s]["status"])
    return 0


def compare(old, new):
    diffs = []
    if old["status"] != new["status"]:
        diffs.append("status %s -> %s" % (old["status"], new["status"]))
    for name in sorted(set(old["files"]) | set(new["files"])):
        a, b = old["files"].get(name), new["files"].get(name)
        if a != b:
            diffs.append("%s: %s" % (name, "missing" if b is None else "new" if a is None else "differs"))
    return diffs


def cmd_check(args):
    with open(record_path(args.check)) as f:
        rec = json.load(f)
    scenes, kinds = select(args)
    new = [s for s in scenes if s not in rec["scenes"]]
    skipped = [s for s in scenes if s in rec["scenes"] and not rec["scenes"][s].get("stable", True)]
    scenes = [s for s in scenes if s in rec["scenes"] and rec["scenes"][s].get("stable", True)]
    for s in new:
        print("NEW   %s (no record in %s: not compared)" % (s, args.check))
    for s in skipped:
        print("SKIP  %s (unstable when recorded)" % s)
    expected = {}
    if args.expected_change:
        for line in open(args.expected_change):
            line = line.split("#", 1)[0].split()
            if line:
                expected[line[0]] = "must-differ" in line[1:]
    work = []
    for s in scenes:
        k = kinds[s]
        for c in args.case:
            if c == "A" or (c == "B" and k == "raytrace") or (c == "C" and k in ("reyes", "zbuffer")):
                work.append((s, c))
    res = run_all(None, work, args)
    failures = 0
    for s, c in sorted(work):
        old = rec["scenes"][s]
        diffs = compare(old, res[(s, c)])
        if c == "C" and expected:
            on_list = s in expected
            if kinds[s] == "zbuffer":
                on_list = False
            if on_list:
                if expected[s] and not diffs:
                    print("DIFF  %s [case C]: must differ with cells but is identical" % s)
                    failures += 1
                continue
        if diffs:
            failures += 1
            print("DIFF  %s [case %s]" % (s, c))
            for d in diffs[:12]:
                print("        " + d)
    print("checked %d renders (%d scenes) against %s: %d differing; %d new scenes, %d unstable scenes skipped" % (len(work), len(scenes), args.check, failures, len(new), len(skipped)))
    return 0 if failures == 0 else 1


def cmd_diff(args):
    with open(record_path(args.diff[0])) as f:
        old = json.load(f)
    with open(record_path(args.diff[1])) as f:
        new = json.load(f)
    n = 0
    for s in sorted(set(old["scenes"]) | set(new["scenes"])):
        if s not in old["scenes"] or s not in new["scenes"]:
            print("ONLY IN %s: %s" % ("new" if s in new["scenes"] else "old", s))
            n += 1
            continue
        d = compare(old["scenes"][s], new["scenes"][s])
        if d:
            n += 1
            print(s)
            for x in d[:12]:
                print("   ", x)
    print("%d scenes moved" % n)
    return 0 if n == 0 else 1


def cmd_list_traces_rays(args):
    srcs = shader_sources()
    out = []
    for s in all_scenes():
        with open(os.path.join(ROOT, s), errors="replace") as f:
            text = f.read()
        if hider_of(text) in ("reyes", "zbuffer") and traces_rays(text, srcs):
            out.append(s)
    os.makedirs(ORACLE_DIR, exist_ok=True)
    with open(os.path.join(ORACLE_DIR, "traces-rays.txt"), "w") as f:
        f.write("# reyes and zbuffer scenes whose RIB or shader sources use ray tracing (oracle.py --list-traces-rays)\n")
        for s in out:
            f.write(s + "\n")
    print("%d reyes/zbuffer scenes trace rays: %s" % (len(out), rel(os.path.join(ORACLE_DIR, "traces-rays.txt"))))
    return 0


def cmd_emit_reference(args):
    listfile, out = args.emit_reference
    scenes = read_list(listfile)
    res = run_all(scenes, [(s, "A") for s in scenes], args)
    with open(out, "w") as f:
        for s in scenes:
            r = res[(s, "A")]
            if r["status"] != "exit 0":
                print("warning: %s: %s" % (s, r["status"]))
            for name, sha in sorted(r["files"].items()):
                f.write("%s  %s/%s\n" % (sha, s, name))
    print("wrote", out)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="build", help="the build directory to render with (default build; build-base for the base)")
    ap.add_argument("--record")
    ap.add_argument("--check")
    ap.add_argument("--case", default="A", help="a non-empty subset of ABC")
    ap.add_argument("--diff", nargs=2)
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--sample", type=int, default=0)
    ap.add_argument("--scenes")
    ap.add_argument("--filter", choices=["non-raytrace", "raytrace", "traces-rays"])
    ap.add_argument("--list-traces-rays", action="store_true")
    ap.add_argument("--emit-reference", nargs=2)
    ap.add_argument("--expected-change")
    ap.add_argument("--timeout", type=int, default=1800)
    ap.add_argument("--resume", metavar="FILE", help="a checkpoint file: finished renders are appended and skipped on a later run")
    ap.add_argument("--override", action="append", default=[], metavar="SCENE=FILE",
                    help="render FILE in the place of SCENE (the self-test's sabotage)")
    args = ap.parse_args()
    global BUILD
    BUILD = os.path.abspath(os.path.join(ROOT, args.build))
    if args.jobs < 1 or args.jobs > 2:
        ap.error("--jobs must be 1 or 2: the oracle never renders more than two scenes at once")
    if not args.case or set(args.case) - set("ABC"):
        ap.error("--case takes a non-empty subset of ABC")
    for o in args.override:
        k, _, v = o.partition("=")
        OVERRIDES[k] = os.path.abspath(v)
    if args.list_traces_rays:
        return cmd_list_traces_rays(args)
    if args.diff:
        return cmd_diff(args)
    if args.emit_reference:
        return cmd_emit_reference(args)
    if args.record:
        return cmd_record(args)
    if args.check:
        return cmd_check(args)
    ap.error("one of --record, --check, --diff, --list-traces-rays, --emit-reference is required")


if __name__ == "__main__":
    sys.exit(main())
