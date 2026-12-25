#!/usr/bin/env python3
"""oracle.py: the byte oracle of spec 067 (tasks.md T007), copied from spec 063's tool (the newest copy on the tree).

Renders scenes through `<build>/src/orender/orender` and SHA-256-hashes EVERY file a scene writes (displays: image, depth, AOV;
.gpm photon maps; irradiance cache files; deep shadow maps; baked textures), found by listing the scratch directory before and
after. Run it as `python3 -I`; it uses the standard library only and calls no git.

Cases (--case, default t1; a record file holds all three):
  t1   `orender -t:1`  over the whole scene set (the 042 case A)
  t4   `orender -t:4`  over tools/scenes-t4.txt (one scene per hider and effect, every photon and GI scene)
  p2   `orender -P:2`  over tools/scenes-p2.txt (five scenes; -t is not combined with -P)

  --build DIR                      the build tree (default `build`; `build-base` for the baseline runs); a relative DIR is under the root
  --record <label>                 render the case's scenes; writes oracle/<label>-<platform>.json (the case's part of the file) and
                                   oracle/<label>-<platform>.txt (the summary of every case in it)
  --twice                          with --record: render every scene twice and leave out a scene whose two renders differ or that
                                   does not exit 0 (the stability rule of B-5); the left-out scenes and the reason go to
                                   oracle/<label>-<case>-<platform>-leftout.txt, to be listed in oracle/excluded-scenes.txt
  --check <label>                  render the case's scenes again and compare with the record: zero differences or exit 1
  --diff <old> <new>               the scenes and files that moved between two records (of --case)
  --pair A B                       render two scenes of the repository (case --case) and compare the files they write by name:
                                   the B-3 comparison (the map of a two-frame scene against the map of its frame 2 alone)
  --dry-run                        print the selected scenes per case, the argv and the environment, render nothing, write nothing
  --jobs N                         at most 2 renders at once (the tool refuses more); default 2 for t1, 1 for t4 and p2
  --skip-slow                      leave out the scenes of tools/scenes-slow.txt (the per-phase checks; converge renders them)
  --sample N                       a deterministic subset (filters first, then --scenes, then --sample)
  --scenes <file>                  an explicit list of scene paths (one per line, # comments) in place of the case's list
  --filter non-raytrace|raytrace|traces-rays|photon|reyes|zbuffer
                                   the first Hider of the scene, except `photon`: a scene with any `Hider "photon"` statement
  --list-traces-rays               writes oracle/traces-rays.txt and exits (a text scan, no render)
  --emit-reference <list> <out>    a sha256 file for a scene list (every output file)
  --timeout S                      per render, default 1800 s (a timeout is recorded as a status, never hidden)
  --resume FILE                    checkpoint file: a job killed by the cpujob time limit (exit 124) continues from it
  --override SCENE=FILE            render FILE in the place of SCENE (the self-test's sabotage)

Scenes of case t1: examples/rib/*.rib, examples/rib/tests/*.rib, tests/gi_determinism/scenes/*.rib, tests/shading_contract/scenes/*.rib
(spec 042's set), plus the deep-shadow fixture, the photon scenes of tests/arealight and tests/photon_refraction, the scenes of
tests/direct (scenes, matrix, parity, sweep; cost/ is the opt-in timing set and is not included) and the 81 scenes of
examples/rib/tests/parity/ (spec 067, 2026-12-22: no earlier copy of this tool rendered them), minus oracle/excluded-scenes.txt.
A file with an @NAME@ placeholder is a template a test fills in, not a scene.

Spec 067 changes to spec 063's copy (and nothing else): SPEC, the scratch prefix and this docstring; the glob of spec 063's own
tools/scenes/ is removed (the scenes are not in this tree); the glob of examples/rib/tests/parity/ is added; the lists
tools/scenes-{t4,p2,slow}.txt are 063's with its own scenes removed; and the masking below.

Masking (decision of 2026-12-21, answer 8): a written file whose first line begins `##RenderMan RIB` is hashed without its
`##Creator` lines, because the version marker moves that line (FR-029). The record lists such a file under "masked". Every other
file is hashed as it is, and the tool still hashes files only: the text on stdout and stderr is not compared.

oracle/excluded-scenes.txt: one scene per line, `path [case ...] [platform ...]  # reason`. A line with a case name (t1 t4 p2) applies to
those cases only and one with macos or linux to that platform only; with neither it applies everywhere.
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
SPEC = os.path.join(ROOT, "specs", "067-machine-interface")
TOOLS = os.path.join(SPEC, "tools")
ORACLE_DIR = os.path.join(SPEC, "oracle")
BUILD = os.path.join(ROOT, "build")
OVERRIDES = {}  # scene -> a file rendered in its place (--override, the self-test's sabotage)
PLATFORM = "macos" if sys.platform == "darwin" else "linux"

CASES = {"t1": ["-t:1"], "t4": ["-t:4"], "p2": ["-P:2"]}
DEFAULT_JOBS = {"t1": 2, "t4": 1, "p2": 1}  # two -t:4 renders at once put eight threads on a fanless M2; -P:2 starts two processes per render
PLATFORMS = ("macos", "linux")

SCENE_GLOBS = [
    "examples/rib/*.rib",
    "examples/rib/tests/*.rib",
    "tests/gi_determinism/scenes/*.rib",
    "tests/shading_contract/scenes/*.rib",
    # spec 063 (research R11)
    "tests/unit/texture_tile/deep-shadow-fixture.rib",
    "tests/arealight/scenes/photon/*.rib",
    # tests/photon_refraction/scenes holds only .rib.in templates the test fills in, so this glob matches nothing
    "tests/photon_refraction/scenes/*.rib",
    # spec 042's scenes: the directories the direct tests render (tests/direct/CMakeLists.txt:142, 257, 360, 391 and determinism-scenes.cmake);
    # cost/ is the opt-in cost set (-DOPENRENDER_042_COST_TESTS=ON) and is left out
    "tests/direct/scenes/*.rib",
    "tests/direct/matrix/*.rib",
    "tests/direct/parity/*.rib",
    "tests/direct/sweep/*.rib",
    # spec 067 (2026-12-22): the parity scenes, which no earlier copy of this tool rendered
    "examples/rib/tests/parity/*.rib",
]

# Scenes added by path (the coordinator's answer 3, Phase 1): two scenes of spec 060's tests/shadow set, which is 570 scenes and so
# not a glob, that set Option "trace" "int maxdepth" (maxRayDepth: no scene of the globs above sets it). Their shaders are in
# build/tests/shadow/shaders/rslo, added to SHADERS below.
EXPLICIT_SCENES = [
    "tests/shadow/scenes/four_maxdepth_surface_reyes_rslo.rib",
    "tests/shadow/scenes/four_maxdepth_surface_raytrace_rslo.rib",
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


def hiders_of(text):
    """Every Hider name of the scene, normalised in order; none means reyes, `hidden` and `stochastic` are reyes."""
    names = []
    for name in HIDER_RE.findall(strip_comments(text)):
        names.append("reyes" if name in ("hidden", "stochastic", "reyes") else name)
    return names or ["reyes"]


def hider_of(text):
    """The scene's first hider."""
    return hiders_of(text)[0]


