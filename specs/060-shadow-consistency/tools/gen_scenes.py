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
  light     a point light at (0, 0, -d), or a distant light that shines along +z (its position is at infinity on the -z side).
            A light shader's `point from = point(0, 0, -3)` default is a point of the shader's current space, which is CAMERA space while
            it runs: z = -3 there is world z = -8 (the camera is at world z = -5). The fix/276 point-light scenes (unit-less surface_pt_*,
            trans_pt_*) keep that default; every scene the Phase 3 families add says the light's world position in the RIB
            (`"point from" [0 0 -3]`, world space at the LightSource statement), so the geometry of its expected value is the world one.
"Toward" the light is the -z side of the receiver, "away" the +z side.

Cases (one probed pixel each), per hider tag x shader format:
  surface_{pt,sol}_{tow,away}[_u05|_u15|_u10]  (the point light of the unit-less cases is at world z = -8, see above)
        shadow_surface_probe under a flat light: Ci = (s, s, 1/4), s = 1 where the segment from P to the light end meets the
        occluder, else 0 (decision 1 of #286). The unit-less names are the fix/276 probes (occluder at 1.5 for a point light, 0.5
        for a distant one); the _uNN suffix is the occluder's distance in units (0.5, 1.5, 10) for the other distances of SC-001.
        A point light is at -(units + 2) (world) when the occluder is farther than 3 units, else the shader's default (world -8).
  trans_pt_{tow,away}
        shadow_surface_trans_probe, transmission(P, P + L) to a point light at -3: Ci = (t, 0, 1/4), t = 0 blocked, 1 clear
  solarlen_{small,smallaway,short,large}
        shadow_solar_light (a distant light that traces its own shadow) summed by shadow_sumcl_surface: Ci = (c, c, c), c = 0 where
        the occluder is toward the light inside the scene, else 1. small: a scene 0.35 across, occluder 0.2 toward; smallaway:
        the same 0.2 away (the far-side control); short: a scene 1.5 across, an axis 0.1 long, occluder 0.6 toward; large: the
        repro scene (receiver 3, occluder 1.5 toward)
Shadow060_* families (Phase 3, one probed pixel each; tag raytrace or reyes, format rslo or slo, unless said otherwise):
  offset_{far,origin,mid}     shadow_offset_light (a light calling shadow("raytrace", Ps + 0.5 * normalize(N))): the origin moves, the far end does not
  volume_ext_{tow,away}       an Exterior volume shader's illuminance calls a traced shadow(): the ray ends at the light's position
  volume_side                 a surface's traced shadow() leaves into the Interior side (toward the light): the Interior fog attenuates it, not the Exterior's
  area_half                   a bound area light, an occluder over half the emitter: the surface's traced calls end at the sampled emitter points
  distant_{small,big}_{tow,away}  a distant light seen from a receiver at two scales of the scene (0.2 and 150 units from the receiver)
  footprint_edge              a light-side and a surface-side traced shadow with many samples over one occluder edge agree (channel 0 is their difference)
  maxdepth_{surface,light}    Option "trace" "maxdepth" 0: a traced shadow() answers 0 from a surface and from a light
  mix_<case>_<dir>            surface_{pt,sol}_{tow,away} with the lights and the receiver in different formats (the directories mix-slolight, mix-rslolight)
