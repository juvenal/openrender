/*
 * Spec 034, Phase 4 (T054), labels networks, shading_parity: the hand-computed probes of contracts/checks-and-tests.md "Hand-computed probes".
 *
 *   probe_check <orender> <scene.rib> <family>
 *
 * Renders the scene (one orender run, the display "<scene stem>.tif" a 32-bit float image, 64 x 64) and compares the image with the closed form of
 * the family at every pixel centre: the unit `Patch "bilinear"` of the scene runs s and t from 0 to 1 over the extent it covers, column i has its
 * centre at s = (i + 0.5) / 64 over the whole image (left or right half: 32 columns), row j at t = 1 - (j + 0.5) / 64.
 *
 * Tolerance: an absolute 2e-3 per channel. The closed forms are linear in s and t and the checker's patch is bilinear, so the renderer's own
 * interpolation error is far below it; the measured worst deviation is printed and recorded in validation.md (tasks.md T054 asks for the rule to be
 * written down: this is it, and it is never widened).
 *
 *   chain2     Ci = (s, s, s)                                  nw_s -> Kd
 *   chain3     Ci = 2 (s, s, s)                                nw_s -> nw_scale(k = 2) -> Kd
 *   fanout     Ci = (s', s', s') with s' the patch's own s     two objects, one node (left half, right half)
 *   twooutput  left half (s, s, s), right half (s, t, 0.5)     nw_two.f -> Kd of the left, nw_two.c -> Kd of the right
 *   broadcast  Ci = (0.25, 0.25, 0.25)                         a uniform output into a varying Kd
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "depth_tiff.h"

int main(int argc, char *argv[]) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s <orender> <scene.rib> <chain2|chain3|fanout|twooutput|broadcast>\n", argv[0]);
        return 2;
    }
    const std::string scene = argv[2];
    const std::string family = argv[3];
    size_t slash = scene.find_last_of('/');
    std::string stem = scene.substr(slash == std::string::npos ? 0 : slash + 1);
    stem = stem.substr(0, stem.rfind(".rib"));
    const std::string tif = stem + ".tif";

    const std::string command = std::string("\"") + argv[1] + "\" \"" + scene + "\"";
    if (!renderScene(command, tif.c_str()))
        return 2;
    DepthImage img;
    if (!readFloatTiff(tif.c_str(), img))
        return 2;
    if (img.width != 64 || img.height != 64 || img.channels < 3) {
        std::fprintf(stderr, "  %s: expected a 64 x 64 image with at least 3 channels, got %u x %u x %u\n", tif.c_str(), img.width, img.height, img.channels);
        return 2;
    }

    const double tolerance = 2e-3;
    int failures = 0;
    double worst = 0;
    for (uint32_t j = 0; j < 64; ++j) {
        for (uint32_t i = 0; i < 64; ++i) {
            const double sFull = (i + 0.5) / 64.0;
            const double sHalf = (i % 32 + 0.5) / 32.0;
            const double t = 1.0 - (j + 0.5) / 64.0;
            double want[3];
            if (family == "chain2") {
                want[0] = want[1] = want[2] = sFull;
            }
            else if (family == "chain3") {
                want[0] = want[1] = want[2] = 2.0 * sFull;
            }
            else if (family == "fanout") {
                want[0] = want[1] = want[2] = sHalf;
            }
            else if (family == "twooutput") {
                if (i < 32)
                    want[0] = want[1] = want[2] = sHalf;
                else {
                    want[0] = sHalf;
                    want[1] = t;
                    want[2] = 0.5;
                }
            }
            else if (family == "broadcast") {
                want[0] = want[1] = want[2] = 0.25;
            }
            else {
                std::fprintf(stderr, "  unknown family %s\n", family.c_str());
                return 2;
            }
            const float *pixel = &img.z[((size_t)j * img.width + i) * img.channels];
            for (int c = 0; c < 3; ++c) {
                const double d = std::fabs((double)pixel[c] - want[c]);
                worst = d > worst ? d : worst;
                if (d > tolerance) {
                    if (failures < 8)
                        std::fprintf(stderr, "  pixel (%u, %u) channel %d: got %.6f, want %.6f\n", i, j, c, (double)pixel[c], want[c]);
                    ++failures;
                }
            }
        }
    }
    std::printf("  %s: worst deviation %.6g over 64 x 64 x 3 values (tolerance %.0e), %d outside\n", family.c_str(), worst, tolerance, failures);
    return failures == 0 ? 0 : 1;
}
