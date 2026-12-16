/*
 * Spec 042, Phase 3 (T065), Direct_<Section>_raytrace (label direct): the closed forms of US1 on the raytrace hider. Every scene is a generated one
 * (specs/042-direct-integrator/tools/gen_scenes.py): a receiver plane at z = 1 (Bxdf, Kd 0.8, white), a screen window of +-0.05 so one form holds over
 * the frame, the light behind the camera on the axis at z = -1, so two above the plane. The convention is FR-012's: the BSDF's 1/pi and the integrator's pi
 * cancel, so a Lambert plane under a delta light of intensity I at height h reads Kd * I * h / r^3 at the plane point at distance r.
 *
 *   PointLight           the pixel means against Kd * I * h / r^3 pixel-averaged (a float display, 4 x 4 samples, no noise: the tolerance is the recorded
 *                        float and sampling residual, see validation.md)
 *   DiffuseVsMatte       the same plane as Surface "matte" "Kd" 0.8 "Ka" 0 under classic: equal within rounding for a delta light
 *   BoundQuadIrradiance  AreaLightSource "arealight" on a 2 x 2 quad at height 2: the closed form of a centred rectangle, 30 frame seeds, the mean within
 *                        5 sigma / sqrt(30) (the convention of tests/lights/mcStats.h)
 *   BoundQuadShadowRule  a plate between the quad and the plane shadows the light only with transmission visibility (FR-011): the same closed form with the
 *                        blocked part of the quad removed for the flagged plate, the unoccluded form for the plate without the attribute
 *   SelfShadowingLight   a flagged wall between the lights and the plane blocks a pointlight and does not touch a shadowspot, which traces its own shadow
 *                        (TRACES_OWN_VISIBILITY: no probe is made for it, so the wall cannot block it; the observation is the image, not a probe counter)
 *   Eligibility          three lights, one with __category, one switched off with Illuminate: the sum over the eligible ones
 *   NonDiffuseNonSpecular a light that sets __nondiffuse 0.5 halves a diffuse lobe; one that sets __nonspecular 1 removes a glossy one
 *
 * Every test asserts first that its body ran (no error, render slot called, lit pixels), so an integrator that is refused fails here with that line.
 *
 * Red on the Phase 2 tree: `direct` is refused on raytrace (one CODE_LIMIT error naming the missing capabilities) and nothing renders.
 *
 * Usage: test_closed_forms <Section> [raytrace|reyes|zbuffer]. Phase 5 (T097) registers the reyes and zbuffer rows of the same sections: the same scenes, the same closed forms
 * and the same tolerances, the hider being the only difference. Red on the Phase 4 tree: `direct` is refused on reyes and zbuffer.
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "directHarness.h"
#include "mcSeeds.h"
#include "phase3Support.h"

using namespace directtest;

namespace {

    constexpr int kSize = 8;
    constexpr double kWindow = 0.05, kKd = 0.8, kI = 10.0, kHeight = 2.0;
    // The tolerance of the deterministic closed forms, relative to the form's centre value: a recorded measurement (validation.md), never widened
    constexpr double kRelTolerance = 1.5e-4;

    double maxDeviation(const SessionResult &r, int channel, const std::function<double(double, double)> &form) {
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px) {
                const double expected = pixelMean(px, py, kSize, kWindow, form);
                worst = std::max(worst, std::fabs((double)pixelAt(r, px, py, channel) - expected));
            }
        return worst;
    }

    double meanOf(const SessionResult &r, int channel) {
        return blockMean(r, 0, 0, kSize, kSize, channel);
    }

    double expectedMean(const std::function<double(double, double)> &form) {
        double sum = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px)
                sum += pixelMean(px, py, kSize, kWindow, form);
        return sum / (kSize * kSize);
    }

    auto pointForm(double I) {
        return [I](double x, double y) { return pointPlane(x, y, kKd, I, kHeight); };
    }

    void sectionPointLight() {
        const Rendered r = renderScene("dr-plane-point.rib", rayOptions());
        if (!checkRendered("PointLight", r, kSize * kSize))
            return;
        const double centre = pointPlane(0, 0, kKd, kI, kHeight);
        DR_CHECK_NEAR(centre, 2.0, 1e-12); // 0.8 * 10 / 4: the value the task states
        const double dev = maxDeviation(r.result, 0, pointForm(kI));
        std::printf("PointLight: max |pixel - closed form| = %.3e (limit %.3e)\n", dev, kRelTolerance * centre);
        DR_CHECK(dev <= kRelTolerance * centre);
        DR_CHECK(maxDeviation(r.result, 1, pointForm(kI)) <= kRelTolerance * centre);
        DR_CHECK(maxDeviation(r.result, 2, pointForm(kI)) <= kRelTolerance * centre);
    }

    void sectionDiffuseVsMatte() {
        const Rendered direct = renderScene("dr-plane-point.rib", rayOptions());
        const Rendered matte = renderScene("dr-plane-matte.rib", rayOptions());
        if (!checkRendered("DiffuseVsMatte direct", direct, kSize * kSize))
            return;
        DR_CHECK_INT(matte.result.errors, 0);
        DR_CHECK_INT(matte.renders, 0); // classic: the integrator is not involved
        DR_CHECK_INT(litPixels(matte.result), kSize * kSize);
        const double tol = 2 * kRelTolerance * pointPlane(0, 0, kKd, kI, kHeight);
        DR_CHECK(DR_CHECK_IMAGES("Bxdf diffuse under direct against Surface matte under classic", direct.result, matte.result, kSize * kSize, tol));
        const ImageComparison c = compareImages(direct.result, matte.result);
        std::printf("DiffuseVsMatte: max |direct - matte| = %.3e (limit %.3e)\n", c.maxAbsolute, tol);
    }

    std::string seedLine(uint32_t seed) { return "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n"; }

    void sectionBoundQuadIrradiance() {
        bool first = true;
        const double expected = expectedMean([](double x, double y) { return quadPlane(x, y, kKd, kI, kHeight, 1.0, 1.0); });
        std::printf("BoundQuadIrradiance: closed form mean %.6f\n", expected);
        DR_MC_CHECK_SEEDS("the bound quad's irradiance, mean pixel", [&](uint32_t seed) {
            const Rendered r = renderScene("dr-plane-quad.rib", rayOptions(), seedLine(seed));
            if (first) {
                first = false;
                checkRendered("BoundQuadIrradiance", r, kSize * kSize);
            }
            return meanOf(r.result, 0);
        }, expected);
    }

    void sectionBoundQuadShadowRule() {
        const double expectedClear = expectedMean([](double x, double y) { return quadPlane(x, y, kKd, kI, kHeight, 1.0, 1.0); });
        const double expectedFlagged = expectedMean([](double x, double y) { return quadPlaneOccluded(x, y, kKd, kI, kHeight, 1.0, 1.0, 0.125, 0.25); });
        std::printf("BoundQuadShadowRule: closed forms: no attribute %.6f, flagged %.6f (ratio %.4f)\n", expectedClear, expectedFlagged, expectedFlagged / expectedClear);
        DR_CHECK(expectedFlagged < 0.75 * expectedClear && expectedFlagged > 0.6 * expectedClear); // the closed form itself casts a real shadow
        bool firstClear = true, firstFlagged = true;
        DR_MC_CHECK_SEEDS("the plate without transmission visibility casts no shadow", [&](uint32_t seed) {
            const Rendered r = renderScene("dr-quad-occ-clear.rib", rayOptions(), seedLine(seed));
            if (firstClear) {
                firstClear = false;
                checkRendered("BoundQuadShadowRule clear", r, kSize * kSize);
            }
            return meanOf(r.result, 0);
        }, expectedClear);
        DR_MC_CHECK_SEEDS("the plate with transmission visibility casts the soft shadow", [&](uint32_t seed) {
            const Rendered r = renderScene("dr-quad-occ-flagged.rib", rayOptions(), seedLine(seed));
            if (firstFlagged) {
                firstFlagged = false;
                checkRendered("BoundQuadShadowRule flagged", r, kSize * kSize);
            }
            return meanOf(r.result, 0);
        }, expectedFlagged);
    }

    void sectionSelfShadowingLight() {
        const Rendered spotWall = renderScene("dr-spot-wall.rib", rayOptions());
        const Rendered spotClear = renderScene("dr-spot-clear.rib", rayOptions());
        const Rendered pointWall = renderScene("dr-point-wall.rib", rayOptions());
        const bool a = checkRendered("SelfShadowingLight spot behind the wall", spotWall, kSize * kSize);
        const bool b = checkRendered("SelfShadowingLight spot, no wall", spotClear, kSize * kSize);
        const bool c = checkRendered("SelfShadowingLight pointlight behind the wall", pointWall, 0);
        if (!(a && b && c))
            return;
        // the spot is lit as its Cl is, with or without the wall: the wall is flagged and still never tested for this light
        DR_CHECK(DR_CHECK_IMAGES("shadowspot behind a flagged wall equals shadowspot without it", spotWall.result, spotClear.result, kSize * kSize, 1e-6));
        DR_CHECK(meanOf(spotClear.result, 0) > 0.1);
        // and the same wall blocks a pointlight: the pixel is black (the wall is a real shadow caster)
        DR_CHECK(meanOf(pointWall.result, 0) == 0.0);
    }

    void sectionEligibility() {
        const Rendered r = renderScene("dr-elig.rib", rayOptions());
        if (!checkRendered("Eligibility", r, kSize * kSize))
            return;
        const double sum = 10.0 + 5.0; // e1 and e2 (the category does not exclude a light from an illuminance with no category); e3 (20) is switched off
        const double tol = kRelTolerance * pointPlane(0, 0, kKd, sum, kHeight);
        const double dev = maxDeviation(r.result, 0, pointForm(sum));
        std::printf("Eligibility: max |pixel - closed form(I = 15)| = %.3e (limit %.3e); with the switched-off light it would be %.4f higher\n", dev, tol, pointPlane(0, 0, kKd, 20.0, kHeight));
        DR_CHECK(dev <= tol);
    }

    void sectionNonDiffuseNonSpecular() {
        const Rendered full = renderScene("dr-nd-0.rib", rayOptions());
        const Rendered half = renderScene("dr-nd-half.rib", rayOptions());
        const Rendered gloss = renderScene("dr-ns-0.rib", rayOptions());
        const Rendered none = renderScene("dr-ns-1.rib", rayOptions());
        const bool a = checkRendered("NonDiffuse 0", full, kSize * kSize);
        const bool b = checkRendered("NonDiffuse 0.5", half, kSize * kSize);
        const bool c = checkRendered("NonSpecular 0", gloss, kSize * kSize);
        const bool d = checkRendered("NonSpecular 1", none, 0); // the whole highlight is scaled away
        if (!(a && b && c && d))
            return;
        const double centre = pointPlane(0, 0, kKd, kI, kHeight);
        DR_CHECK(maxDeviation(full.result, 0, pointForm(kI)) <= kRelTolerance * centre);
        DR_CHECK(maxDeviation(half.result, 0, [](double x, double y) { return 0.5 * pointPlane(x, y, kKd, kI, kHeight); }) <= kRelTolerance * centre);
        DR_CHECK(meanOf(gloss.result, 0) > 0.05); // a glossy plane with a light on its axis shows a highlight: the test would pass vacuously without one
        DR_CHECK(meanOf(none.result, 0) == 0.0);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (argc > 2 && !selectHider(argv[2])) {
        std::printf("usage: test_closed_forms <section> [raytrace|reyes|zbuffer]\n");
        return 2;
    }
    if (which == "PointLightClosedForm")
        sectionPointLight();
    else if (which == "DiffuseVsMatte")
        sectionDiffuseVsMatte();
    else if (which == "BoundQuadIrradiance")
        sectionBoundQuadIrradiance();
    else if (which == "BoundQuadShadowRule")
        sectionBoundQuadShadowRule();
    else if (which == "SelfShadowingLight")
        sectionSelfShadowingLight();
    else if (which == "Eligibility")
        sectionEligibility();
    else if (which == "NonDiffuseNonSpecular")
        sectionNonDiffuseNonSpecular();
    else {
        std::printf("usage: test_closed_forms <PointLightClosedForm|DiffuseVsMatte|BoundQuadIrradiance|BoundQuadShadowRule|SelfShadowingLight|Eligibility|NonDiffuseNonSpecular>\n");
        return 2;
    }
    return DR_RESULT(("Direct_" + which + "_" + testHider()).c_str());
}
