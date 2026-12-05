#!/usr/bin/env python3
"""Spec 060 scene generator (tasks.md T022): the receiver-and-occluder probe scenes of the traced shadow() spec.

Writes tests/shadow/scenes/*.rib and tests/shadow/shadow276-probes.cmake (one shadow276_probe() call per probed pixel). The
expected value of every probe pixel is computed here from the scene's geometry (a segment against a disk), never from a render.
The generated files are checked in (CLAUDE.md gotcha 21): a regeneration is diffed.

    python3 -I specs/060-shadow-consistency/tools/gen_scenes.py [--check]

--check writes nothing and exits 1 if a file would change.

Geometry shared by every Shadow276_* scene (world space; the camera sits at z = -5 looking along +z, an 8 x 8 frame, one thread):
  receiver  a disk of radius RECV_R in the plane z = 0, facing the camera, filling the frame; the probed pixel is (4, 4), whose
            centre is 0.125 of the half-window from the middle (the surface point P = (0.125 h, 0.125 h, 0) with
            h = 5 tan(fov / 2); the sign of y does not matter, the occluders are disks centred on the axis)
  occluder  a camera-invisible, transmission-visible, opaque disk of radius OCC_R in the plane z = OCC_Z (the camera sees nothing of it)
  light     a point light at (0, 0, -d), or a distant light that shines along +z (its position is at infinity on the -z side)
"Toward" the light is the -z side of the receiver, "away" the +z side.

Cases (one probed pixel each), per hider tag x shader format:
  surface_{pt,sol}_{tow,away}[_u05|_u15|_u10]
        shadow_surface_probe under a flat light: Ci = (s, s, 1/4), s = 1 where the segment from P to the light end meets the
        occluder, else 0 (decision 1 of #286). The unit-less names are the fix/276 probes (occluder at 1.5 for a point light, 0.5
        for a distant one); the _uNN suffix is the occluder's distance in units (0.5, 1.5, 10) for the other distances of SC-001.
        A point light stands at -3, or at -(units + 2) when the occluder is farther than that.
  trans_pt_{tow,away}
        shadow_surface_trans_probe, transmission(P, P + L) to a point light at -3: Ci = (t, 0, 1/4), t = 0 blocked, 1 clear
  solarlen_{small,smallaway,short,large}
        shadow_solar_light (a distant light that traces its own shadow) summed by shadow_sumcl_surface: Ci = (c, c, c), c = 0 where
        the occluder is toward the light inside the scene, else 1. small: a scene 0.35 across, occluder 0.2 toward; smallaway:
        the same 0.2 away (the far-side control); short: a scene 1.5 across, an axis 0.1 long, occluder 0.6 toward; large: the
        repro scene (receiver 3, occluder 1.5 toward)
Hider tags: raytrace (camerahits "cells", the default), raytracehits (camerahits "hits"), reyes, zbuffer. The 40 fix/276 probes are the
unit-less surface_*, the trans_* and the solarlen_* cases with the tags raytrace and reyes.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
OUT_SCENES = os.path.join(ROOT, "tests", "shadow", "scenes")
OUT_CMAKE = os.path.join(ROOT, "tests", "shadow", "shadow276-probes.cmake")

TAGS = ["raytrace", "raytracehits", "reyes", "zbuffer"]
FORMATS = ["rslo", "slo"]
PIN_HITS_LINE = 'Option "shadingrate" "camerahits" ["hits"]'

files = {}  # path -> text


def hider_of(tag):
    return {"raytrace": "raytrace", "raytracehits": "raytrace", "reyes": "reyes", "zbuffer": "zbuffer"}[tag]


# ---------------------------------------------------------------------------------------------------------------------------
# Expected values from the geometry
# ---------------------------------------------------------------------------------------------------------------------------
def probe_point(fov_deg, recv_r):
    """The receiver point under pixel (4, 4): 0.125 of the half-window from the middle on both axes, at distance 5."""
    h = 5.0 * math.tan(math.radians(fov_deg) / 2.0)
    x = y = 0.125 * h
    assert math.hypot(x, y) < recv_r, "the probed point is outside the receiver"
    return x, y


def segment_meets_disk(p, end, occ_z, occ_r):
    """Does the segment from p (z = 0) to end (a point, or None for 'past every occluder on the -z side') meet the disk?"""
    px, py = p
    if occ_z >= 0:
        return False  # the occluder is on the far side of the receiver (or in its plane): the segment never reaches it
    if end is None:  # a distant light: the ray runs straight toward -z to beyond the world bound, which contains the occluder
        return math.hypot(px, py) <= occ_r
    ez = end[2]
    if not (ez < occ_z < 0):  # the light stands between the receiver and the occluder, or the occluder is past it
        return False
    t = occ_z / ez
    return math.hypot(px + t * (end[0] - px), py + t * (end[1] - py)) <= occ_r


def fmt(v):
    return "%g" % v


# ---------------------------------------------------------------------------------------------------------------------------
# Scenes
# ---------------------------------------------------------------------------------------------------------------------------
def scene_text(name, tag, form, fov, recv_r, occ_r, occ_z, light, surface):
    pin = (PIN_HITS_LINE + "\n") if tag == "raytracehits" else ""
    hider = hider_of(tag)
    return (
        "##RenderMan RIB-Structure 1.0\n"
        "# GitHub #276 and spec 060, written by specs/060-shadow-consistency/tools/gen_scenes.py (do not edit).\n"
        "version 3.03\n"
        "Hider \"%s\" \"jitter\" [0]\n"
        "%s"
        "PixelSamples 1 1\n"
        "PixelFilter \"box\" 1 1\n"
        "Option \"shaderformat\" \"default\" [\"%s\"]\n"
        "Option \"limits\" \"numthreads\" [1]\n"
        "Quantize \"rgba\" 0 0 0 0\n"
        "Display \"%s.tif\" \"file\" \"rgba\"\n"
        "Format 8 8 1\n"
        "Projection \"perspective\" \"fov\" %s\n"
        "Clipping 0.1 100\n"
        "Translate 0 0 5\n"
        "WorldBegin\n"
        "  AttributeBegin\n"
        "    Attribute \"visibility\" \"int camera\" [0]\n"
        "    Attribute \"visibility\" \"int transmission\" [1]\n"
        "    Attribute \"visibility\" \"string transmission\" [\"opaque\"]\n"
        "    Surface \"matte\"\n"
        "    Translate 0 0 %s\n"
        "    Disk 0 %s 360\n"
        "  AttributeEnd\n"
        "  AttributeBegin\n"
        "    %s\n"
        "    Surface \"%s\"\n"
        "    Disk 0 %s 360\n"
        "  AttributeEnd\n"
        "WorldEnd\n"
    ) % (hider, pin, form, name, fmt(fov), fmt(occ_z), fmt(occ_r), light, surface, fmt(recv_r))


def point_light(d):
    if d == 3.0:
        return 'LightSource "shadow_flat_point" 1'
    return 'LightSource "shadow_flat_point" 1 "point from" [0 0 %s]' % fmt(-d)


SOLAR_FLAT = 'LightSource "shadow_flat_solar" 1'
SOLAR_TRACED = 'LightSource "shadow_solar_light" 1'
SOLAR_TRACED_SHORT = 'LightSource "shadow_solar_light" 1 "vector dir" [0 0 0.1]'

DEFAULT_UNITS = {"pt": 1.5, "sol": 0.5}


def cases():
    """[(family, case name, fov, recv_r, occ_r, occ_z, light statement, surface, expected (3 values))]"""
    out = []
    # surface_*: the fix/276 distances (kept names), then the others of 0.5, 1.5 and 10 units
    for lk in ("pt", "sol"):
        for side in ("tow", "away"):
            for units in [DEFAULT_UNITS[lk]] + [u for u in (0.5, 1.5, 10.0) if u != DEFAULT_UNITS[lk]]:
                suffix = "" if units == DEFAULT_UNITS[lk] else "_u%s" % ("%g" % units).replace(".", "")
                z = -units if side == "tow" else units
                d = max(3.0, units + 2.0)
                light = point_light(d) if lk == "pt" else SOLAR_FLAT
                end = (0.0, 0.0, -d) if lk == "pt" else None
                s = 1.0 if segment_meets_disk(probe_point(30, 3), end, z, 30) else 0.0
                out.append(("surface", "surface_%s_%s%s" % (lk, side, suffix), 30, 3, 30, z, light, "shadow_surface_probe", (s, s, 0.25)))
    # trans_*: transmission(P, P + L) to a point light at -3, occluder 1.5 toward or away
    for side, z in (("tow", -1.5), ("away", 1.5)):
        p = probe_point(30, 3)
        blocked = segment_meets_disk(p, (0.0, 0.0, -3.0), z, 30)
        out.append(("trans", "trans_pt_%s" % side, 30, 3, 30, z, point_light(3), "shadow_surface_trans_probe", (0.0 if blocked else 1.0, 0.0, 0.25)))
    # solarlen_*: a distant light tracing its own shadow, summed by a surface
    for name, fov, rr, orr, z, light in (("small", 2, 0.1, 0.1, -0.2, SOLAR_TRACED), ("smallaway", 2, 0.1, 0.1, 0.2, SOLAR_TRACED),
                                         ("short", 8, 0.5, 0.5, -0.6, SOLAR_TRACED_SHORT), ("large", 30, 3, 30, -1.5, SOLAR_TRACED)):
        p = probe_point(fov, rr)
        c = 0.0 if segment_meets_disk(p, None, z, orr) else 1.0
        out.append(("solarlen", "solarlen_%s" % name, fov, rr, orr, z, light, "shadow_sumcl_surface", (c, c, c)))
    return out


def main():
    check = "--check" in sys.argv
    lines = [
        "# Spec 060: the Shadow276_* probes (GitHub #276, decision 1 of #286), written by specs/060-shadow-consistency/tools/gen_scenes.py: do not edit.",
        "# One shadow276_probe(<family> <test> <rib> <format> <v0> <v1> <v2>) per probed pixel; tests/shadow/CMakeLists.txt defines the function and",
        "# the list of families that still wait for their phase behind OPENRENDER_060_RED_TESTS.",
        "",
    ]
    n = 0
    for (family, name, fov, rr, orr, z, light, surface, expect) in cases():
        for tag in TAGS:
            for form in FORMATS:
                scene = "%s_%s_%s" % (name, tag, form)
                files[os.path.join(OUT_SCENES, scene + ".rib")] = scene_text(scene, tag, form, fov, rr, orr, z, light, surface)
                lines.append("shadow276_probe(%s Shadow276_%s %s %s %s %s %s)" % (family, scene, scene, form, fmt(expect[0]), fmt(expect[1]), fmt(expect[2])))
                n += 1
    lines.append("")
    lines.append("# %d probes" % n)
    files[OUT_CMAKE] = "\n".join(lines) + "\n"

    changed = []
    for path, text in sorted(files.items()):
        old = open(path).read() if os.path.exists(path) else None
        if old != text:
            changed.append(path)
            if not check:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w") as f:
                    f.write(text)
    # a scene in the directory that this tool no longer writes is stale
    stale = [os.path.join(OUT_SCENES, f) for f in sorted(os.listdir(OUT_SCENES)) if f.endswith(".rib") and os.path.join(OUT_SCENES, f) not in files] \
        if os.path.isdir(OUT_SCENES) else []
    for path in stale:
        changed.append(path)
        if not check:
            os.remove(path)
    print("%d probes, %d files, %d changed" % (n, len(files), len(changed)))
    return 1 if (check and changed) else 0


if __name__ == "__main__":
    sys.exit(main())