Phase 4 (US2, FR-008 to FR-011, #274), one probed pixel each; tags raytrace, reyes, zbuffer (the volume ones raytrace and reyes), formats rslo and slo:
  solarcone_<case>            shadow_cone_light (solar(dir, angle), or solar() with form 1, traced or not) over shadow_cone_surface (illuminance(P, Nf, PI/2),
                              Ci = sum of Cl * max(0, Nf . L)), the sumcl receiver for the whole-sphere cases, or shadow_cone_twoloop (two loops of different
                              cones, GitHub #273); the expected value is computed from the five rules of contracts/solar.md (solar_direction() below)
  solarcone_vol_p{,i}_{tow,away}  an Exterior volume's illuminance(P) runs a traced solar() / solar(axis, PI): the axis-less form passes N = (0, 0, 1) and a
                              whole-sphere cone, so L is rule 4's (0, 0, -1) * D_w
  solarcone_vol_n{,0}_{tow,away}  the cone form illuminance(P, N, PI/2) of an Exterior volume reads the step's global N, exactly zero: rule 2, L is the axis
                              (the placeholder (0, 0, 1) for solar()), on all three hiders (vol_n0_tow puts the occluder 8 units toward the light, behind the camera)
  mix_solarcone_<case>        the same cases with the lights and the receiver in different formats (the directories mix-slolight, mix-rslolight)
Phase 5 (US3, FR-012 to FR-018, decisions 2 and 4), one probed pixel each unless it is a pair (two renders compared by tests/shadow/test_pixel_pair.cpp); tags raytrace and
reyes, formats rslo and slo:
  params_accept_{trace,map}   shadow_params_probe: one call naming every parameter of Table 15.2 and transmission(), one- and colour-form, traced or against a map; no "Unknown parameter"
  params_maxdist              the ray ends before the occluder: not shadowed
  params_samplebase{0,1}, params_samplecone{0,1}   the two scenes of a pair differ only in the value: the images differ (a footprint, a cone)
  tracebias_c{0,100}_a{def,2}  a traced shadow_bias_probe: the call's "bias" never reaches the ray, Attribute "trace" "bias" does
  tracebias_map_c{001,100}     the same call against a shadow map: "bias" is the depth bias of the comparison
  sblur_{A,B,C,D}              a map lookup at a shadow edge with "blur" and/or "sblur" "tblur": A = B and C = D byte for byte, E (the control shader, no sblur/tblur) at its starting-tree value
  four_map                     the four-point map form equals the one-point form on its own corners (channel 0 = channel 1 at every pixel)
  four_{centroid,extent}       shadow_four_probe: a traced four-point call, the centroid as the origin, the extent as the footprint (points in world space)
  four_light_{centroid,extent}, four_maxdepth_{surface,light}   the same from a light, and at Option "trace" "maxdepth" 0
A map scene is two frames: frame 1 renders a "zfile" display from the light and MakeShadow reads it (the zfile driver writes a strip TIFF; a "shadow" display's tiled file is
GitHub #256's), frame 2 is the probe.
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
OUT_CMAKE_060 = os.path.join(ROOT, "tests", "shadow", "shadow060-probes.cmake")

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
    if d == 3.0:  # the shader's own default: camera-space z = -3, which is world z = -8; see the header
        return 'LightSource "shadow_flat_point" 1'
    return 'LightSource "shadow_flat_point" 1 "point from" [0 0 %s]' % fmt(-d)


LIGHT3 = 'LightSource "%s" 1 "point from" [0 0 -3]'  # a point light at world (0, 0, -3), by the RIB parameter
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


# ---------------------------------------------------------------------------------------------------------------------------
# The Shadow060_* families (Phase 3)
# ---------------------------------------------------------------------------------------------------------------------------
OCC_ATTRS = (
    '    Attribute "visibility" "int camera" [0]\n'
    '    Attribute "visibility" "int transmission" [1]\n'
    '    Attribute "visibility" "string transmission" ["opaque"]\n'
)


def occluder_block(z, radius=30.0, xmin=None):
    """A camera-invisible, transmission-visible, opaque occluder: a disk of `radius` at z, or (xmin given) a half-plane x >= xmin at z."""
    if xmin is None:
        geometry = "    Translate 0 0 %s\n    Disk 0 %s 360\n" % (fmt(z), fmt(radius))
    else:
        geometry = "    Polygon \"P\" [%s -50 %s  50 -50 %s  50 50 %s  %s 50 %s]\n" % (fmt(xmin), fmt(z), fmt(z), fmt(z), fmt(xmin), fmt(z))
    return "  AttributeBegin\n" + OCC_ATTRS + "    Surface \"matte\"\n" + geometry + "  AttributeEnd\n"


def build_scene(name, tag, form, fov, recv_r, light, surface, blocks, cam=5.0, clip_far=100.0, options=(), receiver_lines=(), recv_polygon=None,
                surface_params="", map_frame=""):
    """A receiver at z = 0 (a disk, or a polygon given as a RIB text), the camera at z = -cam, `blocks` (occluders, targets) before it.
    `surface_params` is the RIB text that follows the receiver's Surface name; `map_frame` (a frame that renders a shadow map and a MakeShadow) puts the
    scene in a second frame, after it."""
    pin = (PIN_HITS_LINE + "\n") if tag == "raytracehits" else ""
    lines = [
        "##RenderMan RIB-Structure 1.0",
        "# Spec 060, written by specs/060-shadow-consistency/tools/gen_scenes.py (do not edit).",
        "version 3.03",
        "Hider \"%s\" \"jitter\" [0]" % hider_of(tag),
    ]
    if pin:
        lines.append(pin.rstrip("\n"))
    lines += [
        "PixelSamples 1 1",
        "PixelFilter \"box\" 1 1",
        "Option \"shaderformat\" \"default\" [\"%s\"]" % form,
        "Option \"limits\" \"numthreads\" [1]",
    ]
    lines += list(options)
    lines += [
        "Quantize \"rgba\" 0 0 0 0",
        "Display \"%s.tif\" \"file\" \"rgba\"" % name,
        "Format 8 8 1",
        "Projection \"perspective\" \"fov\" %s" % fmt(fov),
        "Clipping 0.1 %s" % fmt(clip_far),
        "Translate 0 0 %s" % fmt(cam),
        "WorldBegin",
    ]
    text = "\n".join(lines) + "\n" + "".join(blocks)
    text += "  AttributeBegin\n"
    for l in ([light] if isinstance(light, str) else list(light)):
        text += "    %s\n" % l
    for l in receiver_lines:
        text += "    %s\n" % l
    text += "    Surface \"%s\"%s\n" % (surface, (" " + surface_params) if surface_params else "")
    text += (recv_polygon if recv_polygon is not None else "    Disk 0 %s 360\n" % fmt(recv_r))
    text += "  AttributeEnd\nWorldEnd\n"
    if map_frame:
        # everything from the Hider statement on is the second frame; the lines before it (the structure comments, the version) stay global
        at = text.index("Hider ")
        text = text[:at] + map_frame + "FrameBegin 2\n" + text[at:] + "FrameEnd\n"
    return text


def probe_xy(fov_deg, cam):
    h = cam * math.tan(math.radians(fov_deg) / 2.0)
    return 0.125 * h, 0.125 * h


def crossing_meets_disk(origin, end, z, radius=30.0):
    """Does the segment from origin to end cross the plane z = `z` inside the disk of `radius` about the axis?"""
    (ox, oy, oz), (ex, ey, ez) = origin, end
    if not (min(oz, ez) < z < max(oz, ez)):
        return False
    t = (z - oz) / (ez - oz)
    return math.hypot(ox + t * (ex - ox), oy + t * (ey - oy)) <= radius


TAGS_RR = ["raytrace", "reyes"]
SHADOW060_MIX_DIRS = ["mix-slolight", "mix-rslolight"]


def cases060():
    """[(family, case name, scenes: [(tag, dir name, rib form, scene text builder args...)])]: yields (family, scene name, tag, dir, text, tol, x, y, values)"""
    out = []

    def add(family, base, tags, forms, text_for, tol, values, dirs=None):
        # text_for(name, tag, form) -> RIB text; values: a list of strings after the coordinates (kept as written)
        for tag in tags:
            for form in forms:
                name = "%s_%s_%s" % (base, tag, form)
                out.append((family, name, tag, form if dirs is None else dirs, text_for(name, tag, form), tol, values))

    # offset: the light's argument is Ps + 0.5 * normalize(N) and N is +z for the disk; the light is a point light at (0, 0, -3)
    px, py = probe_xy(30, 5.0)
    for case, z in (("far", -2.75), ("origin", 0.75), ("mid", -1.5)):
        origin = (px, py, 0.5)
        shadowed = crossing_meets_disk(origin, (0.0, 0.0, -3.0), z)
        c = 0.0 if shadowed else 1.0
        add("offset", "offset_%s" % case, TAGS_RR, FORMATS,
            lambda n, t, f, z=z: build_scene(n, t, f, 30, 3, LIGHT3 % "shadow_offset_light", "shadow_sumcl_surface", [occluder_block(z)]),
            "0.000001", [fmt(c), fmt(c), fmt(c)])

    # volume: a traced shadow() inside an Exterior volume shader whose segment ends at a target disk at z = 1 (the ray of the receiver goes along +z)
    target = ("  AttributeBegin\n    Attribute \"visibility\" \"int camera\" [0]\n    Attribute \"visibility\" \"int specular\" [1]\n"
              "    Color [0 0 0]\n    Surface \"constant\"\n    Translate 0 0 1\n    Disk 0 30 360\n  AttributeEnd\n")
    for case, z in (("tow", -1.5), ("away", 1.5)):
        shadowed = crossing_meets_disk((px, py, 1.0), (0.0, 0.0, -3.0), z)
        sv = 1.0 if shadowed else 0.0
        add("volume", "volume_ext_%s" % case, TAGS_RR, FORMATS,
            lambda n, t, f, z=z: build_scene(n, t, f, 30, 3, LIGHT3 % "shadow_flat_point", "shadow_volume_trace_surface", [occluder_block(z), target],
                                             receiver_lines=['Exterior "shadow_volume_probe"']),
            "0.000001", [fmt(sv), fmt(sv), "0.25"])
    # the side rule on the corrected direction: no occluder, a point light 3 units toward -z, the Interior fog (distance 3) on the side the corrected
    # ray leaves into (dot(dir, N) < 0), a much denser Exterior fog on the side the mirrored ray leaves into; the segment ends at the light, the trace bias less
    # the segment runs from the shading point under pixel (4, 4) to the light, so it is a little longer than the 3 units of the axis
    bias, d_int, d_ext = 0.01, 3.0, 0.5
    dist = math.sqrt(3.0 ** 2 + px ** 2 + py ** 2)
    s_int = 1.0 - math.exp(-(dist - bias) / d_int)
    add("volume", "volume_side", TAGS_RR, FORMATS,
        lambda n, t, f: build_scene(n, t, f, 30, 3, LIGHT3 % "shadow_flat_point", "shadow_surface_probe", [],
                                    receiver_lines=['Attribute "trace" "float bias" [%s]' % fmt(bias),
                                                    'Interior "fog" "float distance" [%s] "color background" [0 0 0]' % fmt(d_int),
                                                    'Exterior "fog" "float distance" [%s] "color background" [0 0 0]' % fmt(d_ext)]),
        "0.005", [fmt(round(s_int, 6)), fmt(round(s_int, 6)), "0.25"])

    # area: the emitter z = -3, [-1, 1]^2, facing +z; an occluder over x >= 0 at z = -1.5. A sample at x = sx crosses z = -1.5 at (px + sx) / 2.
    frac = min(1.0, max(0.0, (1.0 + px) / 2.0))
    # the emitter is camera-invisible: at z = -3 it would fill the frame between the camera and the receiver
    emitter = ("  AttributeBegin\n    Attribute \"visibility\" \"int camera\" [0]\n    AreaLightSource \"arealight\" 1 \"float intensity\" [1]\n    Surface \"constant\"\n"
               "    Polygon \"P\" [-1 -1 -3  1 -1 -3  1 1 -3  -1 1 -3] \"N\" [0 0 1  0 0 1  0 0 1  0 0 1]\n  AttributeEnd\n")
    add("area", "area_half", TAGS_RR, FORMATS,
        lambda n, t, f: build_scene(n, t, f, 30, 3, "Illuminate 1 1", "shadow_area_probe", [occluder_block(-1.5, xmin=0.0), emitter],
                                    options=['Option "arealight" "int samples" [256]']),
        "0.15", [fmt(round(frac, 6)), fmt(round(frac, 6)), "1"])

    # distant: a distant light seen from a receiver, the scene 0.2 or 150 units from it
    for scale, (cam, fov, recv, occ_r, units, far) in (("small", (5.0, 2, 0.1, 0.1, 0.2, 100.0)), ("big", (500.0, 30, 200.0, 400.0, 150.0, 2000.0))):
        for side, z in (("tow", -units), ("away", units)):
            qx, qy = probe_xy(fov, cam)
            assert math.hypot(qx, qy) < recv
            shadowed = side == "tow" and math.hypot(qx, qy) <= occ_r
            sv = 1.0 if shadowed else 0.0
            add("distant", "distant_%s_%s" % (scale, side), TAGS_RR, FORMATS,
                lambda n, t, f, z=z, cam=cam, fov=fov, recv=recv, occ_r=occ_r, far=far: build_scene(
                    n, t, f, fov, recv, SOLAR_FLAT, "shadow_surface_probe", [occluder_block(z, occ_r)], cam=cam, clip_far=far),
                "0.000001", [fmt(sv), fmt(sv), "0.25"])

    # footprint: one point light, an occluder over x >= -0.05 at z = -1.5, 1024 samples on both sides; channel 0 is |surface - light|
    add("footprint", "footprint_edge", TAGS_RR, FORMATS,
        lambda n, t, f: build_scene(n, t, f, 30, 3, LIGHT3 % "shadow_footprint_light", "shadow_footprint_probe", [occluder_block(-1.5, xmin=-0.05)]),
        "0.1", ["--channels=0", "0"])

    # maxdepth 0: every traced ray a shadow() makes is refused (the camera's own rays are not): it answers 0 from a surface and from a light
    mdopt = ['Option "trace" "int maxdepth" [0]']
    add("maxdepth", "maxdepth_surface", TAGS_RR, FORMATS,
        lambda n, t, f: build_scene(n, t, f, 30, 3, LIGHT3 % "shadow_flat_point", "shadow_surface_probe", [occluder_block(-1.5)], options=mdopt),
        "0.000001", ["0", "0", "0.25"])
    add("maxdepth", "maxdepth_light", TAGS_RR, FORMATS,
        lambda n, t, f: build_scene(n, t, f, 30, 3, SOLAR_TRACED, "shadow_sumcl_surface", [occluder_block(-0.5)], options=mdopt),
        "0.000001", ["1", "1", "1"])

    # mix: the fix/276 surface cases with the lights and the receiver in different formats; the scene's own format option is "rslo"
    for lk, light, d in (("pt", point_light(3.0), 3.0), ("sol", SOLAR_FLAT, None)):
        for side in ("tow", "away"):
            units = DEFAULT_UNITS[lk]
            z = -units if side == "tow" else units
            end = (0.0, 0.0, -d) if d else None
            hit = segment_meets_disk(probe_point(30, 3), end, z, 30)
            sv = 1.0 if hit else 0.0
            for dirname in SHADOW060_MIX_DIRS:
                add("mix", "mix_surface_%s_%s" % (lk, side), TAGS_RR, [dirname],
                    lambda n, t, f, z=z, light=light: build_scene(n, t, "rslo", 30, 3, light, "shadow_surface_probe", [occluder_block(z)]),
                    "0.000001", [fmt(sv), fmt(sv), "0.25"], dirs=dirname)

    # solarcone (Phase 4): the cone and the length of L inside solar, camera hiders raytrace, reyes and zbuffer; the mixed-format subset in two directories
    for (case, light, surface, occ_z, expect) in cone_cases():
        blocks = [occluder_block(occ_z)] if occ_z is not None else []
        values = ["%.6f" % v for v in expect]
        add("solarcone", "solarcone_%s" % case, ["raytrace", "reyes", "zbuffer"], FORMATS,
            lambda n, t, f, light=light, surface=surface, blocks=blocks: build_scene(n, t, f, 30, 3, light, surface, blocks), "0.00002", values)
        if case in MIX_CONE_CASES:
            for dirname in SHADOW060_MIX_DIRS:
                add("mix_solarcone", "mix_solarcone_%s" % case, TAGS_RR, [dirname],
                    lambda n, t, f, light=light, surface=surface, blocks=blocks: build_scene(n, t, "rslo", 30, 3, light, surface, blocks),
                    "0.00002", values, dirs=dirname)
    # the Exterior volume step: illuminance(P) passes N = (0, 0, 1) and the whole-sphere cone (both backends), so solar() and solar(axis, PI) are rule 4's
    # (0, 0, -1) and the traced ray runs from the segment's end point (z = 1) toward +z
    px, py = probe_xy(30, 5.0)
    target = ("  AttributeBegin\n    Attribute \"visibility\" \"int camera\" [0]\n    Attribute \"visibility\" \"int specular\" [1]\n"
              "    Color [0 0 0]\n    Surface \"constant\"\n    Translate 0 0 1\n    Disk 0 30 360\n  AttributeEnd\n")
    for name, light, axis, angle in (("vol_p", cone_light((0, 0, 1), 0.0, 1, 1), None, 0.0), ("vol_pi", cone_light((0, 0, 1), PI_F, 0, 1), (0, 0, 1), PI_F)):
        u = solar_direction(axis, angle, (0.0, 0.0, 1.0), True)
        for side, z in (("tow", -1.5), ("away", 1.5)):
            c = traced_cl((px, py, 1.0), u, z)
            add("solarcone", "solarcone_%s_%s" % (name, side), TAGS_RR, FORMATS,
                lambda n, t, f, z=z, light=light: build_scene(n, t, f, 30, 3, light, "shadow_volume_trace_surface", [occluder_block(z), target],
                                                              receiver_lines=['Exterior "shadow_cone_volume"']),
                "0.00002", ["%.6f" % c, "%.6f" % c, "0.25"])
    # the cone form illuminance(P, N, PI / 2) of a volume shader reads the step's global N, which is exactly zero: rule 2, L is the axis (the placeholder
    # (0, 0, 1) for solar()), whatever the angle; the traced ray runs from the segment's end point (z = 1) along -u. All three camera hiders, both formats
    for name, light, axis, angle, cases_z in (
            ("vol_n", cone_light((0, 0, 1), PI_F, 0, 1), (0, 0, 1), PI_F, (("tow", -1.5), ("away", 1.5))),
            ("vol_n0", cone_light((0, 0, 1), 0.0, 1, 1), None, 0.0, (("tow", -8.0), ("away", 1.5)))):
        u = solar_direction(axis, angle, (0.0, 0.0, 0.0), False)
        for side, z in cases_z:
            c = traced_cl((px, py, 1.0), u, z)
            add("solarcone", "solarcone_%s_%s" % (name, side), ["raytrace", "reyes", "zbuffer"], FORMATS,
                lambda n, t, f, z=z, light=light: build_scene(n, t, f, 30, 3, light, "shadow_volume_trace_surface", [occluder_block(z), target],
                                                              receiver_lines=['Exterior "shadow_cone_volume_n"']),
                "0.00002", ["%.6f" % c, "%.6f" % c, "0.25"])
    return out


# ---------------------------------------------------------------------------------------------------------------------------
# The Shadow060_solarcone_* families (Phase 4): the direction of L inside solar, from the five rules of contracts/solar.md
# ---------------------------------------------------------------------------------------------------------------------------
PI_F = 3.14159265  # the float PI of an RSL shader and of a RIB value: >= PI of the rule
HALF_PI = math.pi / 2
FAR = 1000.0  # a far end beyond every occluder of these scenes (D_w is about 85 or more; the occluders are within 8 units)
FACING = (0.0, 0.0, -1.0)  # the receiver's Nf: the disk faces the camera, which looks along +z


def v_norm(v):
    n = math.sqrt(sum(c * c for c in v))
    return tuple(c / n for c in v)


def v_dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def solar_direction(axis, angle, ns, whole_sphere):
    """The unit direction u of L inside solar(axis, angle) (axis None: solar()), by the five rules; ns is the receiver's illuminance axis (a zero vector: a volume step)."""
    if axis is None or all(c == 0 for c in axis):
        a, angle = (0.0, 0.0, 1.0), PI_F  # solar() and a zero-length axis: a cone of PI about the placeholder axis
    else:
        a = v_norm(axis)
    if angle <= 0:
        return a  # rule 1
    if all(c == 0 for c in ns):
        return a  # rule 2
    if whole_sphere and angle < PI_F:
        return a  # rule 3
    t = tuple(-c for c in v_norm(ns))
    if angle >= PI_F:
        return t  # rule 4
    cos_at = max(-1.0, min(1.0, v_dot(a, t)))
    if math.acos(cos_at) <= angle:
        return t  # rule 5, t inside the cone
    p = tuple(tc - cos_at * ac for tc, ac in zip(t, a))
    if math.sqrt(v_dot(p, p)) < 1e-9:
        return a  # t = -a: no great circle
    p = v_norm(p)
    return tuple(math.cos(angle) * ac + math.sin(angle) * pc for ac, pc in zip(a, p))


def cone_light(dir_, angle, form=0, traced=0):
    return ('LightSource "shadow_cone_light" 1 "vector dir" [%s %s %s] "float angle" [%s] "float form" [%d] "float traced" [%d]'
            % (fmt(dir_[0]), fmt(dir_[1]), fmt(dir_[2]), "%.8g" % angle, form, traced))


def traced_cl(origin, u, occ_z):
    """Cl of shadow_cone_light with traced 1: 1 - shadow, the ray from origin to origin - u * FAR against the occluder disk at occ_z (None: no occluder)"""
    if occ_z is None:
        return 1.0
    end = tuple(p - FAR * c for p, c in zip(origin, u))
    return 0.0 if crossing_meets_disk(origin, end, occ_z) else 1.0


def cone_cases():
    """[(case, light statement, receiver surface, occluder z or None, expected values)] for the solarcone and mix_solarcone cases"""
    px, py = probe_xy(30, 5.0)
    P = (px, py, 0.0)
    out = []

    def surface_case(name, dir_, angle, form=0, traced=0, occ_z=None):
        axis = None if form == 1 else dir_
        u = solar_direction(axis, angle, FACING, False)
        weight = max(0.0, v_dot((0.0, 0.0, 1.0), u))  # Nf . normalize(-L) = dot(t, u), t = +z for the receiver facing -z
        c = (traced_cl(P, u, occ_z) if traced else 1.0) * weight
        out.append((name, cone_light(dir_, angle, form, traced), "shadow_cone_surface", occ_z, (c, c, c)))

    # SC-002 and the cone: a flat light over the hemisphere receiver (weights from the rules)
    surface_case("perp_0", (1, 0, 0), 0.0)
    surface_case("perp_pi", (1, 0, 0), PI_F)
    surface_case("perp_mid60", (1, 0, 0), math.pi / 3)
    surface_case("perp_mid30", (1, 0, 0), math.pi / 6)
    surface_case("inside_0", (0.5, 0, 0.8660254), 0.0)
    surface_case("inside_mid", (0.5, 0, 0.8660254), math.pi / 3)
    surface_case("behind_0", (0, 0, -1), 0.0)
    surface_case("behind_pi", (0, 0, -1), PI_F)
    surface_case("behind_mid", (0, 0, -1), HALF_PI)
    surface_case("zeroaxis", (0, 0, 0), 0.0)
    surface_case("noargs", (0, 0, 1), 0.0, form=1)
    # the light's own traced shadow ends past the bound along -u (US2-3): the occluder 8 units toward the light (behind the camera), or on the far side
    surface_case("noargs_tow", (0, 0, 1), 0.0, form=1, traced=1, occ_z=-8.0)
    surface_case("noargs_away", (0, 0, 1), 0.0, form=1, traced=1, occ_z=1.5)
    surface_case("zeroaxis_tow", (0, 0, 0), 0.0, traced=1, occ_z=-8.0)
    surface_case("pi_tow", (0, 0, 1), PI_F, traced=1, occ_z=-1.5)
    surface_case("pi_away", (0, 0, 1), PI_F, traced=1, occ_z=1.5)
    surface_case("pi_behind_tow", (0, 0, -1), PI_F, traced=1, occ_z=-1.5)
    surface_case("pi_behind_away", (0, 0, -1), PI_F, traced=1, occ_z=1.5)
    # whole-sphere receivers (the axis-less illuminance(P): N = (0, 0, 1), costheta -1): angle < PI is the axis, PI is (0, 0, -1)
    for name, angle, z in (("wsphere_mid", math.pi / 3, -1.0), ("wsphere_pi_tow", PI_F, -1.0), ("wsphere_pi_away", PI_F, 1.0)):
        dir_ = (0.0, 0.6, 0.8)
        c = traced_cl(P, solar_direction(dir_, angle, (0.0, 0.0, 1.0), True), z)
        out.append((name, cone_light(dir_, angle, 0, 1), "shadow_sumcl_surface", z, (c, c, c)))
    # GitHub #273: two loops, cone PI/4 (loop A, lit when t is within it) and PI (loop B, the whole sphere); the traced light's ray follows the direction each
    # loop's own cone makes
    dir_, angle, z = (1.0, 0.0, 0.0), math.pi / 3, -1.0
    ua = solar_direction(dir_, angle, FACING, False)
    a_lit = v_dot((0.0, 0.0, 1.0), ua) >= math.cos(math.pi / 4)
    ca = traced_cl(P, ua, z) if a_lit else 0.0
    cb = traced_cl(P, solar_direction(dir_, angle, FACING, True), z)
    out.append(("twoloop", cone_light(dir_, angle, 0, 1), "shadow_cone_twoloop", z, (ca, cb, 0.25 if a_lit else 0.0)))
    return out


MIX_CONE_CASES = ("perp_pi", "perp_mid60", "perp_mid30", "behind_pi", "wsphere_mid", "wsphere_pi_tow", "twoloop")



# ---------------------------------------------------------------------------------------------------------------------------
# The Shadow060_params, tracebias, sblur and four families (Phase 5, US3): every standard parameter and every form is accepted
# ---------------------------------------------------------------------------------------------------------------------------
PX, PY = probe_xy(30, 5.0)  # the shading point under pixel (4, 4) of an 8 x 8 frame at 30 degrees, camera 5 units away: x = y = 0.1675
LIGHT_Z = -3.0              # the point light of LIGHT3 and the camera of every shadow map, in world space
OCC_Z = -1.5                # the occluder: halfway between the receiver and the light


def map_frame_text(mapname, xmin=None, radius=30.0, z=OCC_Z):
    """The frame that renders the shadow map of a scene (seen from the light, looking along +z, a 90 degree view of 64 x 64 samples) and the MakeShadow that
    reads it. The occluder is the camera-visible half plane x >= xmin (or a disk of `radius`) at depth z; the receiver is not in the map. The depth file is
    named .tif: the zfile driver writes a strip TIFF (a "shadow" display writes the tiled one that GitHub #256 reports scanline errors on, errors that make
    orender exit non-zero) and a name MakeShadow does not recognise (a .z, GitHub #265) is refused. Phase 8 reads both of those."""
    if xmin is None:
        geometry = "    Translate 0 0 %s\n    Disk 0 %s 360\n" % (fmt(z), fmt(radius))
    else:
        geometry = "    Polygon \"P\" [%s -50 %s  50 -50 %s  50 50 %s  %s 50 %s]\n" % (fmt(xmin), fmt(z), fmt(z), fmt(z), fmt(xmin), fmt(z))
    return (
        "FrameBegin 1\n"
        "  Format 64 64 1\n"
        "  PixelSamples 1 1\n"
        "  PixelFilter \"box\" 1 1\n"
        "  Display \"%s.tif\" \"zfile\" \"z\"\n"
        "  Projection \"perspective\" \"fov\" 90\n"
        "  Clipping 0.1 100\n"
        "  Translate 0 0 %s\n"
        "  WorldBegin\n"
        "  AttributeBegin\n"
        "    Surface \"matte\"\n"
        "%s"
        "  AttributeEnd\n"
        "  WorldEnd\n"
        "FrameEnd\n"
        "MakeShadow \"%s.tif\" \"%s.sm\"\n"
    ) % (mapname, fmt(-LIGHT_Z), geometry, mapname, mapname)


def cases060_p5():
    """[(family, scene name, tag, directory name, RIB text)] and the CMake lines of the tests (probes and pairs) for the Phase 5 families."""
    scenes = []
    cmake = []

    def scene(family, base, tag, form, text_for):
        name = "%s_%s_%s" % (base, tag, form)
        scenes.append((family, name, tag, form, text_for(name, tag, form)))
        return name

    def probe(family, base, tag, form, tol, values, noerr=True):
        name = "%s_%s_%s" % (base, tag, form)
        cmake.append("shadow060_probe(%s Shadow060_%s %s %s %s 4 4 %s%s)" % (family, name, name, form, tol, " ".join(values), " NOERR" if noerr else ""))

    def pair(family, test, mode, a, b, form, flags=""):
        cmake.append("shadow060_pair(%s Shadow060_%s %s %s %s %s%s)" % (family, test, mode, a, b if b else "-", form, (" " + flags) if flags else ""))

    traced_light = LIGHT3 % "shadow_flat_point"

    def traced(family, base, surface, params, blocks, expect, tol="0.000001", options=(), light=traced_light, receiver_lines=()):
        for tag in TAGS_RR:
            for form in FORMATS:
                scene(family, base, tag, form, lambda n, t, f: build_scene(n, t, f, 30, 3, light, surface, blocks, options=options,
                                                                              receiver_lines=receiver_lines, surface_params=params))
                probe(family, base, tag, form, tol, expect)

    # --- params: the whole list at once is accepted (no "Unknown parameter"), and the knobs that have an effect have it
    full = occluder_block(OCC_Z)
    traced("params", "params_accept_trace", "shadow_params_probe", "", [full], ["1", "1", "0.25"])
    for tag in TAGS_RR:
        for form in FORMATS:
            base = "params_accept_map"
            mapname = "%s_%s_%s_map" % (base, tag, form)
            scene("params", base, tag, form, lambda n, t, f, m=mapname: build_scene(
                n, t, f, 30, 3, traced_light, "shadow_params_probe", [], surface_params='"string map" ["%s.sm"]' % m, map_frame=map_frame_text(m)))
            probe("params", base, tag, form, "0.000001", ["1", "1", "0.25"])
    # maxdist 0.5 ends the ray before the occluder (1.67 along it); present meaning, a control
    traced("params", "params_maxdist", "shadow_params_probe", '"float maxdist" [0.5]', [full], ["0", "0", "0.25"])
    # samplebase and samplecone have an effect: two scenes that differ only in the value give different images. The image of a half plane's edge under a ray footprint (the
    # origin jitter of samplebase, or the cone of samplecone) is not a number the geometry of one pixel gives (the pixel is interpolated from the grid's vertices), so the test
    # compares the two renders (test_pixel_pair differ); samples 256 makes every vertex's value an estimate
    half = occluder_block(OCC_Z, xmin=0.05)
    disk = occluder_block(OCC_Z, radius=0.15)
    for tag in TAGS_RR:
        for form in FORMATS:
            for case, blocks, p0, p1 in (("samplebase", [half], '"float samples" [256] "float samplebase" [0]', '"float samples" [256] "float samplebase" [1]'),
                                         ("samplecone", [disk], '"float samples" [256] "float samplebase" [0]', '"float samples" [256] "float samplebase" [0] "float samplecone" [0.1]')):
                ab = []
                for k, params in enumerate((p0, p1)):
                    ab.append(scene("params", "params_%s%d" % (case, k), tag, form, lambda n, t, f, params=params, blocks=blocks: build_scene(
                        n, t, f, 30, 3, traced_light, "shadow_params_probe", blocks, surface_params=params)))
                pair("params", "params_%s_%s_%s" % (case, tag, form), "differ", ab[0], ab[1], form, "NOERR")

    # --- tracebias: a traced call's "bias" has no effect and Attribute "trace" "bias" has (decision 2, FR-014)
    attr2 = ['Attribute "trace" "float bias" [2]']
    for call in ("0", "100"):
        traced("tracebias", "tracebias_c%s_adef" % call, "shadow_bias_probe", '"float cbias" [%s]' % call, [full], ["1", "1", "0.25"])
        # an attribute bias of 2 starts every ray beyond the occluder (at 1.67): not shadowed, whatever the call says
        traced("tracebias", "tracebias_c%s_a2" % call, "shadow_bias_probe", '"float cbias" [%s]' % call, [full], ["0", "0", "0.25"], receiver_lines=attr2)
    # a map call's "bias" is the depth bias of the comparison: 0.01 leaves the receiver (depth 3) behind the occluder (depth 1.5); 100 puts it in front
    for cb, want in (("0.01", "1"), ("100", "0")):
        for tag in TAGS_RR:
            for form in FORMATS:
                base = "tracebias_map_c%s" % cb.replace(".", "")
                mapname = "%s_%s_%s_map" % (base, tag, form)
                scene("tracebias", base, tag, form, lambda n, t, f, m=mapname, cb=cb: build_scene(
                    n, t, f, 30, 3, traced_light, "shadow_bias_probe", [], surface_params='"string map" ["%s.sm"] "float cbias" [%s]' % (m, cb),
                    map_frame=map_frame_text(m)))
                probe("tracebias", base, tag, form, "0.000001", [want, want, "0.25"])

    # --- sblur and tblur: the blur of one direction of a shadow map lookup (the shadow edge, at x = 0.17 on the receiver, runs through the probed point)
    edge_xmin = 0.085
    b = 0.1
    variants = {"A": (b, -1, -1), "B": (0, b, b), "C": (b, 0, 0), "D": (0, -1, -1)}
    for tag in TAGS_RR:
        for form in FORMATS:
            names = {}
            for key, (blur, sb, tb) in variants.items():
                base = "sblur_%s" % key
                mapname = "%s_%s_%s_map" % (base, tag, form)
                names[key] = scene("sblur", base, tag, form, lambda n, t, f, m=mapname, blur=blur, sb=sb, tb=tb: build_scene(
                    n, t, f, 30, 3, traced_light, "shadow_blur_probe", [],
                    surface_params='"string map" ["%s.sm"] "float blur" [%s] "float sblur" [%s] "float tblur" [%s]' % (m, fmt(blur), fmt(sb), fmt(tb)),
                    map_frame=map_frame_text(m, xmin=edge_xmin)))
            pair("sblur", "sblur_eq_%s_%s" % (tag, form), "equal", names["A"], names["B"], form, "NOERR")
            pair("sblur", "sblur_zero_%s_%s" % (tag, form), "equal", names["C"], names["D"], form, "NOERR")
            # the control shader (no "sblur", no "tblur": it runs on the starting tree): its pixel (4, 4) with a blur of 0.1 is the starting tree's, and a blur of 0
            # gives another image (the blur has an effect at this edge). The value is the starting tree's pixel, read from its red run (validation.md, Phase 5)
            ctl = {}
            for key, blur in (("E", b), ("F", 0)):
                base = "sblur_%s" % key
                mapname = "%s_%s_%s_map" % (base, tag, form)
                ctl[key] = scene("sblur", base, tag, form, lambda n, t, f, m=mapname, blur=blur: build_scene(
                    n, t, f, 30, 3, traced_light, "shadow_blur_ctl", [], surface_params='"string map" ["%s.sm"] "float blur" [%s]' % (m, fmt(blur)),
                    map_frame=map_frame_text(m, xmin=edge_xmin)))
            pair("sblur", "sblur_ctl_%s_%s" % (tag, form), "differ", ctl["E"], ctl["F"], form)
            cmake.append("shadow060_probe(sblur Shadow060_sblur_base_%s_%s %s %s %s 4 4 %s)" % (
                tag, form, ctl["E"], form, "0.00001", SBLUR_BASE.get((tag, form), "0.5 0.5 0.25")))


    # --- deprecated (Phase 6, US4, FR-019): the map name "shadow" and "sampleBase" keep working and warn once per shader; the twin shader says "raytrace" and "samplebase"
    for tag in TAGS_RR:
        for form in FORMATS:
            names = {}
            for key, shader in (("dep", "shadow_deprecated_probe"), ("twin", "shadow_deprecated_twin")):
                names[key] = scene("deprecated", "deprecated_%s" % key, tag, form, lambda n, t, f, shader=shader: build_scene(
                    n, t, f, 30, 3, traced_light, shader, [full]))
            cmake.append("shadow060_count(deprecated Shadow060_deprecated_warn_%s_%s %s %s "
                         "\"shadow(\\\"shadow\\\", ...) is deprecated: use \\\"raytrace\\\" (shader shadow_deprecated_probe)\" 1 "
                         "\"\\\"sampleBase\\\" is deprecated: use \\\"samplebase\\\" (shader shadow_deprecated_probe)\" 1)" % (tag, form, names["dep"], form))
            cmake.append("shadow060_count(deprecated Shadow060_deprecated_none_%s_%s %s %s \"deprecated\" 0)" % (tag, form, names["twin"], form))
            pair("deprecated", "deprecated_same_%s_%s" % (tag, form), "equal", names["dep"], names["twin"], form)
            probe("deprecated", "deprecated_dep", tag, form, "0.000001", ["1", "1", "0.25"], noerr=False)

    # --- four: the four-point form
    for tag in TAGS_RR:
        for form in FORMATS:
            base = "four_map"
            mapname = "%s_%s_%s_map" % (base, tag, form)
            n4 = scene("four", base, tag, form, lambda n, t, f, m=mapname: build_scene(
                n, t, f, 30, 3, traced_light, "shadow_four_map_probe", [], surface_params='"string map" ["%s.sm"]' % m,
                map_frame=map_frame_text(m, xmin=edge_xmin)))
            pair("four", "four_map_%s_%s" % (tag, form), "chan01", n4, None, form, "--mixed")
    # The four points are in world space, whatever the shading point is (the pixel is interpolated from the grid's vertices, so a value that depended on the vertex would
    # not be the pixel's): every vertex traces the same rays. The point light is at (0, 0, -3), the occluder the half plane x >= 0.14 at z = -1.5, so a ray from (x, y, 0)
    # crosses its plane at x / 2: blocked where x >= 0.28.
    # The origin of a traced call is the centroid of the four points, not one of them: a rectangle 0.6 wide centred at x = 0.4, whose first corner is at x = 0.1 (not
    # blocked) and whose centroid is at 0.4 (blocked), with samplebase 0 (no origin jitter)
    cent = occluder_block(OCC_Z, xmin=0.14)
    traced("four", "four_centroid", "shadow_four_probe", '"float cx" [0.4] "float cy" [0.17] "float ex" [0.6] "float ey" [0.1] "float samplebase" [0]', [cent], ["1", "1", "1"])
    # The extent of the four points is the origin footprint: a rectangle 0.5 wide centred at x = 0.17 puts the origins uniformly over x = 0.17 +- 0.25, the rays cross at
    # (x + o) / 2, and the fraction blocked is (0.25 - (0.28 - 0.17)) / 0.5
    frac = (0.25 - (0.28 - 0.17)) / 0.5
    traced("four", "four_extent", "shadow_four_probe", '"float cx" [0.17] "float cy" [0.17] "float ex" [0.5] "float samples" [1024]', [cent], [fmt(round(frac, 6))] * 3, tol="0.07")
    # from a light: the same two cases, Cl is 1 - shadow, summed by shadow_sumcl_surface
    def four_light(cx, ex, ey, samplebase):
        return ('LightSource "shadow_four_light" 1 "point from" [0 0 -3] "float cx" [%s] "float cy" [0.17] "float ex" [%s] "float ey" [%s] "float samples" [%s] '
                '"float samplebase" [%s]' % (cx, ex, ey, "1024" if ex == "0.5" else "1", samplebase))
    for tag in TAGS_RR:
        for form in FORMATS:
            for base, light, want, tol in (("four_light_centroid", four_light("0.4", "0.6", "0.1", "0"), "0", "0.000001"),
                                           ("four_light_extent", four_light("0.17", "0.5", "0", "1"), fmt(round(1 - frac, 6)), "0.07")):
                scene("four", base, tag, form, lambda n, t, f, light=light: build_scene(n, t, f, 30, 3, light, "shadow_sumcl_surface", [cent]))
                probe("four", base, tag, form, tol, [want] * 3)
    # Option "trace" "maxdepth" 0: a traced call made at the maximum depth traces nothing and answers 0, from a surface and from a light, float and colour
    mdopt = ['Option "trace" "int maxdepth" [0]']
    traced("four", "four_maxdepth_surface", "shadow_four_probe", '"float cx" [0.4] "float cy" [0.17] "float ex" [0.6] "float ey" [0.1]', [cent], ["0", "0", "0"], options=mdopt)
    for tag in TAGS_RR:
        for form in FORMATS:
            scene("four", "four_maxdepth_light", tag, form, lambda n, t, f: build_scene(
                n, t, f, 30, 3, four_light("0.4", "0.6", "0.1", "0"), "shadow_sumcl_surface", [cent], options=mdopt))
            probe("four", "four_maxdepth_light", tag, form, "0.000001", ["1", "1", "1"])
    # --- still (Phase 7, US5): a frame whose only time-carrying shaders are a builtin's caller has an open shutter and nothing moves, so it is static for shading and is shaded
    # once (it used to be shaded at 17 time strata); the image is the one of the same scene with a closed shutter (a surface's traced shadow() and a light's)
    still = ("Shutter 0 1",)
    traced("still", "still_surface", "shadow_params_probe", "", [full], ["1", "1", "0.25"], options=still)
    for tag in TAGS_RR:
        for form in FORMATS:
            scene("still", "still_light", tag, form, lambda n, t, f: build_scene(
                n, t, f, 30, 3, four_light("0.4", "0.6", "0.1", "0"), "shadow_sumcl_surface", [cent], options=still))
            probe("still", "still_light", tag, form, "0.000001", ["0"] * 3)
    return scenes, cmake


def cases060_p8():
    """[(family, scene name, tag, form, RIB text)] and the CMake lines of the tests for the Phase 8 families (US6): the MakeShadow scenes of GitHub #256 and #265 and
    the same-name scenes of GitHub #104."""
    scenes = []
    cmake = []
    header = ["##RenderMan RIB-Structure 1.0", "# Spec 060, written by specs/060-shadow-consistency/tools/gen_scenes.py (do not edit).", "version 3.03"]
    tags3 = ["raytrace", "reyes", "zbuffer"]

    def depth_frame(tag, display):
        return (
            "FrameBegin 1\n"
            "Hider \"%s\" \"jitter\" [0]\n"
            "Option \"limits\" \"numthreads\" [1]\n"
            "Format 64 64 1\n"
            "PixelSamples 1 1\n"
            "PixelFilter \"box\" 1 1\n"
            "Display \"%s\" \"shadow\" \"z\"\n"
            "Projection \"perspective\" \"fov\" 90\n"
            "Translate 0 -1 5\n"
            "WorldBegin\n"
            "  Polygon \"P\" [-5 0 -5  -5 0 5  5 0 5  5 0 -5]\n"
            "WorldEnd\n"
            "FrameEnd\n"
        ) % (hider_of(tag), display)

    # --- #256: MakeShadow reads the tiled TIFF a "shadow" display writes, and the map equals the one made from a strip copy of the same depth data
    for tag in tags3:
        a = "makeshadow_256_%s" % tag
        b = "makeshadow_256_%s_strip" % tag
        scenes.append(("makeshadow", a, tag, "", "\n".join(header) + "\n" + depth_frame(tag, a + "-depth.tif") + "MakeShadow \"%s-depth.tif\" \"%s-a.shd\"\n" % (a, a)))
        scenes.append(("makeshadow", b, tag, "", "\n".join(header) + "\n" + "MakeShadow \"%s-strip.tif\" \"%s-b.shd\"\n" % (a, a)))
        cmake.append("shadow060_makeshadow(makeshadow Shadow060_%s tiled %s %s %s-depth.tif %s-strip.tif %s-a.shd %s-b.shd - -)" % (a, a, b, a, a, a, a))

    # --- #265: a depth file under a .z name is recognised by its content, by MakeShadow (and the display's own bake) and by otexmake
    for tag in tags3:
        a = "makeshadow_265_%s" % tag
        scenes.append(("makeshadow", a, tag, "", "\n".join(header) + "\n" + depth_frame(tag, a + "-depth.z") + "MakeShadow \"%s-depth.z\" \"%s-a.shd\"\n" % (a, a)))
        cmake.append("shadow060_makeshadow(makeshadow Shadow060_%s suffix %s - %s-depth.z - %s-a.shd - %s-c.shd -)" % (a, a, a, a, a))
    # a file that holds no image keeps the refusal, once, from MakeShadow and from otexmake
    r = "makeshadow_265_refused"
    scenes.append(("makeshadow", r, "none", "", "\n".join(header) + "\n" + "MakeShadow \"makeshadow_265_notimage.z\" \"%s-a.shd\"\n" % r))
    cmake.append("shadow060_makeshadow(makeshadow Shadow060_%s refused %s - - - %s-a.shd - %s-c.shd makeshadow_265_notimage.z)" % (r, r, r, r))

    # --- #104: one file name used by texture() and by shadow(), in both orders, and each alone as the control. The shadow map the scene makes is both a texture and a shadow map.
    for tag in tags3:
        for form in FORMATS:
            names = {}
            for variant, surface in (("ab", "shadow_samename_ab"), ("ba", "shadow_samename_ba"), ("shd", "shadow_samename_shd"), ("tex", "shadow_samename_tex")):
                name = "samename_%s_%s_%s" % (variant, tag, form)
                names[variant] = name
                mapname = name + "_map"
                scenes.append(("samename", name, tag, form, build_scene(name, tag, form, 30, 3, LIGHT3 % "shadow_flat_point", surface, [], surface_params='"string map" ["%s.sm"]' % mapname,
                                                                          map_frame=map_frame_text(mapname))))
            cmake.append("shadow060_pair(samename Shadow060_samename_order_%s_%s equal %s %s %s)" % (tag, form, names["ab"], names["ba"], form))
            cmake.append("shadow060_chaneq(samename Shadow060_samename_shadow_ab_%s_%s %s 0 %s 0 %s)" % (tag, form, names["ab"], names["shd"], form))
            cmake.append("shadow060_chaneq(samename Shadow060_samename_shadow_ba_%s_%s %s 0 %s 0 %s)" % (tag, form, names["ba"], names["shd"], form))
            cmake.append("shadow060_chaneq(samename Shadow060_samename_texture_ab_%s_%s %s 1 %s 1 %s)" % (tag, form, names["ab"], names["tex"], form))
            cmake.append("shadow060_chaneq(samename Shadow060_samename_texture_ba_%s_%s %s 1 %s 1 %s)" % (tag, form, names["ba"], names["tex"], form))
    return scenes, cmake


# The pixel (4, 4) of sblur_A (blur 0.1, sblur and tblur not given) on the starting tree, per hider and format, read from the red run (validation.md)
SBLUR_BASE = {("raytrace", "rslo"): "0.481578 0.481578 0.25", ("raytrace", "slo"): "0.481578 0.481578 0.25",
              ("reyes", "rslo"): "0.199349 0.199349 0.25", ("reyes", "slo"): "0.199349 0.199349 0.25"}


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

    lines060 = [
        "# Spec 060: the Shadow060_* probes (Phase 3 families), written by specs/060-shadow-consistency/tools/gen_scenes.py: do not edit.",
        "# One shadow060_probe(<family> <test> <scene> <directory name> <tolerance> <x> <y> <value>...) per probed pixel; tests/shadow/CMakeLists.txt defines the",
        "# function and the list of families that still wait for their phase behind OPENRENDER_060_RED_TESTS.",
        "",
    ]
    n060 = 0
    for (family, name, tag, dirname, text, tol, values) in cases060():
        files[os.path.join(OUT_SCENES, name + ".rib")] = text
        lines060.append("shadow060_probe(%s Shadow060_%s %s %s %s 4 4 %s)" % (family, name, name, dirname, tol, " ".join(values)))
        n060 += 1
    scenes5, cmake5 = cases060_p5()
    for (family, name, tag, form, text) in scenes5:
        files[os.path.join(OUT_SCENES, name + ".rib")] = text
    lines060 += cmake5
    n060 += len(cmake5)
    scenes8, cmake8 = cases060_p8()
    for (family, name, tag, form, text) in scenes8:
        files[os.path.join(OUT_SCENES, name + ".rib")] = text
    lines060 += cmake8
    n060 += len(cmake8)
    lines060.append("")
    lines060.append("# %d probes and pairs" % n060)
    files[OUT_CMAKE_060] = "\n".join(lines060) + "\n"
    n += n060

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
