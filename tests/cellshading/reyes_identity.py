#!/usr/bin/env python3
"""CellShade_ReyesByteIdentical (spec 054, contracts/tests.md; FR-061; tasks.md T030).

Renders every scene of tests/cellshading/reyes-identity-scenes.txt with `orender -t:1`, each in its own scratch directory (the
scene's sibling entries linked in), and compares the SHA-256 of every file a scene writes with
tests/cellshading/reference/<platform>/reyes-hashes.sha256, which was recorded BEFORE the Phase 1 refactor of CReyes::shadeGrid by
specs/054-shading-rate-all-hiders/tools/oracle.py --emit-reference (lines `<sha256>  <scene>/<file>`). A file missing, an extra
file or a hash that moved fails the test. Run as `python3 -I`; standard library only; calls no git.

  reyes_identity.py <orender> <source dir> <build dir> <platform> [--mutate-note]
"""
import hashlib
import os
import shutil
import re
import subprocess
import sys
import tempfile


def read_list(path):
    out = []
    with open(path) as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                parts = line.split()
                out.append((parts[0], len(parts) > 1 and parts[1] == "hits"))  # (scene, the `hits` marker: prepend the Option, T129)
    return out


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def render(orender, source, build, scene, pin_hits=False):
    src = os.path.join(source, scene)
    sdir = os.path.dirname(src)
    scratch = tempfile.mkdtemp(prefix="cell-identity-")
    try:
        with open(src, errors="surrogateescape") as f:
            text = f.read()
        if pin_hits:  # one line after a leading `version` statement if the file has one, else at the top (as the oracle's prepend)
            line = 'Option "shadingrate" "camerahits" ["hits"]\n'
            m = re.search(r"(?m)^version\b[^\n]*\n", text)
            text = text[:m.end()] + line + text[m.end():] if m else line + text
        for entry in os.listdir(sdir):
            if entry != os.path.basename(src):
                os.symlink(os.path.join(sdir, entry), os.path.join(scratch, entry))
        rib = os.path.join(scratch, os.path.basename(src))
        with open(rib, "w", errors="surrogateescape") as f:
            f.write(text)
        before = set()
        for dp, dn, fn in os.walk(scratch):
            before.update(os.path.relpath(os.path.join(dp, x), scratch) for x in dn + fn)
        env = dict(os.environ)
        shaders = [os.path.join(build, "tests", t, "shaders") for t in ("arealight", "visual", "shading_contract", "shading_system", "plugins/shadeop", "cellshading")]
        # the shipped library, then the test-only shaders moved out of it (GitHub #290), as OPENRENDER_TEST_SHADERPATH orders them
        env["SHADERS"] = ":".join([d for d in shaders if os.path.isdir(d)] + [os.path.join(build, "shaders"), os.path.join(build, "tests", "shaders", "probes")])
        env["ORENDERHOME"] = os.path.join(build, "tests", "visual", "_home")
        disp = [os.path.join(build, "src", "display", d) for d in ("file", "rgbe", "framebuffer", "openexr")]
        env["DISPLAYS"] = ":".join(d for d in disp if os.path.isdir(d))
        env["GEOMETRIES"] = os.path.join(source, "geometry")
        env["TEXTURES"] = ":".join([os.path.join(source, "examples", "rib", "tests"), os.path.join(source, "tests", "unit", "image_input", "fixtures"),
                                    os.path.join(source, "tests", "unit", "texture_tile", "fixtures")])
        p = subprocess.run([orender, "-t:1", os.path.basename(rib)], cwd=scratch, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, timeout=900)
        files = {}
        for dp, dn, fn in os.walk(scratch):
            for x in fn:
                rel = os.path.relpath(os.path.join(dp, x), scratch)
                full = os.path.join(scratch, rel)
                if rel in before or os.path.islink(full):
                    continue
                files[rel] = sha256(full)
        return p.returncode, files
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def main():
    if len(sys.argv) < 5:
        print(__doc__)
        return 2
    orender, source, build, platform = sys.argv[1:5]
    ref_path = os.path.join(source, "tests", "cellshading", "reference", platform, "reyes-hashes.sha256")
    if not os.path.exists(ref_path):
        print("no reference file for platform %s: %s" % (platform, ref_path))
        return 1
    ref = {}
    with open(ref_path) as f:
        for line in f:
            sha, _, name = line.rstrip("\n").partition("  ")
            if sha and name:
                ref[name] = sha
    scenes = read_list(os.path.join(source, "tests", "cellshading", "reyes-identity-scenes.txt"))
    failures = 0
    checked = 0
    for scene, pin_hits in scenes:
        rc, files = render(orender, source, build, scene, pin_hits)
        want = {k[len(scene) + 1:]: v for k, v in ref.items() if k.startswith(scene + "/")}
        if not want:
            print("FAIL %s: no reference hashes" % scene)
            failures += 1
            continue
        if rc != 0:
            print("FAIL %s: orender exited %d" % (scene, rc))
            failures += 1
        for name in sorted(set(want) | set(files)):
            checked += 1
            if want.get(name) != files.get(name):
                print("FAIL %s: %s %s" % (scene, name, "missing" if name not in files else "not in the reference" if name not in want else "differs"))
                failures += 1
    print("CellShade_ReyesByteIdentical: %d scenes, %d files compared with %s, %d failures" % (len(scenes), checked, os.path.relpath(ref_path, source), failures))
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