def read_list(path):
    out = []
    with open(path) as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                out.append(line.split()[0])
    return out


def excluded_scenes(case):
    """The scenes left out of this case on this platform (oracle/excluded-scenes.txt: `path [case ...] [platform ...]  # reason`)."""
    path = os.path.join(ORACLE_DIR, "excluded-scenes.txt")
    out = set()
    if not os.path.exists(path):
        return out
    with open(path) as f:
        for line in f:
            toks = line.split("#", 1)[0].split()
            if not toks:
                continue
            tags = set(toks[1:])
            cases = tags & set(CASES)
            plats = tags & set(PLATFORMS)
            if (not cases or case in cases) and (not plats or PLATFORM in plats):
                out.add(toks[0])
    return out


def all_scenes(case="t1"):
    names = set()
    for pat in SCENE_GLOBS:
        for p in glob.glob(os.path.join(ROOT, pat)):
            names.add(rel(p))
    for p in EXPLICIT_SCENES:
        if not os.path.exists(os.path.join(ROOT, p)):
            raise SystemExit("oracle.py: explicit scene %s does not exist" % p)
        names.add(p)
    # A file with an @NAME@ placeholder is a template a test fills in (tests/gi_determinism/scenes/repeat-point*.rib): not a scene.
    templates = set()
    for n in names:
        with open(os.path.join(ROOT, n), errors="replace") as f:
            if re.search(r"@[A-Z_]+@", f.read()):
                templates.add(n)
    return sorted(names - excluded_scenes(case) - templates)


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


