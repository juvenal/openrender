/*
 * Spec 042, Phase 3 (T070), Direct_PlasticMeasure_raytrace (label direct; decision M6): the first measurement of Surface "plastic" under classic against Bxdf "plastic"
 * under direct on the raytrace hider. Not a pass/fail comparison of the full material: the two highlight models differ by design (RSL's specular() is (N.H)^(10/roughness),
 * the built-in plastic is GGX with alpha = roughness), so the full-material tolerance is a number the maintainer approves from this measurement (T081) and writes to
 * tests/direct/parity/plastic_full_tolerance.txt; this test never reads or writes that file.
 *
 * It renders the sphere scenes dr-plastic-{classic,direct}-{diffuse,full}.rib (Ka 0, no ambient light, one point light) at 48 x 48 with 4 x 4 samples and prints
 *   - the 8 x 8 block-averaged per-channel maximum absolute difference (8-bit units, the visual tests' metric) of the diffuse-only pair (Ks 0) and of the full pair,
 *   - the run-to-run noise of that metric: the same scene against itself over the frame seeds kSeedBase + 1 ... + 29 (classic and direct), their mean, sigma and maximum.
 * It checks only that the diffuse-only difference is within the largest noise measured here (the two diffuse formulations agree to the noise), and that every render ran.
 *
 * Red on the Phase 2 tree: `direct` is refused on raytrace.
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "directHarness.h"
#include "mcSeeds.h"
#include "phase3Support.h"

using namespace directtest;

namespace {

    constexpr int kSize = 48, kBlock = 8;

    Rendered render(const std::string &scene, uint32_t seed) {
        SessionOptions o = rayOptions("cells");
        o.size = kSize;
        o.pixelSamples = 4;
        return renderScene(scene, o, "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n");
    }

    // 8 x 8 block averages of the 8-bit values; the largest per-channel absolute difference of any block (the visual tests' metric)
    double blockMetric(const SessionResult &a, const SessionResult &b) {
        if (a.width != kSize || b.width != kSize || a.height != kSize || b.height != kSize)
            return -1.0;
        double worst = 0;
        for (int by = 0; by < kSize / kBlock; ++by)
            for (int bx = 0; bx < kSize / kBlock; ++bx)
                for (int c = 0; c < 3; ++c) {
                    double sa = 0, sb = 0;
                    for (int j = 0; j < kBlock; ++j)
                        for (int i = 0; i < kBlock; ++i) {
                            sa += toByte(pixelAt(a, bx * kBlock + i, by * kBlock + j, c));
                            sb += toByte(pixelAt(b, bx * kBlock + i, by * kBlock + j, c));
                        }
                    worst = std::max(worst, std::fabs(sa - sb) / (kBlock * kBlock));
                }
        return worst;
    }

    struct Noise {
            double mean = 0, sigma = 0, max = 0;
    };
    Noise noiseOf(const std::vector<double> &v) {
        Noise n;
        for (double x : v) {
            n.mean += x;
            n.max = std::max(n.max, x);
        }
        n.mean /= (double)v.size();
        for (double x : v)
            n.sigma += (x - n.mean) * (x - n.mean);
        n.sigma = std::sqrt(n.sigma / (double)(v.size() - 1));
        return n;
    }

    void sectionMeasure() {
        const uint32_t seed0 = seedOf(0);
        const Rendered classicDiffuse = render("dr-plastic-classic-diffuse.rib", seed0);
        const Rendered directDiffuse = render("dr-plastic-direct-diffuse.rib", seed0);
        const Rendered classicFull = render("dr-plastic-classic-full.rib", seed0);
        const Rendered directFull = render("dr-plastic-direct-full.rib", seed0);
        DR_CHECK_INT(classicDiffuse.result.errors, 0);
        DR_CHECK_INT(classicFull.result.errors, 0);
        DR_CHECK(litPixels(classicDiffuse.result) > 0 && litPixels(classicFull.result) > 0);
        const bool a = checkRendered("PlasticMeasure direct diffuse-only", directDiffuse);
        const bool b = checkRendered("PlasticMeasure direct full", directFull);
        if (!(a && b))
            return;
        const double diffuseDiff = blockMetric(directDiffuse.result, classicDiffuse.result);
        const double fullDiff = blockMetric(directFull.result, classicFull.result);
        // the noise: the same scene against itself at another frame seed, 29 seeds
        std::vector<double> noiseDirect, noiseClassic;
        for (int i = 1; i < kSeedCount; ++i) {
            const Rendered d = render("dr-plastic-direct-diffuse.rib", seedOf(i));
            const Rendered c = render("dr-plastic-classic-diffuse.rib", seedOf(i));
            noiseDirect.push_back(blockMetric(d.result, directDiffuse.result));
            noiseClassic.push_back(blockMetric(c.result, classicDiffuse.result));
        }
        const Noise nd = noiseOf(noiseDirect), nc = noiseOf(noiseClassic);
        const double bound = std::max(nd.max, nc.max);
        std::printf("PlasticMeasure: block-average difference, direct against classic: diffuse-only (Ks 0) %.4f, full material (Ks 0.5) %.4f (8-bit units)\n", diffuseDiff, fullDiff);
        std::printf("PlasticMeasure: run-to-run noise over %d seeds: direct mean %.4f sigma %.4f max %.4f; classic mean %.4f sigma %.4f max %.4f\n", kSeedCount - 1, nd.mean, nd.sigma,
                    nd.max, nc.mean, nc.sigma, nc.max);
        std::printf("PlasticMeasure: highlight models: classic specular() = (N.H)^(10/roughness) with roughness 0.1; built-in plastic = GGX with alpha = roughness 0.1, Ks 0.5, no Fresnel (ior 0)\n");
        DR_CHECK(diffuseDiff >= 0 && fullDiff >= 0);
        DR_CHECK(diffuseDiff <= bound); // the two diffuse formulations agree to the noise measured here
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "Measure";
    if (which != "Measure") {
        std::printf("usage: test_plastic_measure [Measure]\n");
        return 2;
    }
    sectionMeasure();
    return DR_RESULT("Direct_PlasticMeasure_raytrace");
}
