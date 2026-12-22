/**
 * tests/rsl2/rsl2_probe_check.cpp
 *
 * Spec 044: renders one probe scene and compares EVERY pixel of its float image with the value computed by hand for that probe.
 * The expected values live here and nowhere else (tools/gen_scenes.py writes the scenes only).
 *
 * Usage:
 *   rsl2_probe_check <orender> <rib> <output_tif> <probe> [tolerance]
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
 * Exit status: 0 every pixel within the tolerance, 1 a mismatch (the first ones are printed), 2 a usage or render failure.
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "depth_tiff.h"

namespace {

    constexpr uint32_t kSize = 16;

    struct Rgb {
            double r, g, b;
    };

    bool expectation(const std::string &probe, uint32_t x, uint32_t y, Rgb &out) {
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
    const std::string command = std::string("\"") + argv[1] + "\" \"" + argv[2] + "\"";
    const char *tif = argv[3];
    const std::string probe = argv[4];
    const double tolerance = argc > 5 ? atof(argv[5]) : 1e-4;

    Rgb unused{};
    if (!expectation(probe, 0, 0, unused)) {
        fprintf(stderr, "  unknown probe \"%s\"\n", probe.c_str());
        return 2;
    }
    if (!renderScene(command, tif))
        return 2;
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
            expectation(probe, x, y, want);
            const float *px = &img.z[((size_t)y * img.width + x) * img.channels];
            const double wants[3] = {want.r, want.g, want.b};
            bool bad = false;
            for (int c = 0; c < 3; ++c) {
                const double err = std::fabs((double)px[c] - wants[c]);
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
    return failures == 0 ? 0 : 1;
}
