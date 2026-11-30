#!/usr/bin/env python3
"""lineup.py: the reference line-up of spec 054 (tasks.md T122 to T126, contracts/lineup.md). Standard library only, no git.

Every scene of the scope is rendered twice with the same binary, `-t:1`, in a scratch directory of its own (the oracle's render path,
tools/oracle.py): "before" with `Option "shadingrate" "camerahits" ["hits"]` prepended, "after" with `["cells"]`. Every output file is
hashed; a scene whose outputs are all byte-identical is `unchanged`. For the others the TIFF outputs are compared with the visual suite's
8 x 8 block-average metric (`build/tests/visual/test_hider_parity <a.tif> <b.tif>`, the diff-only mode of the parity tool, which also reads
depth TIFFs), and the scene's own run-to-run noise is measured by a reseeded "after" render (`Option "sampling" "int seed" [1]`, the
visual-test noise method): a difference no larger than the noise is `within noise`, the rest `changed`. Each row gets the tests that name
the scene (from `ctest --show-only=json-v1`) with their thresholds, a proposed reason code and an action (contracts/lineup.md: the closed lists).

  python3 -I tools/lineup.py <build dir> [--images DIR] [--out lineup.md] [--jobs 2] [--scenes FILE] [--sample N] [--self-test LABEL]

--images: where the renders of a scene live while it is compared (removed after its row; a fresh directory under the system temporary directory by default; a
directory inside the build tree is refused); a MANIFEST names the directory as the tool's. --self-test LABEL: render the "before" side
only and compare its hashes with the oracle record LABEL (the prepend mechanism of the line-up's own path, T123).
"""

import argparse
import concurrent.futures
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("oracle", os.path.join(HERE, "oracle.py"))
oracle = importlib.util.module_from_spec(spec)
spec.loader.exec_module(oracle)
ROOT = oracle.ROOT

# The test labels whose scenes are in scope (contracts/lineup.md), plus spec 035's closure tests (the coordinator, Phase 7)
SCOPE_LABELS = ("determinism", "parity", "gi_split", "gi_determinism", "arealight", "volume", "camerahitmode", "shading_contract",
                "closures", "closuremode", "bxdf", "visual")
SEED_LINE = 'Option "sampling" "int seed" [1]\n'
MAPS_DIR = os.path.join(oracle.SPEC, "lineup-maps")  # the difference maps of the changed rows (|after - before| x 4), kept with lineup.md


def tests_by_scene(build):
    """scene (relative path) -> [(test name, threshold or None)] for the tests whose command names the scene and carries a scope label."""
    out = {}
    raw = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True).stdout
    for t in json.loads(raw)["tests"]:
        labels = []
        for p in t.get("properties", []):
            if p["name"] == "LABELS":
                labels = p["value"]
        if not any(any(l == s or l.startswith(s) for s in SCOPE_LABELS) for l in labels):
            continue
        cmd = t.get("command", [])
        joined = " ".join(cmd)
        for m in re.finditer(r"([\w./+-]+\.rib)", joined):
            path = m.group(1)
            if os.path.isabs(path):
                path = os.path.relpath(path, ROOT)
            if path.startswith(".."):
                continue
            thr = None
            # Visual_: test_visual_render orender rib out ref THRESHOLD [extra]; Parity_: test_hider_parity orender ribA outA ribB outB THRESHOLD [..]
            pos = 5 if t["name"].startswith("Visual_") else 6 if t["name"].startswith("Parity_") else None
            if pos is not None and len(cmd) > pos:
                try:
                    thr = float(cmd[pos])
                except ValueError:
                    thr = None
            out.setdefault(os.path.normpath(path), []).append((t["name"], thr))
    return out


def scope(build, args):
    if args.scenes:
        return oracle.read_list(args.scenes), tests_by_scene(build)
    named = tests_by_scene(build)
    scenes = set()
    for s in oracle.all_scenes():
        if s.startswith("examples/rib/tests/") and oracle.classify(s) == "raytrace":
            scenes.add(s)
    for s in named:
        if os.path.exists(os.path.join(ROOT, s)) and s.endswith(".rib"):
            with open(os.path.join(ROOT, s), errors="replace") as f:
                text = f.read()
            if re.search(r"@[A-Z_]+@", text):
                continue  # a template a test fills in
            if oracle.hider_of(text) in ("raytrace", "reyes", "zbuffer"):
                scenes.add(s)
    scenes -= oracle.excluded_scenes()
    scenes = sorted(scenes)
    if args.sample:
        import hashlib
        scenes = sorted(sorted(scenes, key=lambda s: hashlib.sha1(s.encode()).hexdigest())[:args.sample])
    return scenes, named


