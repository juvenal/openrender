/*
 * Spec 042, Phase 2 (T035), label direct_mis: the MIS pdf contract (contracts/mis-pdf.md sections 1 and 2; FR-034, FR-035; US7). Doubles only, no integrator.
 *
 *   SolidAngleFromArea  Mis_SolidAngleFromArea: a bound-light sample's p_A r^2 / |cos| equals the rect kind's solid-angle density for the same quad at the same
 *                       point, to float rounding (US7 AS1); 0 when cosLight is 0 or pA is 0
 *   WeightsSumToOne     Mis_WeightsSumToOne: powerHeuristic(a, b) + powerHeuristic(b, a) = 1 within one ulp over a log-spaced grid 1e-6 to 1e6, and the exponent is 2 (hand values 0.8, 0.2, 0.9, 0.5;
 *                       found by the T063 mutation of the balance heuristic, which the grid alone did not catch)
 *   DeltaRules          Mis_DeltaRules: deltaLight gives {1, 0}; deltaLobe gives {0, 1} for the BSDF strategy
 *   NoNan               Mis_NoNan: no NaN or infinity for any finite or zero input
 *
 * Red on the Phase 1 tree: does not compile (lights/misContract.h).
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "directHarness.h"
#include "misContract.h"

using namespace directtest;
namespace mis = openrender::shading::mis;

namespace {

    // the rect kind's solid-angle density for an axis-aligned rectangle of area A facing the receiver at distance d along the normal's axis: p = r^2 / (A cos)
    void sectionSolidAngle() {
        const float area = 4.0f, d = 3.0f;
        const float pA = 1.0f / area;
        for (float off : {0.0f, 0.5f, 1.0f, 1.9f}) {
            const float r2 = d * d + off * off;
            const float cosL = d / std::sqrt(r2);
            const float rectPdf = r2 / (area * cosL); // the density per solid angle of a uniform point on the quad
            const float got = mis::solidAngleFromArea(pA, r2, cosL);
            DR_CHECK_NEAR(got, rectPdf, 1e-5f * rectPdf);
        }
        DR_CHECK(mis::solidAngleFromArea(0.25f, 9.0f, 0.0f) == 0.0f);
        DR_CHECK(mis::solidAngleFromArea(0.0f, 9.0f, 0.5f) == 0.0f);
        DR_CHECK(mis::solidAngleFromArea(0.25f, 9.0f, -0.5f) == mis::solidAngleFromArea(0.25f, 9.0f, 0.5f)); // |cos|
    }

    void sectionSumToOne() {
        int pairs = 0;
        for (int i = -6; i <= 6; ++i)
            for (int j = -6; j <= 6; ++j) {
                const float a = std::pow(10.0f, (float)i), b = std::pow(10.0f, (float)j);
                const float s = mis::powerHeuristic(a, b) + mis::powerHeuristic(b, a);
                DR_CHECK(std::fabs(s - 1.0f) <= 2.0f * 1.1920929e-7f); // within an ulp of 1 (the sum of two roundings)
                ++pairs;
            }
        DR_CHECK_INT(pairs, 169);
        DR_CHECK(mis::powerHeuristic(2.0f, 0.0f) == 1.0f);
        DR_CHECK(mis::powerHeuristic(0.0f, 2.0f) == 0.0f);
        // the exponent is 2, by hand (pa^2 / (pa^2 + pb^2)): the balance heuristic pa / (pa + pb) also sums to one, so the grid above cannot tell them apart
        DR_CHECK_NEAR(mis::powerHeuristic(2.0f, 1.0f), 0.8, 1e-6);
        DR_CHECK_NEAR(mis::powerHeuristic(1.0f, 2.0f), 0.2, 1e-6);
        DR_CHECK_NEAR(mis::powerHeuristic(3.0f, 1.0f), 0.9, 1e-6);
        DR_CHECK_NEAR(mis::powerHeuristic(1.0f, 1.0f), 0.5, 1e-7);
    }

    void sectionDeltaRules() {
        const mis::Weights l = mis::weights(0.0f, true, 0.7f, false);
        DR_CHECK(l.light == 1.0f && l.bsdf == 0.0f);
        const mis::Weights b = mis::weights(0.5f, false, 0.0f, true);
        DR_CHECK(b.light == 0.0f && b.bsdf == 1.0f);
        const mis::Weights both = mis::weights(0.5f, false, 0.25f, false);
        DR_CHECK_NEAR(both.light + both.bsdf, 1.0f, 2.4e-7f);
        DR_CHECK_NEAR(both.light, mis::powerHeuristic(0.5f, 0.25f), 0.0);
        DR_CHECK_NEAR(both.bsdf, mis::powerHeuristic(0.25f, 0.5f), 0.0);
    }

    void sectionNoNan() {
        const float values[] = {0.0f, 1e-30f, 1e-6f, 1.0f, 1e6f, 1e30f, 3e38f};
        for (float a : values)
            for (float b : values) {
                DR_CHECK(std::isfinite(mis::powerHeuristic(a, b)));
                for (int dl = 0; dl < 2; ++dl)
                    for (int db = 0; db < 2; ++db) {
                        const mis::Weights w = mis::weights(a, dl != 0, b, db != 0);
                        DR_CHECK(std::isfinite(w.light) && std::isfinite(w.bsdf) && w.light >= 0.0f && w.bsdf >= 0.0f);
                    }
                for (float c : values)
                    DR_CHECK(std::isfinite(mis::solidAngleFromArea(a, b, c)));
            }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "SolidAngleFromArea")
        sectionSolidAngle();
    else if (which == "WeightsSumToOne")
        sectionSumToOne();
    else if (which == "DeltaRules")
        sectionDeltaRules();
    else if (which == "NoNan")
        sectionNoNan();
    else {
        std::printf("usage: test_mis_contract <SolidAngleFromArea|WeightsSumToOne|DeltaRules|NoNan>\n");
        return 2;
    }
    return DR_RESULT(("Mis_" + which).c_str());
}
