/*
 * Spec 042, Phase 6 (T116), Direct_PlasticVsClassic_<Diffuse|Full>_<hider> and Direct_PlasticVsClassic_ToleranceFile (labels direct, direct_parity; US5, SC-006).
 * Bxdf "plastic" under the direct integrator against Surface "plastic" (Ka 0, no ambient light) under classic, on one hider, on the sphere scenes of
 * Direct_PlasticMeasure_raytrace (dr-plastic-{classic,direct}-{diffuse,full}.rib, 48 x 48, 4 x 4 samples, one point light), by the visual tests' metric
 * (phase6Support.h: 8 x 8 block averages of the 8-bit values, the largest per-channel block difference).
 *
 *   Diffuse        Ks 0: the two formulations of the diffuse lobe agree to the run-to-run noise of the scene, the recorded threshold of
 *                  tests/direct/parity/thresholds.txt (key PlasticDiffuse-<hider>, written by T117; a missing file or key fails)
 *   Full           the full material (Ks 0.5, roughness 0.1) within the tolerance the maintainer approved at T081, read from tests/direct/parity/plastic_full_tolerance.txt
 *                  (20.0): never widened; a row above it is reported, not changed
 *   ToleranceFile  the file's format: one value, a date, the approval comment, no second line, and the value the maintainer approved
 *   Measure        (opt-in, label direct-cost) prints the run-to-run noise of the diffuse scene on this hider over 29 seed pairs, the figures T117 records
 *
 * Usage: test_plastic_vs_classic <Diffuse|Full|ToleranceFile|Measure> [reyes|zbuffer|raytrace]
 */
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "directHarness.h"
#include "mcSeeds.h"
#include "phase3Support.h"
#include "phase6Support.h"

using namespace directtest;

namespace {

    constexpr int kSize = 48;

    Rendered render(const std::string &scene, uint32_t seed) {
        SessionOptions o = rayOptions("cells");
        o.size = kSize;
        o.pixelSamples = 4;
        return renderScene(scene, o, "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n");
    }

    struct Pair {
            Rendered direct, classic;
            double metric = -1;
    };

    // The pair `kind` ("diffuse" or "full") at frame seed `seed`; fails (and returns metric -1) when a render did not run clean, as Phase 3's measurement does
    Pair renderPair(const char *kind, uint32_t seed) {
        Pair p;
        p.classic = render(std::string("dr-plastic-classic-") + kind + ".rib", seed);
        p.direct = render(std::string("dr-plastic-direct-") + kind + ".rib", seed);
        DR_CHECK_INT(p.classic.result.errors, 0);
        DR_CHECK(litPixels(p.classic.result) > 0);
        if (!checkRendered((testHider() + " plastic " + kind + " (direct)").c_str(), p.direct))
            return p;
        p.metric = blockMetricOf(p.direct.result, p.classic.result, kSize);
        DR_CHECK(p.metric >= 0);
        return p;
    }

    void sectionDiffuse() {
        const Threshold t = thresholdFor("PlasticDiffuse-" + testHider());
        DR_CHECK(t.found); // no recorded threshold, no test: never a default number
        const Pair p = renderPair("diffuse", seedOf(0));
        if (p.metric < 0)
            return;
        std::printf("PlasticVsClassic_Diffuse_%s: block metric %.4f against the recorded noise threshold %.4f (noise mean %.4f sigma %.4f max %.4f)\n", testHider().c_str(), p.metric, t.value,
                    t.mean, t.sigma, t.max);
        DR_CHECK(t.found && p.metric <= t.value);
    }

    void sectionFull() {
        const double tol = plasticFullTolerance();
        DR_CHECK(tol > 0); // the file is missing, empty or unparsable: fail, never fall back
        const Pair p = renderPair("full", seedOf(0));
        if (p.metric < 0 || tol <= 0)
            return;
        std::printf("PlasticVsClassic_Full_%s: block metric %.4f against the approved tolerance %.4f\n", testHider().c_str(), p.metric, tol);
        DR_CHECK(p.metric <= tol);
    }