def render(scene, value, seed, keep_dir, timeout):
    """The oracle's render with the Option `value` prepended (and the seed line when `seed`); keeps the output files in keep_dir."""
    src_path = os.path.join(ROOT, scene)
    src_dir = os.path.dirname(src_path)
    with open(src_path, errors="surrogateescape") as f:
        text = f.read()
    text = oracle.prepend_option(text, value)
    if seed:
        opt = 'Option "shadingrate" "camerahits" ["%s"]\n' % value
        text = text.replace(opt, opt + SEED_LINE, 1)
    outputs = set(oracle.DISPLAY_RE.findall(oracle.strip_comments(text)))
    scratch = tempfile.mkdtemp(prefix="054-lineup-")
    try:
        for entry in os.listdir(src_dir):
            if entry in outputs or entry == os.path.basename(src_path):
                continue
            os.symlink(os.path.join(src_dir, entry), os.path.join(scratch, entry))
        rib = os.path.join(scratch, os.path.basename(src_path))
        with open(rib, "w", errors="surrogateescape") as f:
            f.write(text)
        before = oracle.snapshot(scratch)
        try:
            p = subprocess.run([os.path.join(oracle.BUILD, "src", "orender", "orender"), "-t:1", os.path.basename(rib)], cwd=scratch,
                               env=oracle.env_for_render(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               timeout=timeout)
            status = "exit %d" % p.returncode
        except subprocess.TimeoutExpired:
            status = "timeout"
        files = {}
        os.makedirs(keep_dir, exist_ok=True)
        for name in sorted(oracle.snapshot(scratch) - before - {os.path.basename(rib)}):
            full = os.path.join(scratch, name)
            if os.path.isfile(full) and not os.path.islink(full):
                files[name] = oracle.sha256_file(full)
                dst = os.path.join(keep_dir, name)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copyfile(full, dst)
        return {"status": status, "files": files}
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


PARITY_RE = re.compile(r"MaxBlockAvgDiff: ([0-9.eE+-]+)")


def read_float_tiff(path):
    """The samples of a 32-bit float TIFF as a flat list (tiffcp decompresses it; one directory, strips, chunky); None otherwise."""
    import struct
    if not shutil.which("tiffcp"):
        return None
    tmp = tempfile.mkdtemp(prefix="054-lineup-f-")
    try:
        raw = os.path.join(tmp, "raw.tif")
        if subprocess.run(["tiffcp", "-c", "none", path, raw], capture_output=True).returncode != 0:
            return None
        with open(raw, "rb") as f:
            b = f.read()
        e = "<" if b[:2] == b"II" else ">"
        ifd, = struct.unpack_from(e + "I", b, 4)
        n, = struct.unpack_from(e + "H", b, ifd)
        tags = {}
        for k in range(n):
            tag, typ, cnt, val = struct.unpack_from(e + "HHII", b, ifd + 2 + 12 * k)
            if tag not in (258, 273, 279, 339) or typ not in (3, 4):
                continue
            size = {3: 2, 4: 4}.get(typ, 4)
            if cnt * size <= 4:
                vals = list(struct.unpack_from(e + ("H" if typ == 3 else "I") * cnt, b, ifd + 10 + 12 * k))
            else:
                vals = list(struct.unpack_from(e + ("H" if typ == 3 else "I") * cnt, b, val))
            tags[tag] = vals
        if tags.get(258, [0])[0] != 32 or tags.get(339, [1])[0] != 3:
            return None
        data = b"".join(b[o:o + c] for o, c in zip(tags[273], tags[279]))
        return list(struct.unpack(e + "f" * (len(data) // 4), data))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def block_diff(build, a, b):
    """The visual suite's 8 x 8 block-average difference of two TIFFs (max block), through the parity tool's diff-only mode. A float TIFF (the
    probes: the parity tool reads 8- and 16-bit and depth only) answers "f" and the largest per-sample difference, the unit the probe tests assert in.
    None if unreadable."""
    p = subprocess.run([os.path.join(build, "tests", "visual", "test_hider_parity"), a, b, "1e30"], capture_output=True, text=True)
    m = PARITY_RE.search(p.stdout + p.stderr)
    if m:
        return float(m.group(1))
    fa, fb = read_float_tiff(a), read_float_tiff(b)
    if fa is not None and fb is not None and len(fa) == len(fb):
        return ("f", max((abs(x - y) for x, y in zip(fa, fb)), default=0.0))
    return None


def fmt(v):
    if v is None:
        return "-"
    if isinstance(v, tuple):
        return "f%.4g" % v[1]
    return "%.2f" % v


def mag(v):
    return v[1] if isinstance(v, tuple) else v


def read_bmp(path):
    """(width, height, rows of RGB bytes) of an uncompressed 24- or 32-bit BMP, top row first; None otherwise."""
    import struct
    with open(path, "rb") as f:
        b = f.read()
    if b[:2] != b"BM":
        return None
    off, = struct.unpack_from("<I", b, 10)
    w, h, _planes, bpp, comp = struct.unpack_from("<iiHHI", b, 18)
    if bpp not in (24, 32) or comp not in (0, 3):
        return None
    step = bpp // 8
    stride = (w * step + 3) & ~3
    rows = []
    for y in range(abs(h)):
        r = b[off + y * stride: off + y * stride + w * step]
        rows.append(bytes(c for x in range(w) for c in (r[x * step + 2], r[x * step + 1], r[x * step])))
    if h > 0:
        rows.reverse()
    return w, abs(h), rows


def difference_map(a_tif, b_tif, out_png):
    """|a - b| per pixel, times 4 and clamped, as an 8-bit RGB PNG (macOS: sips converts the TIFFs). Returns True when written."""
    import struct, zlib
    if not shutil.which("sips"):
        return False
    tmp = tempfile.mkdtemp(prefix="054-lineup-map-")
    try:
        imgs = []
        for k, src in enumerate((a_tif, b_tif)):
            bmp = os.path.join(tmp, "%d.bmp" % k)
            if subprocess.run(["sips", "-s", "format", "bmp", src, "--out", bmp], capture_output=True).returncode != 0:
                return False
            img = read_bmp(bmp)
            if img is None:
                return False
            imgs.append(img)
        (w, h, ra), (w2, h2, rb) = imgs
        if (w, h) != (w2, h2):
            return False
        raw = b"".join(b"\0" + bytes(min(255, 4 * abs(x - y)) for x, y in zip(ra[r], rb[r])) for r in range(h))
        def chunk(t, d):
            return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
        with open(out_png, "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
        return True
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def slug(scene):
    return scene.replace("/", "__")


def nonstatic_set():
    """The frames that are not static for shading: shutter-scenes.md's open-shutter rows (T015), oracle/nonstatic-scenes.txt (T095), and any scene
    with an open shutter and a motion block (a scene added after the T015 inventory, for instance by a master sync)."""
    out = set()
    md = os.path.join(oracle.SPEC, "shutter-scenes.md")
    if os.path.exists(md):
        for line in open(md):
            m = re.match(r"\| (\S+\.rib) \| (\w+) \| [^|]+ \| (yes)?", line)
            if m and m.group(3):
                out.add(m.group(1))
    lst = os.path.join(oracle.ORACLE_DIR, "nonstatic-scenes.txt")
    if os.path.exists(lst):
        out |= set(oracle.read_list(lst))
    return out


def opens_shutter_with_motion(scene):
    try:
        with open(os.path.join(ROOT, scene), errors="replace") as f:
            code = oracle.strip_comments(f.read())
    except OSError:
        return False
    m = re.search(r"^\s*Shutter\s+([-0-9.eE+]+)\s+([-0-9.eE+]+)", code, re.M)
    return bool(m) and float(m.group(1)) != float(m.group(2)) and re.search(r"^\s*MotionBegin", code, re.M) is not None


def propose(scene, kind, cls, nonstatic, tests):
    """(reason, action) from the closed lists of contracts/lineup.md; the maintainer approves or changes each row."""
    base = os.path.basename(scene)
    if cls == "unchanged":
        return "", "keep"
    if cls == "within noise":
        return "NOISE", "keep"
    has_ref = any(n.startswith("Visual_") for n, _ in tests)
    # a test that asserts hand-computed or recorded pixel values (the probes) relied on raytrace as shading ground truth (US5 scenario 3, Q17)
    probe = any(re.search(r"Probe|_x\d+y\d+$", n) for n, _ in tests)
    if kind == "zbuffer":
        return "FINDING", "finding"  # RQ5: a zbuffer image never moves
    if kind == "reyes":
        moving = scene in nonstatic or opens_shutter_with_motion(scene)
        return ("TIME", "re-render" if has_ref else "keep") if moving else ("FINDING", "finding")
    if base.startswith("sit_row3"):
        return "CELL", "pin hits"
    if probe and kind == "raytrace" and "emittermotion" not in base:
        return "CELL", "shading rate"
    if "emittermotion" in base or scene in nonstatic:
        return "TIME", "re-render" if has_ref else "keep"
    if base.startswith("gi-") or "/gi_" in scene or "irradiance" in base or "occlusion" in base:
        return "GIBATCH", "re-render" if has_ref else "keep"
    return "CELL", "re-render" if has_ref else "keep"


def one_scene(build, scene, images, timeout):
    d = os.path.join(images, slug(scene))
    before = render(scene, "hits", False, os.path.join(d, "before"), timeout)
    after = render(scene, "cells", False, os.path.join(d, "after"), timeout)
    row = {"scene": scene, "before": before, "after": after, "diff": None, "noise": None}
    if before["files"] == after["files"] and before["status"] == after["status"]:
        row["class"] = "unchanged"
        shutil.rmtree(d, ignore_errors=True)  # nothing to keep for an unchanged row
        return row
    diffs = []
    for name in sorted(set(before["files"]) | set(after["files"])):
        if name.lower().endswith((".tif", ".tiff")) and name in before["files"] and name in after["files"]:
            v = block_diff(build, os.path.join(d, "before", name), os.path.join(d, "after", name))
            if v is not None:
                diffs.append(v)
    row["diff"] = max(diffs, key=mag) if diffs else None
    # the scene's own noise: the "after" render reseeded
    seeded = render(scene, "cells", True, os.path.join(d, "seed1"), timeout)
    noise = []
    for name in sorted(after["files"]):
        if name.lower().endswith((".tif", ".tiff")) and name in seeded["files"]:
            if seeded["files"][name] == after["files"][name]:
                noise.append(0.0)
            else:
                v = block_diff(build, os.path.join(d, "after", name), os.path.join(d, "seed1", name))
                if v is not None:
                    noise.append(v)
    row["noise"] = max(noise, key=mag) if noise else None
    if row["diff"] is not None and row["noise"] is not None and mag(row["noise"]) > 0 and mag(row["diff"]) <= mag(row["noise"]):
        row["class"] = "within noise"
    else:
        row["class"] = "changed"
    # Only the difference maps of the changed rows are kept until approval (contracts/lineup.md, Q20)
    row["maps"] = []
    if row["class"] == "changed":
        maps = os.path.join(MAPS_DIR, slug(scene))
        os.makedirs(maps, exist_ok=True)
        for name in sorted(before["files"]):
            if name.lower().endswith((".tif", ".tiff")) and name in after["files"] and before["files"][name] != after["files"][name]:
                out = os.path.join(maps, os.path.splitext(os.path.basename(name))[0] + "-diff4x.png")
                if difference_map(os.path.join(d, "before", name), os.path.join(d, "after", name), out):
                    row["maps"].append(os.path.relpath(out, oracle.SPEC) if os.path.commonpath([out, oracle.SPEC]) == oracle.SPEC else out)
    shutil.rmtree(d, ignore_errors=True)
    return row


def write_table(out, rows, named):
    nonstatic = nonstatic_set()
    counts = {}
    with open(out, "w") as f:
        f.write("# The reference line-up of spec 054 (T124, contracts/lineup.md)\n\n")
        f.write("Generated by `tools/lineup.py` (platform %s, the merged tree, `-t:1`). \"before\" is the same binary with `Option \"shadingrate\" \"camerahits\" [\"hits\"]` prepended "
                "(byte-identical to the starting tree by the oracle's case B since Phase 1; Q15 closed), \"after\" with `[\"cells\"]`. `diff` is the visual suite's 8 x 8 block-average "
                "difference (max block, 0 to 255 for 8-bit images, depth units for a depth TIFF) between the two; `noise` the same metric between \"after\" and \"after\" reseeded "
                "(`Option \"sampling\" \"int seed\" [1]`). Reason and action are **proposals** for the maintainer (T127).\n\n" % oracle.PLATFORM)
        f.write("| scene | hider | class | diff | noise | tests (threshold) | reason | action | map |\n|---|---|---|---|---|---|---|---|---|\n")
        for r in rows:
            kind = oracle.classify(r["scene"])
            tests = named.get(r["scene"], [])
            reason, action = propose(r["scene"], kind, r["class"], nonstatic, tests)
            counts.setdefault(r["class"], 0)
            counts[r["class"]] += 1
            counts.setdefault("reason " + (reason or "-"), 0)
            counts["reason " + (reason or "-")] += 1
            tdesc = ", ".join("%s (%s)" % (n, ("%g" % t) if t is not None else "-") for n, t in sorted(set(tests))[:6])
            if len(set(tests)) > 6:
                tdesc += ", ... (%d tests)" % len(set(tests))
            status = "" if r["before"]["status"] == r["after"]["status"] == "exit 0" else " [%s / %s]" % (r["before"]["status"], r["after"]["status"])
            f.write("| %s%s | %s | %s | %s | %s | %s | %s | %s | %s |\n" % (r["scene"], status, kind, r["class"],
                                                                     r.get("diff_text") or fmt(r.get("diff")), r.get("noise_text") or fmt(r.get("noise")), tdesc, reason, action,
                                                                     " ".join(r.get("maps", [])) or "-"))
        f.write("\n## Counts\n\n")
        for k in sorted(counts):
            f.write("- %s: %d\n" % (k, counts[k]))
    print("wrote %s: %s" % (out, ", ".join("%s %d" % (k, v) for k, v in sorted(counts.items()) if not k.startswith("reason"))))


def rewrite(build, args):
    """Read the rows of an existing table back (scene, status, class, diff, noise, maps) and write it again with today's tests, reasons and actions."""
    named = tests_by_scene(build)
    rows = []
    for line in open(args.out):
        c = [x.strip() for x in line.split("|")]
        if len(c) < 11 or not c[1].endswith(("rib", "]")) or c[1] == "scene":
            continue
        m = re.match(r"(\S+)(?: \[(.*) / (.*)\])?$", c[1])
        st = (m.group(2) or "exit 0", m.group(3) or "exit 0")
        rows.append({"scene": m.group(1), "class": c[3], "before": {"status": st[0]}, "after": {"status": st[1]},
                     "diff_text": c[4], "noise_text": c[5], "maps": [] if c[9] == "-" else c[9].split()})
    write_table(args.out, rows, named)
    return 0

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build")
    ap.add_argument("--images")
    ap.add_argument("--out", default=os.path.join(oracle.SPEC, "lineup.md"))
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--scenes")
    ap.add_argument("--sample", type=int)
    ap.add_argument("--timeout", type=int, default=1800)
    ap.add_argument("--self-test")
    ap.add_argument("--rewrite", action="store_true", help="recompute the tests, reasons and actions of an existing --out table (no render)")
    ap.add_argument("--maps", help="the directory of the difference maps (default specs/054-shading-rate-all-hiders/lineup-maps)")
    args = ap.parse_args()
    global MAPS_DIR
    if args.maps:
        MAPS_DIR = os.path.abspath(args.maps)
    if args.jobs > 2:
        print("lineup.py: at most 2 renders at once", file=sys.stderr)
        return 2
    build = os.path.abspath(args.build)
    oracle.BUILD = build
    if args.rewrite:
        return rewrite(build, args)
    images = os.path.abspath(args.images) if args.images else tempfile.mkdtemp(prefix="054-lineup-images-")
    if os.path.commonpath([images, build]) == build:
        print("lineup.py: refusing an image directory inside the build tree: %s" % images, file=sys.stderr)
        return 2
    if os.path.exists(images) and os.listdir(images) and not os.path.exists(os.path.join(images, "MANIFEST")):
        print("lineup.py: %s exists, is not empty and is not one of the tool's (no MANIFEST)" % images, file=sys.stderr)
        return 2
    os.makedirs(images, exist_ok=True)
    with open(os.path.join(images, "MANIFEST"), "w") as f:
        f.write("lineup.py image directory (spec 054, T124): the before, after and reseeded renders of the changed rows; delete after the re-render (T135)\n")

    scenes, named = scope(build, args)
    print("lineup.py: %d scenes, images in %s" % (len(scenes), images), flush=True)

    if args.self_test:
        with open(oracle.record_path(args.self_test)) as f:
            rec = json.load(f)
        same = differ = missing = 0
        for s in scenes:
            r = render(s, "hits", False, os.path.join(images, slug(s), "before"), args.timeout)
            old = rec["scenes"].get(s)
            if old is None:
                missing += 1
                print("  NOT IN %s: %s" % (args.self_test, s))
            elif oracle.compare(old, r):
                differ += 1
                print("  DIFF  %s: %s" % (s, oracle.compare(old, r)[:3]))
            else:
                same += 1
        print("self-test: %d of %d 'before' renders equal %s, %d differ, %d not in the record" % (same, len(scenes), args.self_test, differ, missing))
        return 0 if differ == 0 else 1

    nonstatic = nonstatic_set()
    rows = []
    t0 = time.time()
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futs = {ex.submit(one_scene, build, s, images, args.timeout): s for s in scenes}
        for k, fut in enumerate(concurrent.futures.as_completed(futs), 1):
            rows.append(fut.result())
            if k % 25 == 0 or k == len(futs):
                print("  %d/%d scenes, %.0f s" % (k, len(futs), time.time() - t0), flush=True)
    rows.sort(key=lambda r: r["scene"])

    write_table(args.out, rows, named)
    return 0


if __name__ == "__main__":
    sys.exit(main())