def orender_path():
    return os.path.join(BUILD, "src", "orender", "orender")


def env_for_render():
    disp = [os.path.join(BUILD, "src", "display", d) for d in ("file", "rgbe", "framebuffer", "openexr")]
    listed = [d for d in (
        # the test-local shader directories first (the scenes of the arealight, lightcategory, shading-contract and
        # cellshading tests bind shaders that live there), then the shipped shaders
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
    shipped = [os.path.join(BUILD, "shaders")]
    # the test-only shaders moved out of shaders/ by GitHub #290 (absent in a build before it, where they are in shaders/)
    probes = [d for d in (os.path.join(BUILD, "tests", "shaders", "probes"),) if os.path.isdir(d)]
    # spec 063: the scenes of tests/direct bind dr_* shaders built into build/tests/direct/shaders (and closure shaders of
    # build/tests/closures/shaders: tests/direct/CMakeLists.txt:347); without them every such scene would record a missing
    # shader. Every other build/tests/*/shaders directory comes last, after the shipped shaders, so a name the earlier
    # directories resolve is never taken from one of these.
    extra = sorted(d for d in glob.glob(os.path.join(BUILD, "tests", "*", "shaders")) if os.path.isdir(d) and d not in listed)
    # the two tests/shadow scenes of EXPLICIT_SCENES bind shadow_* shaders built into build/tests/shadow/shaders/rslo
    extra += [d for d in (os.path.join(BUILD, "tests", "shadow", "shaders", "rslo"),) if os.path.isdir(d)]
    env = dict(os.environ)
    env.update({
        "SHADERS": ":".join(listed + shipped + probes + extra),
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


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def is_written_rib(path):
    """A file the renderer wrote with RIB output: its first line begins `##RenderMan RIB` (ribOut.cpp)."""
    with open(path, "rb") as f:
        return f.read(15) == b"##RenderMan RIB"


def sha256_rib_masked(path):
    """The hash of a written RIB with every line that begins `##Creator` removed (spec 067, answer 8)."""
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for line in f:
            if not line.startswith(b"##Creator"):
                h.update(line)
    return h.hexdigest()


def snapshot(root):
    out = set()
    for dirpath, dirs, files in os.walk(root, followlinks=False):
        for fn in files + dirs:
            out.add(os.path.relpath(os.path.join(dirpath, fn), root))
    return out


def stage_scratch(scene, text=None):
    """A scratch directory for one scene: the scene's sibling entries are linked into it so relative archives, textures and
    fixtures resolve as for the original (an entry the scene writes as a Display is never linked). Returns (scratch, rib name)."""
    src_path = os.path.join(ROOT, scene)
    src_dir = os.path.dirname(src_path)
    if text is None:
        with open(OVERRIDES.get(scene, src_path), errors="surrogateescape") as f:
            text = f.read()
    outputs = set(DISPLAY_RE.findall(strip_comments(text)))
    scratch = tempfile.mkdtemp(prefix="067-oracle-")
    for entry in os.listdir(src_dir):
        if entry in outputs or entry == os.path.basename(src_path) or entry.endswith(".rib"):
            continue
        os.symlink(os.path.join(src_dir, entry), os.path.join(scratch, entry))
    for entry in os.listdir(src_dir):
        if entry.endswith(".rib") and entry not in outputs and entry != os.path.basename(src_path):
            os.symlink(os.path.join(src_dir, entry), os.path.join(scratch, entry))
    with open(os.path.join(scratch, os.path.basename(src_path)), "w", errors="surrogateescape") as f:
        f.write(text)
    return scratch, os.path.basename(src_path)


def render(scene, case, timeout):
    """Render one scene in its own scratch directory; returns {status, files: {name: sha256}, seconds}."""
    scratch, rib = stage_scratch(scene)
    try:
        before = snapshot(scratch)
        t0 = time.time()
        log = ""
        try:
            p = subprocess.run([orender_path()] + CASES[case] + [rib],
                               cwd=scratch, env=env_for_render(), stdin=subprocess.DEVNULL,
                               stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=timeout)
            status = "exit %d" % p.returncode
            if p.returncode != 0:
                log = p.stderr.decode("utf-8", "replace")[-400:]
        except subprocess.TimeoutExpired:
            status = "timeout"
        seconds = round(time.time() - t0, 1)
        files = {}
        masked = []
        for name in sorted(snapshot(scratch) - before - {rib}):
            full = os.path.join(scratch, name)
            if os.path.isfile(full) and not os.path.islink(full):
                if is_written_rib(full):
                    files[name] = sha256_rib_masked(full)
                    masked.append(name)
                else:
                    files[name] = sha256_file(full)
        out = {"status": status, "files": files, "seconds": seconds}
        if masked:
            out["masked"] = masked
        if log:
            out["stderr_tail"] = log
        return out
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def record_path(label):
    return os.path.join(ORACLE_DIR, "%s-%s.json" % (label, PLATFORM))


def load_record(label):
    with open(record_path(label)) as f:
        return json.load(f)


def case_list(case):
    """The scenes a case renders by default."""
    if case == "t1":
        return all_scenes("t1")
    name = {"t4": "scenes-t4.txt", "p2": "scenes-p2.txt"}[case]
    return [s for s in read_list(os.path.join(TOOLS, name)) if s not in excluded_scenes(case)]


def select(args):
    if args.scenes:
        # a scene path is relative to the repository root (the working directory does not matter); an absolute path is made relative to it
        scenes = [rel(p) if os.path.isabs(p) else p for p in read_list(args.scenes)]
        for s in scenes:
            if not os.path.exists(os.path.join(ROOT, s)):
                sys.exit("oracle.py: no such scene: %s" % s)
        scenes = [s for s in scenes if s not in excluded_scenes(args.case)]
    else:
        scenes = case_list(args.case)
    kinds = {s: classify(s) for s in scenes}
    if args.filter == "traces-rays":
        listed = set(read_list(os.path.join(ORACLE_DIR, "traces-rays.txt")))
        scenes = [s for s in scenes if s in listed and kinds[s] in ("reyes", "zbuffer")]
    elif args.filter == "non-raytrace":
        scenes = [s for s in scenes if kinds[s] != "raytrace"]
    elif args.filter in ("raytrace", "reyes", "zbuffer"):
        scenes = [s for s in scenes if kinds[s] == args.filter]
    elif args.filter == "photon":
        scenes = [s for s in scenes if "photon" in hiders_of(open(os.path.join(ROOT, s), errors="replace").read())]
    if args.skip_slow:
        slow = set(read_list(os.path.join(TOOLS, "scenes-slow.txt")))
        scenes = [s for s in scenes if s not in slow]
    if args.sample:
        scenes = sorted(scenes, key=lambda s: hashlib.sha1(s.encode()).hexdigest())[:args.sample]
        scenes.sort()
    return scenes, kinds


def run_all(case_of, args):
    """case_of: [(scene, case)] (the case is the same for every entry of one run, but the key keeps it with the scene). Returns
    {(scene, case): result} using at most --jobs workers.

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


def summary_text(rec):
    lines = ["oracle record %s on %s (the files of every case; written by oracle.py --record)" % (rec["label"], rec["platform"])]
    for case in sorted(rec["cases"]):
        c = rec["cases"][case]
        per = {}
        for s, r in c["scenes"].items():
            per[r["hider"]] = per.get(r["hider"], 0) + 1
        nfiles = sum(len(r["files"]) for r in c["scenes"].values())
        bad = sorted(s for s, r in c["scenes"].items() if r["status"] != "exit 0")
        lines.append("")
        lines.append("case %s (%s): %d scenes, %d files, hashed from %s" % (case, " ".join(CASES[case]), len(c["scenes"]), nfiles, c.get("orender_sha256", "?")[:16]))
        lines.append("  scenes per first hider: %s" % ", ".join("%s %d" % kv for kv in sorted(per.items())))
        lines.append("  scenes with a status other than exit 0: %d" % len(bad))
        for s in bad:
            lines.append("    %s: %s" % (s, c["scenes"][s]["status"]))
        lines.append("  scenes excluded for this case and platform: %d" % len(c.get("excluded", [])))
    return "\n".join(lines) + "\n"


def cmd_record(args):
    scenes, kinds = select(args)
    work = [(s, args.case) for s in scenes]
    res = run_all(work, args)
    leftout = []
    if args.twice:
        # the stability rule: a second render of every scene, in the same session (the first is the record); the second run has its
        # own checkpoint file, since the keys of both runs are the same
        saved_resume = args.resume
        args.resume = (saved_resume + ".second") if saved_resume else None
        try:
            second = run_all([(s, args.case) for s in scenes], args)
        finally:
            args.resume = saved_resume
        kept = []
        for s in scenes:
            a, b = res[(s, args.case)], second[(s, args.case)]
            if a["status"] != "exit 0":
                leftout.append((s, "status %s" % a["status"]))
            elif a["files"] != b["files"] or a["status"] != b["status"]:
                leftout.append((s, "not stable: two renders differ (%s)" % ", ".join(
                    n for n in sorted(set(a["files"]) | set(b["files"])) if a["files"].get(n) != b["files"].get(n))[:200]))
            else:
                kept.append(s)
        scenes = kept
    os.makedirs(ORACLE_DIR, exist_ok=True)
    path = record_path(args.record)
    rec = {"label": args.record, "platform": PLATFORM, "cases": {}}
    if os.path.exists(path):
        with open(path) as f:
            rec = json.load(f)
    entry = {"orender_sha256": sha256_file(orender_path()) if os.path.exists(orender_path()) else "",
             "excluded": sorted(excluded_scenes(args.case)), "scenes": {}}
    for s in scenes:
        r = res[(s, args.case)]
        entry["scenes"][s] = {"hider": kinds[s], "status": r["status"], "files": r["files"], "seconds": r["seconds"]}
        if "stderr_tail" in r:
            entry["scenes"][s]["stderr_tail"] = r["stderr_tail"]
        if "masked" in r:
            entry["scenes"][s]["masked"] = r["masked"]
    rec["cases"][args.case] = entry
    with open(path, "w") as f:
        json.dump(rec, f, indent=1, sort_keys=True)
        f.write("\n")
    with open(os.path.splitext(path)[0] + ".txt", "w") as f:
        f.write(summary_text(rec))
    per = {}
    for s in scenes:
        per[kinds[s]] = per.get(kinds[s], 0) + 1
    print("recorded %d scenes (case %s) into %s: %s" % (len(scenes), args.case, rel(path), per))
    bad = [s for s in scenes if entry["scenes"][s]["status"] != "exit 0"]
    print("  scenes with a non-zero status or a timeout: %d" % len(bad))
    for s in bad[:40]:
        print("   ", s, entry["scenes"][s]["status"])
    if leftout:
        lp = os.path.join(ORACLE_DIR, "%s-%s-%s-leftout.txt" % (args.record, args.case, PLATFORM))
        with open(lp, "w") as f:
            f.write("# scenes left out of case %s by --twice (add each to oracle/excluded-scenes.txt with its reason)\n" % args.case)
            for s, why in leftout:
                f.write("%s %s  # %s\n" % (s, args.case, why))
        print("  left out by --twice: %d, listed in %s" % (len(leftout), rel(lp)))
        for s, why in leftout[:40]:
            print("   ", s, why)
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
    rec = load_record(args.check)
    if args.case not in rec["cases"]:
        print("the record %s holds no case %s (it holds %s)" % (rel(record_path(args.check)), args.case, sorted(rec["cases"])))
        return 2
    base = rec["cases"][args.case]["scenes"]
    scenes, kinds = select(args)
    scenes = [s for s in scenes if s in base]
    work = [(s, args.case) for s in scenes]
    res = run_all(work, args)
    failures = 0
    for s, c in sorted(work):
        diffs = compare(base[s], res[(s, c)])
        if diffs:
            failures += 1
            print("DIFF  %s [case %s]" % (s, c))
            for d in diffs[:12]:
                print("        " + d)
    print("checked %d renders (%d scenes, case %s) against %s: %d differing" % (len(work), len(scenes), args.case, args.check, failures))
    return 0 if failures == 0 else 1


def cmd_diff(args):
    old = load_record(args.diff[0])["cases"][args.case]
    new = load_record(args.diff[1])["cases"][args.case]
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


def cmd_pair(args):
    a, b = args.pair
    for s in (a, b):
        if not os.path.exists(os.path.join(ROOT, s)):
            print("no such scene: %s" % s)
            return 2
    if a == b:
        print("the two scenes are the same file")
        return 2
    res = run_all([(a, args.case), (b, args.case)], args)
    ra, rb = res[(a, args.case)], res[(b, args.case)]
    print("A %s: %s, %d files" % (a, ra["status"], len(ra["files"])))
    print("B %s: %s, %d files" % (b, rb["status"], len(rb["files"])))
    names = sorted(set(ra["files"]) | set(rb["files"]))
    for n in names:
        x, y = ra["files"].get(n), rb["files"].get(n)
        verdict = "identical" if x == y else "only in A" if y is None else "only in B" if x is None else "DIFFERS"
        print("  %-40s %s" % (n, verdict))
    return 0


def cmd_list_traces_rays(args):
    srcs = shader_sources()
    out = []
    for s in all_scenes("t1"):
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
    res = run_all([(s, args.case) for s in scenes], args)
    with open(out, "w") as f:
        for s in scenes:
            r = res[(s, args.case)]
            if r["status"] != "exit 0":
                print("warning: %s: %s" % (s, r["status"]))
            for name, sha in sorted(r["files"].items()):
                f.write("%s  %s/%s\n" % (sha, s, name))
    print("wrote", out)
    return 0


def cmd_dry_run(args):
    scenes, kinds = select(args)
    env = env_for_render()
    print("build        : %s" % BUILD)
    print("orender      : %s%s" % (orender_path(), "" if os.path.exists(orender_path()) else "   (NOT BUILT)"))
    print("case         : %s  argv: orender %s <scene>.rib   (cwd: a scratch directory of the scene)" % (args.case, " ".join(CASES[args.case])))
    print("jobs         : %d   timeout %d s   platform %s" % (args.jobs, args.timeout, PLATFORM))
    for k in ("SHADERS", "ORENDERHOME", "DISPLAYS", "GEOMETRIES", "TEXTURES"):
        print("%-13s: %s" % (k, env[k]))
    per = {}
    for s in scenes:
        per[kinds[s]] = per.get(kinds[s], 0) + 1
    print("scenes       : %d  %s" % (len(scenes), dict(sorted(per.items()))))
    print("excluded here: %s" % (sorted(excluded_scenes(args.case)) or "none"))
    for s in scenes:
        print("  %s  [%s]" % (s, kinds[s]))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="build", help="the build tree (default `build`)")
    ap.add_argument("--record")
    ap.add_argument("--twice", action="store_true", help="with --record: leave out a scene whose two renders differ or that does not exit 0")
    ap.add_argument("--check")
    ap.add_argument("--case", default="t1", choices=sorted(CASES))
    ap.add_argument("--diff", nargs=2)
    ap.add_argument("--pair", nargs=2, metavar=("SCENE_A", "SCENE_B"))
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--jobs", type=int, default=0)
    ap.add_argument("--sample", type=int, default=0)
    ap.add_argument("--skip-slow", action="store_true")
    ap.add_argument("--scenes")
    ap.add_argument("--filter", choices=["non-raytrace", "raytrace", "traces-rays", "photon", "reyes", "zbuffer"])
    ap.add_argument("--list-traces-rays", action="store_true")
    ap.add_argument("--emit-reference", nargs=2)
    ap.add_argument("--timeout", type=int, default=1800)
    ap.add_argument("--resume", metavar="FILE", help="a checkpoint file: finished renders are appended and skipped on a later run")
    ap.add_argument("--override", action="append", default=[], metavar="SCENE=FILE",
                    help="render FILE in the place of SCENE (the self-test's sabotage)")
    args = ap.parse_args()
    if args.jobs == 0:
        args.jobs = DEFAULT_JOBS[args.case]
    if args.jobs < 1 or args.jobs > 2:
        ap.error("--jobs must be 1 or 2: the oracle never renders more than two scenes at once")
    global BUILD
    BUILD = args.build if os.path.isabs(args.build) else os.path.join(ROOT, args.build)
    for o in args.override:
        k, _, v = o.partition("=")
        OVERRIDES[k] = os.path.abspath(v)
    if args.list_traces_rays:
        return cmd_list_traces_rays(args)
    if args.dry_run:
        return cmd_dry_run(args)
    if args.diff:
        return cmd_diff(args)
    if args.pair:
        return cmd_pair(args)
    if args.emit_reference:
        return cmd_emit_reference(args)
    if args.record:
        return cmd_record(args)
    if args.check:
        return cmd_check(args)
    ap.error("one of --record, --check, --diff, --pair, --dry-run, --list-traces-rays, --emit-reference is required")


if __name__ == "__main__":
    sys.exit(main())
