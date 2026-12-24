/**
 * tests/rsl2/rsl2_probe_check.cpp
 *
 * Spec 044: renders one probe scene and compares EVERY pixel of its float image with the value computed by hand for that probe.
 * The expected values live here and nowhere else (tools/gen_scenes.py writes the scenes only).
 *
 * Usage:
 *   rsl2_probe_check <orender> <rib> <output_tif> <probe> [tolerance] [--records=<text>=<count>]
 *
 * With --records the rendering's output (stdout and stderr) goes to render.log and the number of lines that contain <text> must be <count> (the
 * run-time records of Phase 4: one per shader and kind, at -t:1 and -t:4).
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
 *   array_types           Phase 5: an element write, read, copy and comparison of float, color, matrix and string arrays: (u, 0.75, 0.5)
 *   array_length_fixed    arraylength and capacity of a fixed local, formal and shader parameter: (0.5, 0.4, 0.6)
 *   array_default_ok      the unchecked access in a parameter's default, in a layer-1 object: (0.5, 0.5, 0.5)
 *   rsl1_compare_auto     an RSL 1 whole-array comparison under auto: element 0 only, (1, 0, 0)
 *   rsl1_compare_rsl2     the same source with -std=rsl2: the whole array, (0, 1, 0)
 *   names_function        user functions named like the six builtins: (0.5, 0.625, 0.25)
 *   names_variable        variables, a formal and a parameter named like them: (0.75, 0.25, 0.375)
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

    // `other` (NaN: none) is the value of the other side of a split between two shading vertices: the one pixel across it is a blend of the two, so any value
    // between `out` and `other` is the right answer there
    bool expectation(const std::string &probe, uint32_t x, uint32_t y, Rgb &out, Rgb &other) {
        const double u = (x + 0.5) / kSize;
        const double v = 1.0 - (y + 0.5) / kSize;
        if (probe == "formal_comma")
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
            out = {1, 0, 0};
        else if (probe == "rsl1_compare_rsl2")
            out = {0, 1, 0};
        else if (probe == "names_function")
            out = {0.5, 0.625, 0.25};
        else if (probe == "names_variable")
            out = {0.75, 0.25, 0.375};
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
        else
            tolerance = atof(a.c_str());
    }
    if (recordCount >= 0)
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
