#!/usr/bin/env python3
"""gen_scenes.py: writes the scenes of tests/rsl2/scenes (spec 044), standard library only, no git.

One scene per probe, hider and shader format. The expected pixel values do not live here: they are hand-computed in
tests/rsl2/rsl2_probe_check.cpp. Every scene writes its image into the working directory of its own test.

  python3 -I specs/044-rsl2-structs-arrays/tools/gen_scenes.py            write the scenes
  python3 -I specs/044-rsl2-structs-arrays/tools/gen_scenes.py --check    exit 1 if a scene on disk differs from what would be written
"""
import argparse
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(ROOT, "tests", "rsl2", "scenes")

HIDERS = ("reyes", "zbuffer", "raytrace")
FORMATS = ("rslo", "slo")
SIZE = 16

# (scene stem, surface, parameter line)
PROBES = (
    ("repair_formal_comma", "repair_formal_comma", ""),
    ("repair_varying_init", "repair_varying_init", ""),
    ("repair_wide_array", "repair_wide_array", ' "float mode" [0]'),
    ("repair_wide_array_control", "repair_wide_array", ' "float mode" [1]'),
)

# Phase 4 (fixed arrays at the RSL 2.0 level), in both formats since Phase 5 (the `.slo` of a layer-1 object was refused until then). (stem, surface, parameter line)
PROBES_P4 = (
    tuple(("array_copy_%d" % m, "array_copy", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("array_compare_%d" % m, "array_compare", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("array_check_%d" % m, "array_check", ' "float mode" [%d]' % m) for m in range(10))
    + (
        ("array_length_fixed", "array_length_fixed", ""),
        ("array_default_ok", "array_default_ok", ""),
        ("rsl1_compare_auto", "rsl1_compare_auto", ""),
        ("rsl1_compare_rsl2", "rsl1_compare_rsl2", ""),
        ("names_function", "names_function", ""),
        ("names_variable", "names_variable", ""),
        ("array_types", "array_types", ""),
    )
)
# the record-count runs of Rsl2_RuntimeErrors: array_check at -t:4, reyes only (the one-thread runs are the scenes above)
PROBES_P4_THREADS = tuple(("array_check_%d_t4" % m, "array_check", ' "float mode" [%d]' % m) for m in range(10))
# Phase 5: the parity pairs, `.rslo` against `.slo` (tests/visual's test_hider_parity reads 8-bit images, so these are 8-bit copies of five probes whose
# batches differ most: a varying array, a uniform array copied to a varying one, a varying comparison, a varying `if` over a bad index, every element type)
PARITY_P5 = (
    ("array_copy_1", "array_copy", ' "float mode" [1]'),
    ("array_copy_2", "array_copy", ' "float mode" [2]'),
    ("array_compare_0", "array_compare", ' "float mode" [0]'),
    ("array_check_6", "array_check", ' "float mode" [6]'),
    ("array_types", "array_types", ""),
)

# Phase 6 (structs, both formats): (stem, surface, parameter line); the mode counts are the number of modes of each shader
PROBES_P6 = (
    tuple(("struct_members_%d" % m, "struct_members", ' "float mode" [%d]' % m) for m in range(2))
    + tuple(("struct_defaults_%d" % m, "struct_defaults", ' "float mode" [%d]' % m) for m in range(5))
    + tuple(("struct_constructor_%d" % m, "struct_constructor", ' "float mode" [%d]' % m) for m in range(5))
    + tuple(("struct_assign_%d" % m, "struct_assign", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("struct_nested_%d" % m, "struct_nested", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("arrow_%d" % m, "arrow", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("struct_compare_%d" % m, "struct_compare", ' "float mode" [%d]' % m) for m in range(7))
    + tuple(("struct_scope_%d" % m, "struct_scope", ' "float mode" [%d]' % m) for m in range(2))
    + (("struct_extern", "struct_extern", ""),)
)
# Phase 6: the parity pairs (8-bit copies, as in Phase 5): a varying member, a varying-condition whole-struct assignment, a varying comparison, a nested
# varying write, a varying constructor value, the `extern` struct
PARITY_P6 = (
    ("struct_members_1", "struct_members", ' "float mode" [1]'),
    ("struct_assign_2", "struct_assign", ' "float mode" [2]'),
    ("struct_compare_3", "struct_compare", ' "float mode" [3]'),
    ("struct_nested_1", "struct_nested", ' "float mode" [1]'),
    ("struct_constructor_3", "struct_constructor", ' "float mode" [3]'),
    ("struct_extern", "struct_extern", ""),
)

# Phase 7 (struct formals and returns, `output` elements, array formals, the builtins of FR-018, both formats): (stem, surface, parameter line)
PROBES_P7 = (
    tuple(("struct_formal_%d" % m, "struct_formal", ' "float mode" [%d]' % m) for m in range(7))
    + tuple(("struct_return_%d" % m, "struct_return", ' "float mode" [%d]' % m) for m in range(5))
    + tuple(("struct_output_element_%d" % m, "struct_output_element", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("array_formal_fixed_%d" % m, "array_formal_fixed", ' "float mode" [%d]' % m) for m in range(3))
    + (("rsl1_formals_auto", "rsl1_formals_auto", ""), ("rsl1_formals_rsl2", "rsl1_formals_rsl2", ""))
)
# the builtin probes bind a displacement shader and a light for displacement() and lightsource() to read
P7_EXTRA = '  Displacement "passes_disp"\n  LightSource "passes_light" 1\n'
PROBES_P7_PASSES = (
    tuple(("passes_member_%d" % m, "passes_member", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("passes_element_%d" % m, "passes_element", ' "float mode" [%d]' % m) for m in range(6))
)
# Phase 7: the parity pairs (8-bit copies): an `output` struct with varying and uniform members, a masked struct write, a masked return, a masked element write,
# a varying array given to a formal, an element as the output of fresnel
PARITY_P7 = (
    ("struct_formal_1", "struct_formal", ' "float mode" [1]'),
    ("struct_formal_5", "struct_formal", ' "float mode" [5]'),
    ("struct_return_4", "struct_return", ' "float mode" [4]'),
    ("struct_output_element_5", "struct_output_element", ' "float mode" [5]'),
    ("array_formal_fixed_1", "array_formal_fixed", ' "float mode" [1]'),
    ("passes_element_0", "passes_element", ' "float mode" [0]'),
)

# Phase 8 (arrays of structs, both formats): (stem, surface, parameter line)
PROBES_P8 = (
    tuple(("struct_arrays_%d" % m, "struct_arrays", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("wide_leaf_%d" % m, "wide_leaf", ' "float mode" [%d]' % m) for m in range(2))
    + tuple(("struct_array_init_%d" % m, "struct_array_init", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("struct_array_compare_%d" % m, "struct_array_compare", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("struct_array_copy_%d" % m, "struct_array_copy", ' "float mode" [%d]' % m) for m in range(6))
    + tuple(("struct_array_actual_%d" % m, "struct_array_actual", ' "float mode" [%d]' % m) for m in range(7))
)
# Phase 8: the parity pairs (8-bit copies): a varying element index with a masked write, the 32-struct leaf, a varying array comparison, a masked element
# copy, a masked `output` struct call, an inner struct as the actual
PARITY_P8 = (
    ("struct_arrays_4", "struct_arrays", ' "float mode" [4]'),
    ("wide_leaf_1", "wide_leaf", ' "float mode" [1]'),
    ("struct_array_compare_2", "struct_array_compare", ' "float mode" [2]'),
    ("struct_array_copy_3", "struct_array_copy", ' "float mode" [3]'),
    ("struct_array_actual_5", "struct_array_actual", ' "float mode" [5]'),
    ("struct_array_actual_6", "struct_array_actual", ' "float mode" [6]'),
)

# Phase 9 (resizable arrays; the `.slo` legs are Phase 10's): (stem, surface, parameter line)
PROBES_P9 = (
    tuple(("array_declare_%d" % m, "array_declare", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("array_push_pop_%d" % m, "array_push_pop", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("array_resize_%d" % m, "array_resize", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("array_reserve_%d" % m, "array_reserve", ' "float mode" [%d]' % m) for m in range(3))
    + (
        ("array_declare_computed_0", "array_declare_computed", ' "float n" [0.5]'),
        ("array_declare_computed_1", "array_declare_computed", ' "float n" [-1]'),
        ("array_declare_computed_2", "array_declare_computed", ' "float n" [4097]'),
        ("array_declare_computed_3", "array_declare_computed", ' "float n" [3]'),
    )
    + tuple(("array_formal_%d" % m, "array_formal", ' "float mode" [%d]' % m) for m in range(3))
    + (("array_alias", "array_alias", ""),)
    + tuple(("array_copy_resizable_%d" % m, "array_copy_resizable", ' "float mode" [%d]' % m) for m in range(4))
    + (("array_compare_resizable", "array_compare_resizable", ""),)
    + (
        ("array_check_resizable_0", "array_check_resizable", ' "float mode" [0]'),
        ("array_check_resizable_1", "array_check_resizable", ' "float mode" [1]'),
        ("array_check_resizable_2", "array_check_resizable", ' "float mode" [2] "float n" [-1]'),
        ("array_check_resizable_3", "array_check_resizable", ' "float mode" [3] "float n" [5000]'),
        ("array_check_resizable_4", "array_check_resizable", ' "float mode" [4] "float n" [-1]'),
    )
    + tuple(("array_gather_%d" % m, "array_gather", ' "float mode" [%d]' % m) for m in range(2))
)
# Phase 10 (resizable arrays, `.slo`): the memory probe and the masked element store, in both formats
PROBES_P10 = (("array_memory", "array_memory", ""), ("array_store_masked", "array_store_masked", ""))
# Phase 11 (resizable arrays of structs, both formats): (stem, surface, parameter line)
PROBES_P11 = (
    tuple(("struct_resize_defaults_%d" % m, "struct_resize_defaults", ' "float mode" [%d]' % m) for m in range(5))
    + tuple(("struct_resizable_init_%d" % m, "struct_resizable_init", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("struct_resizable_compare_%d" % m, "struct_resizable_compare", ' "float mode" [%d]' % m) for m in range(7))
    + tuple(("struct_resizable_alias_%d" % m, "struct_resizable_alias", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("struct_resizable_copy_%d" % m, "struct_resizable_copy", ' "float mode" [%d]' % m) for m in range(4))
    + tuple(("struct_resizable_loop_%d" % m, "struct_resizable_loop", ' "float mode" [%d]' % m) for m in range(3))
    + tuple(("struct_leaf_rule_%d" % m, "struct_leaf_rule", ' "float mode" [%d]' % m) for m in range(2))
)
# Phase 11 follow-up: resize and reserve of colour, point and matrix arrays and of structs with a colour member (the JIT passed one component to the engine)
PROBES_P11F = tuple(("array_comps_%d" % m, "array_comps", ' "float mode" [%d]' % m) for m in range(5))
PARITY_P11F = (
    ("array_comps_1", "array_comps", ' "float mode" [1]'),
    ("array_comps_3", "array_comps", ' "float mode" [3]'),
    ("array_comps_4", "array_comps", ' "float mode" [4]'),
)
# Phase 11: the parity pairs (8-bit copies): a varying leaf of a grown array, a masked element store, a varying whole-array comparison, a varying member copied, the
# leaf rule's write and read-back
PARITY_P11 = (
    ("struct_resize_defaults_1", "struct_resize_defaults", ' "float mode" [1]'),
    ("struct_resize_defaults_4", "struct_resize_defaults", ' "float mode" [4]'),
    ("struct_resizable_compare_2", "struct_resizable_compare", ' "float mode" [2]'),
    ("struct_resizable_copy_2", "struct_resizable_copy", ' "float mode" [2]'),
    ("struct_leaf_rule_1", "struct_leaf_rule", ' "float mode" [1]'),
)
# Phase 9: the record-count runs of Rsl2_RuntimeErrors for a resizable array at -t:4, reyes only
PROBES_P9_THREADS = tuple(("%s_t4" % stem, surface, params) for stem, surface, params in PROBES_P9 if surface == "array_check_resizable")

TEMPLATE = """##RenderMan RIB-Structure 1.0
# Spec 044, written by specs/044-rsl2-structs-arrays/tools/gen_scenes.py (do not edit).
# The image is a float TIFF read back by tests/rsl2/rsl2_probe_check.cpp: pixel (x, y) has u = (x + 0.5) / {n} and v = 1 - (y + 0.5) / {n}.
version 3.03
Hider "{hider}" "jitter" [0]
PixelSamples 1 1
PixelFilter "box" 1 1
Option "shaderformat" "default" ["{fmt}"]
Option "limits" "numthreads" [{threads}]
Quantize "rgba" {quantize}
Display "{display}" "file" "rgba"
Format {n} {n} 1
Projection "orthographic"
ScreenWindow 0 1 0 1
Clipping 0.1 100
Translate 0 0 5
WorldBegin
{extra}  Surface "{surface}"{params}
  Patch "bilinear" "P" [0 0 0  1 0 0  0 1 0  1 1 0]
WorldEnd
"""


def render(hider, fmt, surface, params, threads, eight_bit=False, extra=""):
    return TEMPLATE.format(n=SIZE, hider=hider, fmt=fmt, surface=surface, params=params, threads=threads, extra=extra,
                           display="parity-%s.tif" % fmt if eight_bit else "probe.tif", quantize="255 0 255 0" if eight_bit else "0 0 0 0")


def scenes():
    for stem, surface, params in PROBES:
        for hider in HIDERS:
            for fmt in FORMATS:
                name = "%s-%s-%s.rib" % (stem, hider, fmt)
                yield name, render(hider, fmt, surface, params, 1)
    for stem, surface, params in PROBES_P4:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PROBES_P4_THREADS:
        for fmt in FORMATS:
            yield "%s-reyes-%s.rib" % (stem, fmt), render("reyes", fmt, surface, params, 4)
    for stem, surface, params in PARITY_P5:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    for stem, surface, params in PROBES_P6:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PARITY_P6:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    for stem, surface, params in PROBES_P7:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PROBES_P7_PASSES:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, extra=P7_EXTRA)
    for stem, surface, params in PARITY_P7:
        extra = P7_EXTRA if surface.startswith("passes_") else ""
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True, extra=extra)

    for stem, surface, params in PROBES_P8:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PARITY_P8:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    # Phase 10: the Phase 9 probes in both formats (`.slo` since the JIT runs the ra* opcodes), the 8-bit parity copies of the Phase 9 probes, and the memory probe
    for stem, surface, params in PROBES_P9 + PROBES_P10:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PROBES_P9:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    # Phase 11: the probes of the resizable arrays of structs, both formats, and their 8-bit parity copies
    for stem, surface, params in PROBES_P11:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PARITY_P11:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    for stem, surface, params in PROBES_P11F:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1)
    for stem, surface, params in PARITY_P11F:
        for hider in HIDERS:
            for fmt in FORMATS:
                yield "%s-parity-%s-%s.rib" % (stem, hider, fmt), render(hider, fmt, surface, params, 1, eight_bit=True)
    for stem, surface, params in PROBES_P9_THREADS:
        for fmt in FORMATS:
            yield "%s-reyes-%s.rib" % (stem, fmt), render("reyes", fmt, surface, params, 4)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    wanted = dict(scenes())
    bad = 0
    for name, text in wanted.items():
        path = os.path.join(OUT, name)
        if args.check:
            have = open(path).read() if os.path.exists(path) else None
            if have != text:
                print("differs: %s" % name)
                bad += 1
        else:
            with open(path, "w") as f:
                f.write(text)
    stale = sorted(n for n in os.listdir(OUT) if n.endswith(".rib") and n not in wanted)
    for n in stale:
        print("not generated by this tool: %s" % n)
    if args.check:
        return 1 if bad else 0
    print("wrote %d scenes to %s" % (len(wanted), os.path.relpath(OUT, ROOT)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
