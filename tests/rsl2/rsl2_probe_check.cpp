/**
 * tests/rsl2/rsl2_probe_check.cpp
 *
 * Spec 044: renders one probe scene and compares EVERY pixel of its float image with the value computed by hand for that probe.
 * The expected values live here and nowhere else (tools/gen_scenes.py writes the scenes only).
 *
 * Usage:
 *   rsl2_probe_check <orender> <rib> <output_tif> <probe> [tolerance] [--records=<text>=<count>] [--contains=<text>]
 *
 * With --records the rendering's output (stdout and stderr) goes to render.log and the number of lines that contain <text> must be <count> (the
 * run-time records of Phase 4: one per shader and kind, at -t:1 and -t:4). With --contains it goes to render.log too and at least one line must contain
 * <text> (Phase 7: the text a printf of a member or an element wrote; how many lines there are depends on the hider and its buckets).
 *
 * The scene writes a 16 x 16 image with 32-bit float channels (Quantize "rgba" 0 0 0 0) of a patch that fills it, orthographic: the
 * centre of pixel (x, y) has u = (x + 0.5) / 16 and v = 1 - (y + 0.5) / 16 (measured on the starting tree on reyes, zbuffer and raytrace:
 * the worst error of u, v and u + v was 6.3e-6, so the default tolerance 1e-4 holds on all three). The probes:
 *
 *   formal_comma         D-a, GitHub #421: void f(float a[], b; output float x, y) and float g(float a[], b), v = {0.25, 0.5, 0.75}, b = 0.125
 *                          Ci = (x, y, g) = (a[1], b + a[0], a[2] * b) = (0.5, 0.375, 0.09375)
 *   varying_init         D-b, GitHub #422: varying float f[2] = {u, u + v}; Ci = (f[0], f[1], v) = (u, u + v, v)
 *   wide_array           D-c, GitHub #423: float w[300], w[i] = i / 512, Ci = (w[0], w[256], w[299]) = (0, 0.5, 0.583984375)
 *   wide_array_control   the same with float c[200]: Ci = (c[0], c[100], c[199]) = (0, 0.1953125, 0.388671875)
 *
 * Phase 4 (fixed arrays at the RSL 2.0 level; the shaders carry their own derivation in their header comments):
 *   array_copy_<0..5>     b = a of float, varying, uniform-to-varying, color, string and matrix arrays
 *   array_compare_<0..3>  a == b and a != b of fixed arrays
 *   array_check_<0..9>    the checked element accesses: an index below 0, -0.5, at the length, NaN, a dropped write, an in-range read, a varying region
 *   resizable_<shader>_<mode>   Phase 9 (resizable arrays, .rslo): declare, push_pop, resize, reserve, computed, formal, alias, copy, compare, check, gather
 *   array_types           Phase 5: an element write, read, copy and comparison of float, color, matrix and string arrays: (u, 0.75, 0.5)
 *   array_length_fixed    arraylength and capacity of a fixed local, formal and shader parameter: (0.5, 0.4, 0.6)
 *   array_default_ok      the unchecked access in a parameter's default, in a layer-1 object: (0.5, 0.5, 0.5)
 *   rsl1_compare_auto     an RSL 1 whole-array comparison under auto: every element, (0, 1, 0) since GitHub #405
 *   rsl1_compare_rsl2     the same source with -std=rsl2: the whole array, (0, 1, 0)
 *   names_function        user functions named like the six builtins: (0.5, 0.625, 0.25)
 *   names_variable        variables, a formal and a parameter named like them: (0.75, 0.25, 0.375)
 *
 * Phase 6 (structs, both formats; each shader carries its own derivation in its header comment; a step of u > 0.5 is x < 8 against x >= 8, and the pixel x = 8
 * is a blend of the vertices at u = 0.5 and 0.5625, so anything between the two values is right there):
 *   struct_members_<0..1>      every basic member type written and read back (0.5, 0.75, 0.625); the varying member steps at u > 0.5, the uniform one stays
 *   struct_defaults_<0..4>     an unwritten local, a nested member, a member array {1, 2, 3}, a struct re-declared in a loop body, colour/vector/point/matrix defaults
 *   struct_constructor_<0..4>  pairs in two orders, none, a nested value, a varying value, a member of a constructed value
 *   struct_assign_<0..3>       a copy, a varying member, a whole-struct assignment under a varying condition, a copy by declaration
 *   struct_nested_<0..3>       a->b->c read, written and passed as `output` (uniform and varying)
 *   arrow_<0..2>               `.` is the dot product (32 / 64), `->` binds tighter than unary minus and `*`, a variable named like a member
 *   struct_compare_<0..6>      struct == and != : equal, a member different, a member array different, a varying member different at u > 0.5, a uniform
 *                              result, != as the negation, one different member of each other leaf kind
 *   struct_scope_<0..1>        structs in function bodies, hiding, repeats, a variable named like a struct
 *   struct_extern              a nested function reads and writes the caller's struct and array through `extern`

 * Phase 7 (struct formals and returns, `output` elements, array formals, the builtins of FR-018; each shader carries its own derivation in its header comment):
 *   struct_formal_<0..6>        a struct as an input formal, an `output` formal (varying and uniform members), a nested struct, a constructor as the actual, a masked write,
 *                               a formal passed on to another call
 *   struct_return_<0..4>        a returned struct: written, unwritten (the defaults), a constructor, uniform and varying conditions, `f()->member`
 *   struct_output_element_<0..5>  an array element or a member-array element as the `output` actual: copied back, the index evaluated once, copied in, masked
 *   array_formal_fixed_<0..2>   a uniform array given to a varying array formal (D-e), a varying array, a colour array
 *   rsl1_formals_auto           the RSL 1 source under `auto`: the write through an element is kept since GitHub #407, (0.75, 0.125, 0) (element 0 of a uniform array read by a varying formal is right; the other elements are garbage that depends on the pixel, so they are not pinned)
 *   rsl1_formals_rsl2           a source under -std=rsl2: the write is kept and the formal reads every element, (0.75, 0.125, 0.875)
 *   passes_member_<0..5>, passes_element_<0..5>   a member and an element as the first argument of fresnel, setcomp, setxcomp, setycomp, setzcomp, debug, printf and as the
 *                               output of fresnel, displacement and lightsource: the value written is the value read, one table for both
 *
 * Phase 8 (arrays of structs, both formats; each shader carries its own derivation in its header comment):
 *   struct_arrays_<0..5>        S a[3] with a member array of 4: the sum 138 over a[i]->b[j], a j or an i outside the array (0, one record, no neighbour), a varying index
 *   wide_leaf_<0..1>            32 structs with a matrix member (512 floats in one leaf): element 31 reads back
 *   struct_array_init_<0..3>    the defaults, three constructor calls, one call for all three, a declaration in a loop body
 *   struct_array_compare_<0..5> `==` and `!=` of arrays of structs: equal, one member different, a varying member different, a member-array element, different lengths, uniform
 *   struct_array_copy_<0..5>    a[i] = s, s = a[i] (the index evaluated once), a masked copy, element to element, a whole array
 *   struct_array_actual_<0..6>  an element as an input and an `output` struct formal, a member and a member-array element as an `output float`, a masked call, an inner struct
 *
 * Phase 12 (the consumers; each shader carries its own derivation in its header comment; every probe uses resizable arrays inside the shader):
 *   consumer_light      a solar light that pushes three weights: Cl = (0.875, 0.4375, 0.375) on a matte surface with Ka 0 and Kd 1
 *   consumer_volume     an Atmosphere: mix(Ci, (1, 0.5, 0), 0.25) over a constant 0.5: (0.625, 0.5, 0.375)
 *   consumer_imager     an imager: gain 2 over a constant 0.25: (0.5, 0.25, 0.125)
 *   consumer_pattern    a Pattern node feeding nw_surface_f of tests/networks/shaders: f = u + 0.25 in all channels
 *   consumer_mixed      structs, a fixed and a resizable array of structs and a float resizable array: ((u + v) / 2, 0.75, (u + v + 6) / 8)
 *   consumer_exterior   the Exterior of a mirror (the segment step of spec 056): x >= 6 sees the target, (0.15, 0.575, 0.55), x <= 5 the miss, (0, 0.125, 0.25);
 *                       the pixels x = 5 and 6 may blend (the vertex of the grid is not at the pixel centre)
 *
 * Exit status: 0 every pixel within the tolerance, 1 a mismatch (the first ones are printed), 2 a usage or render failure.
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "depth_tiff.h"

namespace {

    constexpr uint32_t kSize = 16;

    struct Rgb {
            double r, g, b;
    };

    // Phase 9 (resizable arrays, `.rslo`): the probes named resizable_<shader>_<mode>; the shaders carry their own derivation in their header comments. A split at
    // u = 0.5 (x < 8 on the left, the pixel x = 8 a blend of the vertices at u = 0.5 and 0.5625) has `A` left of it and `B` right of it
    bool resizableExpectation(const std::string &probe, uint32_t x, Rgb &out, Rgb &other) {
        auto split = [&](Rgb a, Rgb b) {
            out = x < 8 ? a : b;
            if (x == 8)
                other = a;
        };
        const char mode = probe.empty() ? '?' : probe[probe.size() - 1];
        if (probe.compare(0, 18, "resizable_declare_") == 0) {
            if (mode == '0')
                out = {0, 0.5, 0.75};
            else if (mode == '1')
                split({0.171875, 0, 0}, {0.171875, 0.328125, 0});
            else if (mode == '2')
                split({0, 0, 0}, {0, 0, 0.203125});
            else
                return false;
        }
        else if (probe.compare(0, 19, "resizable_push_pop_") == 0) {
            if (mode == '0')
                out = {0.75, 0.875, 0.5};
            else if (mode == '1')
                out = {1, 0.5, 0.25};
            else if (mode == '2')
                split({0.25, 0.5, 0.25}, {0.5, 0.5, 0.25});
            else
                return false;
        }
        else if (probe.compare(0, 17, "resizable_resize_") == 0) {
            if (mode == '0')
                out = {0, 0, 0.75};
            else if (mode == '1')
                out = {0, 0.5, 0.75};
            else if (mode == '2')
                out = {0, 0.5625, 0.5};
            else
                return false;
        }
        else if (probe.compare(0, 18, "resizable_reserve_") == 0) {
            if (mode == '0')
                out = {0.604248046875, 0.78125, 1};
            else if (mode == '1')
                out = {0.75, 0.5, 0};
            else if (mode == '2')
                out = {0.625, 0, 0};
            else
                return false;
        }
        else if (probe.compare(0, 18, "resizable_computed") == 0) {
            if (mode == '0' || mode == '1' || mode == '2')
                out = {0.25, 0.625, 0.5};
            else if (mode == '3')
                out = {0.75, 0, 0.5};
            else
                return false;
        }
        else if (probe.compare(0, 17, "resizable_formal_") == 0) {
            if (mode == '0')
                out = {0.75, 0.75, 0};
            else if (mode == '1')
                out = {0.75, 0, 0};
            else if (mode == '2')
                out = {0.75, 0.75, 0.75};
            else
                return false;
        }
        else if (probe == "resizable_alias")
            out = {0.25, 0.625, 0.25};
        else if (probe.compare(0, 15, "resizable_copy_") == 0) {
            if (mode == '0')
                out = {0.75, 0.75, 0};
            else if (mode == '1')
                out = {0.5, 0.625, 0.75};
            else if (mode == '2')
                out = {0.5, 0.625, 0};
            else if (mode == '3')
                out = {0.25, 0.5, 0.75};
            else
                return false;
        }
        else if (probe == "resizable_compare")
            split({1, 1, 0}, {1, 1, 1});
        else if (probe.compare(0, 16, "resizable_check_") == 0) {
            if (mode == '0')
                out = {0, 0.5, 0.5};
            else if (mode == '1')
                out = {0, 0.5, 0.75};
            else if (mode == '2' || mode == '3')
                out = {0.75, 0.75, 0.5};
            else if (mode == '4')
                out = {0.5, 0.5, 0.75};
            else
                return false;
        }
        else if (probe.compare(0, 17, "resizable_gather_") == 0) {
            if (mode == '0')
                out = {0.75, 0, 0.5};
            else if (mode == '1')
                out = {0.5, 0.375, 0.5};
            else
                return false;
        }
        else if (probe == "resizable_memory")
            out = {0.625, 0.5625, 0.488525390625};
        else if (probe == "resizable_store_masked") {
            // the condition s > 0.25 splits the left grid: x < 4 is left of it, the pixel x = 4 lies between the vertices at u = 0.25 and 0.3125
            out = x < 4 ? Rgb{0.25, 0.5, 0.25} : Rgb{0.75, 0.5, 0.25};
            if (x == 4)
                other = {0.25, 0.5, 0.25};
        }
        else
            return false;
        return true;
    }

    // Phase 11 (resizable arrays of structs, both formats): struct_resize_defaults_<0..4>, struct_resizable_{init_<0..3>, compare_<0..6>, alias_<0..2>, copy_<0..3>,
    // loop_<0..2>} and struct_leaf_rule_<0..1>; the shaders carry their own derivation in their header comments. A split at u = 0.5 has the pixel x = 8 a blend of the
    // vertices at u = 0.5 and 0.5625; the masked store of struct_resize_defaults_4 splits the left grid at s = 0.25 (x < 4 left of it, the pixel x = 4 between the
    // vertices at s = 0.25 and 0.3125, as resizable_store_masked)
    bool structResizableExpectation(const std::string &probe, uint32_t x, Rgb &out, Rgb &other) {
        auto split = [&](Rgb a, Rgb b) {
            out = x < 8 ? a : b;
            if (x == 8)
                other = a;
        };
        const char mode = probe.empty() ? '?' : probe[probe.size() - 1];
        if (probe.compare(0, 23, "struct_resize_defaults_") == 0) {
            if (mode == '0')
                out = {17.0 / 32, 19.0 / 32, 0.75};
            else if (mode == '1')
                split({0.375, 0.5, 0.5}, {0.5, 0.5, 0.5});
            else if (mode == '2')
                out = {0.5, 0.4375, 0.625};
            else if (mode == '3')
                out = {0.625, 0.25, 0.375};
            else if (mode == '4') {
                out = x < 4 ? Rgb{0.25, 0.25, 0.25} : Rgb{0.875, 0.25, 0.25};
                if (x == 4)
                    other = {0.25, 0.25, 0.25};
            }
            else
                return false;
        }
        else if (probe.compare(0, 22, "struct_resizable_init_") == 0) {
            if (mode == '0')
                out = {0.25, 0.25, 0.5};
            else if (mode == '1')
                out = {0.5, 0.4375, 0.5};
            else if (mode == '2')
                out = {0.5, 0.625, 0.75};
            else if (mode == '3')
                out = {0.5625, 0.25, 0.25};
            else
                return false;
        }
        else if (probe.compare(0, 25, "struct_resizable_compare_") == 0) {
            if (mode == '0')
                out = {1, 0, 0.5};
            else if (mode == '1')
                out = {0, 1, 0.5};
            else if (mode == '2')
                split({1, 0, 0.5}, {0, 1, 0.5});
            else if (mode == '3')
                out = {0, 1, 0.25};
            else if (mode == '4')
                out = {1, 1, 0};
            else if (mode == '5')
                out = {0, 1, 0.625};
            else if (mode == '6')
                out = {1, 0, 0.25};
            else
                return false;
        }
        else if (probe.compare(0, 23, "struct_resizable_alias_") == 0) {
            if (mode == '0')
                out = {0.5625, 0.75, 0.5};
            else if (mode == '1')
                out = {0.625, 0.375, 0.5};
            else if (mode == '2')
                out = {0.375, 0.125, 0.5};
            else
                return false;
        }
        else if (probe.compare(0, 22, "struct_resizable_copy_") == 0) {
            if (mode == '0')
                out = {0.75, 0.375, 0.125};
            else if (mode == '1')
                out = {0.25, 0.75, 0.375};
            else if (mode == '2')
                split({0.375, 0.5, 0.5}, {0.5, 0.5, 0.5});
            else if (mode == '3')
                out = {0.125, 0.125, 0.5};
            else
                return false;
        }
        else if (probe.compare(0, 22, "struct_resizable_loop_") == 0) {
            if (mode == '0' || mode == '1')
                out = {0.75, 0.5, 0.25};
            else if (mode == '2')
                out = {0.5625, 0.5, 0.25};
            else
                return false;
        }
        else if (probe.compare(0, 17, "struct_leaf_rule_") == 0) {
            if (mode == '0')
                out = {0.75, 0.5, 0.5};
            else if (mode == '1')
                out = {285.0 / 512, 140.0 / 256, 0.75};
            else
                return false;
        }
        else
            return false;
        return true;
    }

    // `other` (NaN: none) is the value of the other side of a split between two shading vertices: the one pixel across it is a blend of the two, so any value
    // between `out` and `other` is the right answer there
    bool expectation(const std::string &probe, uint32_t x, uint32_t y, Rgb &out, Rgb &other) {
        const double u = (x + 0.5) / kSize;
        const double v = 1.0 - (y + 0.5) / kSize;
        if (probe.compare(0, 10, "resizable_") == 0)
            return resizableExpectation(probe, x, out, other);
        if (probe.compare(0, 14, "struct_resize_") == 0 || probe.compare(0, 17, "struct_resizable_") == 0 || probe.compare(0, 17, "struct_leaf_rule_") == 0)
            return structResizableExpectation(probe, x, out, other);
        if (probe.compare(0, 12, "array_comps_") == 0) {
            // Phase 11 follow-up: the sums of array_comps.sl2 (its header derives them): modes 0 to 2 are the colour, point and matrix arrays, mode 3 the structs with a colour member
            const char mode = probe[probe.size() - 1];
            if (mode >= '0' && mode <= '2')
                out = {450.0 / 512, 770.0 / 1024, 20944.0 / 32768};
            else if (mode == '3')
                out = {420.0 / 512, 300.0 / 512, 900.0 / 1024};
            else if (mode == '4')
                out = {0.5, 0.25, 0.5};
            else
                return false;
            return true;
        }
        // Phase 12 (consumers): consumer_light.sl2, consumer_volume.sl2, consumer_imager.sl2, consumer_pattern.sl2, consumer_exterior.sl2 and consumer_mixed.sl2 carry their derivations
        if (probe == "consumer_light")
            out = {0.875, 0.4375, 0.375};
        else if (probe == "consumer_volume")
            out = {0.625, 0.5, 0.375};
        else if (probe == "consumer_imager")
            out = {0.5, 0.25, 0.125};
        else if (probe == "consumer_pattern")
            out = {u + 0.25, u + 0.25, u + 0.25};
        else if (probe == "consumer_mixed")
            out = {(u + v) / 2, 0.75, (u + v + 6) / 8};
        else if (probe == "consumer_exterior") {
            // the ray of the pixel x reaches the target (z = 3, from x = 2.1) when x + 1.732051 >= 2.1, that is for the pixels x >= 6 (2.138); x <= 5 (2.076) miss it. A shading vertex
            // does not sit at a pixel centre, so the two pixels next to the edge may blend a hit and a miss
            const Rgb hit{0.15, 0.575, 0.55}, miss{0, 0.125, 0.25};
            out = x >= 6 ? hit : miss;
            if (x == 5)
                other = hit;
            else if (x == 6)
                other = miss;
        }
        else if (probe == "formal_comma")
            out = {0.5, 0.375, 0.09375};
        else if (probe == "varying_init")
            out = {u, u + v, v};
        else if (probe == "wide_array")
            out = {0.0, 256.0 / 512.0, 299.0 / 512.0};
        else if (probe == "wide_array_control")
            out = {0.0, 100.0 / 512.0, 199.0 / 512.0};
        else if (probe.compare(0, 11, "array_copy_") == 0) {
            switch (probe[11]) {
                case '0':
                    out = {0.25, 0.5, 0.75};
                    break;
                case '1':
                    out = {u, v, u + v};
                    break;
                case '2':
                    out = {0.125, 0.25 + u, 0.375};
                    break;
                case '3':
                    out = {1, 0.5, 0};
                    break;
                case '4':
                    out = {1, 1, 0.5};
                    break;
                case '5':
                    out = {1, 2, 2};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 14, "array_compare_") == 0) {
            switch (probe[14]) {
                case '0': // u <= 0.5 for x < 8; pixel 8 lies between the vertices at u = 0.5 (1) and 0.5625 (0)
                    out = {1, 1, x < 8 ? 1.0 : 0.0};
                    if (x == 8)
                        other = {1, 1, 1.0};
                    break;
                case '1':
                    out = {0, 1, 0.5};
                    break;
                case '2':
                    out = {1, 0, 1};
                    break;
                case '3': // a uniform against a varying array: equal for u <= 0.5 (x < 8); pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = {x < 8 ? 1.0 : 0.0, x < 8 ? 1.0 : 0.0, x < 8 ? 0.0 : 1.0};
                    if (x == 8)
                        other = {1, 1, 0};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 12, "array_check_") == 0) {
            switch (probe[12]) {
                case '0':
                case '1':
                case '2':
                case '3':
                    out = {0, 0.5, 0.75};
                    break;
                case '4':
                    out = {0.25, 0.5, 0.75};
                    break;
                case '5':
                    out = {0.5, 0.5, 0.75};
                    break;
                case '6': // the region splits between the vertices at u = 0.5 (0.25) and 0.5625 (0): pixel 8 is a blend of the two
                    out = {x < 8 ? 0.25 : 0.0, 0.5, 0.75};
                    if (x == 8)
                        other = {0.25, 0.5, 0.75};
                    break;
                case '7':
                case '8':
                case '9':
                    out = {0.25, 0.5, 0.75};
                    break;
                default:
                    return false;
            }
        }
        else if (probe == "array_types")
            out = {u, 0.75, 0.5};
        else if (probe == "array_length_fixed")
            out = {0.5, 0.4, 0.6};
        else if (probe == "array_default_ok")
            out = {0.5, 0.5, 0.5};
        else if (probe == "rsl1_compare_auto")
            out = {0, 1, 0}; // GitHub #405: {1, 2} == {1, 3} compares every element, so it is false (it compared element 0 only: (1, 0, 0))
        else if (probe == "rsl1_compare_rsl2")
            out = {0, 1, 0};
        else if (probe == "names_function")
            out = {0.5, 0.625, 0.25};
        else if (probe == "names_variable")
            out = {0.75, 0.25, 0.375};
        else if (probe.compare(0, 15, "struct_members_") == 0) {
            if (probe[15] == '0')
                out = {0.5, 0.75, 0.625};
            else if (probe[15] == '1') {
                out = x < 8 ? Rgb{0.5, 0.25, 0.75} : Rgb{0.75, 0.25, 1.0};
                if (x == 8)
                    other = {0.5, 0.25, 0.75};
            }
            else
                return false;
        }
        else if (probe.compare(0, 16, "struct_defaults_") == 0) {
            switch (probe[16]) {
                case '0':
                    out = {0.25, 0.5, 0.5};
                    break;
                case '1':
                    out = {0.25, 0.375, 0.125};
                    break;
                case '2':
                    out = {0.125, 0.25, 0.375};
                    break;
                case '3':
                    out = {0.75, 0.375, 0.5};
                    break;
                case '4':
                    out = {0.375, 0.5, 0.25};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 19, "struct_constructor_") == 0) {
            switch (probe[19]) {
                case '0':
                    out = {0.75, 0.5, 0.3125};
                    break;
                case '1':
                    out = {0.125, 0.25, 0.5};
                    break;
                case '2':
                    out = {0.125, 0.75, 0.5};
                    break;
                case '3':
                    out = {u, 0.25, 0.5};
                    break;
                case '4':
                    out = {0.375, 0.25, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 14, "struct_assign_") == 0) {
            switch (probe[14]) {
                case '0':
                    out = {0.25, 0.75, 0.25};
                    break;
                case '1':
                    out = {u, 0.0, 0.5};
                    break;
                case '2':
                    out = x < 8 ? Rgb{0.25, 0.25, 0.5} : Rgb{0.75, 0.25, 0.5};
                    if (x == 8)
                        other = {0.25, 0.25, 0.5};
                    break;
                case '3':
                    out = {0.75, 0.5, 0.0};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 14, "struct_nested_") == 0) {
            switch (probe[14]) {
                case '0':
                    out = {0.125, 0.25, 0.5};
                    break;
                case '1':
                    out = {0.75, u, 0.25};
                    break;
                case '2':
                    out = {0.625, 0.25, 0.5};
                    break;
                case '3':
                    out = {u, 0.25, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 6, "arrow_") == 0) {
            switch (probe[6]) {
                case '0':
                    out = {0.5, 0.5, 0.5};
                    break;
                case '1':
                    out = {0.25, 0.375, 0.25};
                    break;
                case '2':
                    out = {0.125, 0.875, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 15, "struct_compare_") == 0) {
            switch (probe[15]) {
                case '0':
                    out = {1, 0, 0.5};
                    break;
                case '1':
                case '2':
                    out = {0, 1, 0.5};
                    break;
                case '3': // equal for u <= 0.5, different beyond
                    out = x < 8 ? Rgb{1, 0, 0.5} : Rgb{0, 1, 0.5};
                    if (x == 8)
                        other = {1, 0, 0.5};
                    break;
                case '4':
                    out = {1, 0, 0.5};
                    break;
                case '5':
                    out = {0.5, 0.5, 0.5};
                    break;
                case '6':
                    out = {0, 0, 0};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 13, "struct_scope_") == 0) {
            if (probe[13] == '0')
                out = {0.75, 0.125, 0.375};
            else if (probe[13] == '1')
                out = {0.625, 0.75, 0.3125};
            else
                return false;
        }
        else if (probe == "struct_extern")
            out = {0.75, 0.5, 0.625};
        else if (probe.compare(0, 14, "struct_formal_") == 0) {
            switch (probe[14]) {
                case '0':
                    out = {0.125 + u, 0.125, u};
                    break;
                case '1':
                    out = {0.75, u, 0.75 + u};
                    break;
                case '2':
                    out = {0.75 + u, 0.25, 0.125};
                    break;
                case '3':
                    out = {0.5, 0.875, 1.125};
                    break;
                case '4':
                    out = {0.5 + u, 0.25, 0.5};
                    break;
                case '5': // y = 1 where u > 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{0, 0.125, 0.125} : Rgb{1, 0.125, 1.125};
                    if (x == 8)
                        other = {0, 0.125, 0.125};
                    break;
                case '6':
                    out = {0.25 + 2 * u, 0.125, u};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 14, "struct_return_") == 0) {
            switch (probe[14]) {
                case '0':
                    out = {0.375, 0.0625, 0.125};
                    break;
                case '1':
                    out = {0.375, u, 0.375 + u};
                    break;
                case '2':
                    out = {0.5, u, 0.25};
                    break;
                case '3':
                    out = {0.875, 0.125, 0.0625};
                    break;
                case '4':
                    out = x < 8 ? Rgb{0.0625, 0.125, 0.5} : Rgb{1, 0.125, 0.5};
                    if (x == 8)
                        other = {0.0625, 0.125, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 21, "struct_output_element") == 0 && probe.size() == 23) {
            switch (probe[22]) {
                case '0':
                case '2':
                    out = {0.125, 0.75, 0.5};
                    break;
                case '1':
                    out = {0.75, 1, 0.25};
                    break;
                case '3':
                    out = {0, u, 0.125};
                    break;
                case '4':
                    out = {0.125, 0.5, 0.5};
                    break;
                case '5': // the write is masked: element 1 is 0.75 where u > 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{0.125, 0.25, 0.5} : Rgb{0.125, 0.75, 0.5};
                    if (x == 8)
                        other = {0.125, 0.25, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 14, "struct_arrays_") == 0 && probe.size() == 15) {
            switch (probe[14]) {
                case '0':
                    out = {138.0 / 256, 23.0 / 256, 1 + 7.0 / 64};
                    break;
                case '1':
                    out = {0, 11.0 / 256, 3.0 / 256};
                    break;
                case '2':
                    out = {11.0 / 256, 3.0 / 256, 20.0 / 256};
                    break;
                case '3':
                    out = {0, 0, 23.0 / 256};
                    break;
                case '4': // idx = 2 and a[1]->x = 5 where u > 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{0, 1.0 / 256, 0.125} : Rgb{1, 21.0 / 256, 0.625};
                    if (x == 8)
                        other = {0, 1.0 / 256, 0.125};
                    break;
                case '5': // a fractional element index is floored: element 1
                    out = {12.0 / 256, 50.0 / 256, 13.0 / 256};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 10, "wide_leaf_") == 0 && probe.size() == 11)
            out = {31.0 / 64, 0.25, 30.0 / 64};
        else if (probe.compare(0, 18, "struct_array_init_") == 0 && probe.size() == 19) {
            switch (probe[18]) {
                case '0':
                    out = {0.25, 0.5, 1};
                    break;
                case '1':
                    out = {0.5, 0.75, 1};
                    break;
                case '2':
                    out = {0.625, 0.625, 0.25};
                    break;
                case '3':
                    out = {0.75, 0.5, 0.25};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 21, "struct_array_compare_") == 0 && probe.size() == 22) {
            switch (probe[21]) {
                case '0':
                    out = {1, 0, 0.5};
                    break;
                case '1':
                    out = {0, 1, 0.5};
                    break;
                case '2': // equal where u <= 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{1, 0, 0.5} : Rgb{0, 1, 0.5};
                    if (x == 8)
                        other = {1, 0, 0.5};
                    break;
                case '3':
                    out = {0, 1, 0.625};
                    break;
                case '4':
                    out = {0, 1, 0.25};
                    break;
                case '5':
                    out = {1, 0, 0.25};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 18, "struct_array_copy_") == 0 && probe.size() == 19) {
            switch (probe[18]) {
                case '0':
                    out = {0.75, 0.875, 11.0 / 16};
                    break;
                case '1':
                    out = {0.5625, 0.3125, 0.125};
                    break;
                case '2':
                    out = {0.25, 0.75, 0.125};
                    break;
                case '3': // a[1] = s where u > 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{0.125, 0.25, 0.5} : Rgb{0.75, 0.875, 0.5};
                    if (x == 8)
                        other = {0.125, 0.25, 0.5};
                    break;
                case '4':
                    out = {0.5625, 0.375, 0.0625};
                    break;
                case '5':
                    out = {0.5, 0.875, 0.125};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 19, "struct_array_actual") == 0 && probe.size() == 21) {
            switch (probe[20]) {
                case '0':
                    out = {0.625, 0.125, 0.5};
                    break;
                case '1':
                    out = {0.25, 0.5, 0.125};
                    break;
                case '2':
                    out = {0.25, 0.25, 0.125};
                    break;
                case '3':
                    out = {0.75, 0.125, 0.125};
                    break;
                case '4':
                    out = {0.75, 0.375, 0.5};
                    break;
                case '5': // lift(a[1]) where u > 0.5; pixel 8 is a blend of the vertices at u = 0.5 and 0.5625
                    out = x < 8 ? Rgb{0.25, 0.25, 0.125} : Rgb{0.5, 0.5, 0.125};
                    if (x == 8)
                        other = {0.25, 0.25, 0.125};
                    break;
                case '6':
                    out = {0.25, 0.5, 0.125};
                    break;
                default:
                    return false;
            }
        }
        else if (probe.compare(0, 18, "array_formal_fixed") == 0 && probe.size() == 20) {
            switch (probe[19]) {
                case '0':
                    out = {0.875, 0.5, 0.25};
                    break;
                case '1':
                    out = {u + 0.75, u, 0};
                    break;
                case '2':
                    out = {0, 1, 0};
                    break;
                default:
                    return false;
            }
        }
        else if (probe == "rsl1_formals_auto")
            out = {0.75, 0.125, 0};
        else if (probe == "rsl1_formals_rsl2")
            out = {0.75, 0.125, 0.875};
        else if ((probe.compare(0, 14, "passes_member_") == 0 || probe.compare(0, 15, "passes_element_") == 0) && probe.size() > 14) {
            switch (probe[probe.size() - 1]) {
                case '0':
                    out = {0.04, 0.96, 1.0};
                    break;
                case '1':
                    out = {0.125, 0.75, 0.5};
                    break;
                case '2':
                    out = {0.25, 0.5, 0.875};
                    break;
                case '3':
                    out = {1, 0.375, 0.5};
                    break;
                case '4':
                    out = {1, 0.625, 0.5};
                    break;
                case '5':
                    out = {0.4375, 0.1875, 0.5};
                    break;
                default:
                    return false;
            }
        }
        else
            return false;
        return true;
    }

} // namespace

int main(int argc, char *argv[]) {
    if (argc < 5) {
        fprintf(stderr, "usage: %s <orender> <rib> <output_tif> <probe> [tolerance]\n", argv[0]);
        return 2;
    }
    std::string command = std::string("\"") + argv[1] + "\" \"" + argv[2] + "\"";
    const char *tif = argv[3];
    const std::string probe = argv[4];
    double tolerance = 1e-4;
    std::string recordText;
    long recordCount = -1;
    std::string containsText;
    for (int i = 5; i < argc; ++i) {
        const std::string a = argv[i];
        if (a.compare(0, 10, "--records=") == 0) {
            const size_t eq = a.rfind('=');
            if (eq == std::string::npos || eq < 10) {
                fprintf(stderr, "  bad --records argument \"%s\"\n", a.c_str());
                return 2;
            }
            recordText = a.substr(10, eq - 10);
            recordCount = atol(a.c_str() + eq + 1);
        }
        else if (a.compare(0, 11, "--contains=") == 0)
            containsText = a.substr(11);
        else
            tolerance = atof(a.c_str());
    }
    if (recordCount >= 0 || !containsText.empty())
        command += " > render.log 2>&1";

    Rgb unused{};
    Rgb unusedOther{NAN, NAN, NAN};
    if (!expectation(probe, 0, 0, unused, unusedOther)) {
        fprintf(stderr, "  unknown probe \"%s\"\n", probe.c_str());
        return 2;
    }
    if (!renderScene(command, tif))
        return 2;
    int recordFailure = 0;
    if (!containsText.empty()) {
        std::ifstream log("render.log");
        std::string line;
        long found = 0;
        while (std::getline(log, line))
            if (line.find(containsText) != std::string::npos)
                ++found;
        if (found < 1) {
            printf("  no line of the render log contains \"%s\"  FAIL\n", containsText.c_str());
            recordFailure = 1;
        }
        else
            printf("  lines containing \"%s\": %ld\n", containsText.c_str(), found);
    }
    if (recordCount >= 0) {
        std::ifstream log("render.log");
        std::string line;
        long found = 0;
        while (std::getline(log, line))
            if (line.find(recordText) != std::string::npos)
                ++found;
        if (found != recordCount) {
            printf("  records containing \"%s\": %ld, want %ld  FAIL\n", recordText.c_str(), found, recordCount);
            recordFailure = 1;
        }
        else
            printf("  records containing \"%s\": %ld\n", recordText.c_str(), found);
    }
    DepthImage img;
    if (!readFloatTiff(tif, img))
        return 2;
    if (img.width != kSize || img.height != kSize || img.channels < 3) {
        fprintf(stderr, "  the image is %ux%u with %u channel(s), expected %ux%u with at least 3\n", img.width, img.height, img.channels,
                kSize, kSize);
        return 2;
    }

    int failures = 0;
    double worst = 0;
    for (uint32_t y = 0; y < kSize; ++y)
        for (uint32_t x = 0; x < kSize; ++x) {
            Rgb want{};
            Rgb other{NAN, NAN, NAN};
            expectation(probe, x, y, want, other);
            const float *px = &img.z[((size_t)y * img.width + x) * img.channels];
            const double wants[3] = {want.r, want.g, want.b};
            bool bad = false;
            for (int c = 0; c < 3; ++c) {
                const double others[3] = {other.r, other.g, other.b};
                double err = std::fabs((double)px[c] - wants[c]);
                if (others[c] == others[c]) { // a blend: anything between the two values
                    const double lo = std::fmin(wants[c], others[c]), hi = std::fmax(wants[c], others[c]);
                    err = px[c] < lo ? lo - px[c] : (px[c] > hi ? px[c] - hi : 0.0);
                }
                if (!(err <= tolerance)) // a NaN fails
                    bad = true;
                if (err > worst || err != err)
                    worst = err;
            }
            if (bad) {
                if (failures < 6)
                    printf("  pixel (%u, %u): got (%.6f, %.6f, %.6f), want (%.6f, %.6f, %.6f)  FAIL\n", x, y, (double)px[0], (double)px[1],
                           (double)px[2], wants[0], wants[1], wants[2]);
                ++failures;
            }
        }
    printf("  probe %s: %d of %u pixels outside %g, worst error %g\n", probe.c_str(), failures, kSize * kSize, tolerance, worst);
    return (failures == 0 && recordFailure == 0) ? 0 : 1;
}