    void sectionToleranceFile() {
        const std::string text = readSourceFile("tests/direct/parity/plastic_full_tolerance.txt");
        DR_CHECK(!text.empty());
        // exactly one line (an optional final newline), "<value>  # <date>, approved by the maintainer; never widened. ..."
        const size_t nl = text.find('\n');
        DR_CHECK(nl == std::string::npos || nl + 1 == text.size());
        const double v = plasticFullTolerance();
        DR_CHECK(v > 0);
        DR_CHECK_NEAR(v, 20.0, 1e-12); // the value the maintainer approved at T081 (2026-12-16); a later change is a maintainer decision and an edit of this line
        const size_t hash = text.find('#');
        DR_CHECK(hash != std::string::npos);
        const std::string comment = hash == std::string::npos ? std::string() : text.substr(hash);
        DR_CHECK(comment.find("approved by the maintainer") != std::string::npos);
        DR_CHECK(comment.find("never widened") != std::string::npos);
        // a date: yyyy-mm-dd
        bool date = false;
        for (size_t i = 0; i + 10 <= comment.size() && !date; ++i) {
            const char *c = comment.c_str() + i;
            date = std::isdigit((unsigned char)c[0]) && std::isdigit((unsigned char)c[1]) && std::isdigit((unsigned char)c[2]) && std::isdigit((unsigned char)c[3]) && c[4] == '-' &&
                   std::isdigit((unsigned char)c[5]) && std::isdigit((unsigned char)c[6]) && c[7] == '-' && std::isdigit((unsigned char)c[8]) && std::isdigit((unsigned char)c[9]);
        }
        DR_CHECK(date);
    }

    // The run-to-run noise of the diffuse scene on this hider: the same scene against itself at another frame seed, 29 seeds, direct and classic (Phase 3's method)
    void sectionMeasure() {
        const Pair base = renderPair("diffuse", seedOf(0));
        if (base.metric < 0)
            return;
        std::vector<double> noise;
        for (int i = 1; i < kSeedCount; ++i) {
            const Rendered d = render("dr-plastic-direct-diffuse.rib", seedOf(i));
            const Rendered c = render("dr-plastic-classic-diffuse.rib", seedOf(i));
            noise.push_back(blockMetricOf(d.result, base.direct.result, kSize));
            noise.push_back(blockMetricOf(c.result, base.classic.result, kSize));
        }
        double mean = 0, mx = 0, var = 0;
        for (double x : noise) {
            mean += x;
            mx = std::max(mx, x);
        }
        mean /= (double)noise.size();
        for (double x : noise)
            var += (x - mean) * (x - mean);
        const double sigma = std::sqrt(var / (double)(noise.size() - 1));
        std::printf("MEASURE PlasticDiffuse-%s diff %.4f noise_n %zu mean %.4f sigma %.4f max %.4f\n", testHider().c_str(), base.metric, noise.size(), mean, sigma, mx);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (argc > 2 && !selectHider(argv[2])) {
        std::printf("usage: test_plastic_vs_classic <Diffuse|Full|ToleranceFile|Measure> [reyes|zbuffer|raytrace]\n");
        return 2;
    }
    std::string name = "Direct_PlasticVsClassic_" + which + "_" + testHider();
    if (which == "Diffuse")
        sectionDiffuse();
    else if (which == "Full")
        sectionFull();
    else if (which == "ToleranceFile") {
        sectionToleranceFile();
        name = "Direct_PlasticVsClassic_ToleranceFile";
    }
    else if (which == "Measure")
        sectionMeasure();
    else {
        std::printf("usage: test_plastic_vs_classic <Diffuse|Full|ToleranceFile|Measure> [reyes|zbuffer|raytrace]\n");
        return 2;
    }
    return DR_RESULT(name.c_str());
}
