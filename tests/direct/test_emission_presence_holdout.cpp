/*
 * Spec 042, Phase 7 (T124), US6 (FR-015, FR-052, SC-009): emission, presence and holdout of a closure tree, and the built-in `emissive` Bxdf, end to end on every camera hider.
 * The trees come from the test Bxdf tables of test_tree_vehicle.cpp (registered with registerBxdf: the `cldbl` backend feeds no tree to `direct`); the scenes are generated
 * ones (gen_scenes.py, dr-vh-*). The frame is Phase 3's: an orthographic window of +-0.05, 8 x 8 pixels, a point light of intensity 10 behind the camera on the axis at
 * z = -1, so a Lambert plane at z = 1 (two below the light) reads Kd I h / r^3 and a wall at z = 2 (three) reads the same with h = 3. All values are hand-computed.
 *
 *   Emission              dr_edf (uniform_edf only): radiance e (0.2 0.4 0.6) times Os, no light term; the image is the same under a much brighter light and a second one;
 *                         Os 0.5 gives 0.5 e and opacity 0.5 (US6 AS1)
 *   EmissionPlusDiffuse   dr_diffuse_edf: the lit diffuse term Kd I h / r^3 plus the emittance (US6 AS2)
 *   Presence              dr_half_present (diffuse + transparent 0.5): Oi = Os * presence; alone 0.5 L with opacity 0.5; with Os 0.5 0.25 L, opacity 0.25; over a lit wall the
 *                         composite 0.5 L_front + 0.5 L_wall on reyes and raytrace. zbuffer draws the nearest surface only and writes no opacity: the front object's radiance
 *                         0.5 L_front and coverage 1 (US6 AS3, D16)
 *   HoldoutFull           a plane every vertex of which is a full holdout, in front of a lit wall, takes the hider's matte path: the image equals, bit for bit, the same frame with
 *                         the plane as a Surface "constant" under Attribute Matte 1; no radiance, the wall hidden, opacity 0 (reyes, raytrace); no partial-holdout notice (M7).
 *                         With a third argument `hits` (raytrace only, Direct_Holdout_Full_raytrace_hits, decided by the maintainer 2026-12-16) the same frame runs under
 *                         Option "shadingrate" "string camerahits" ["hits"], the per-hit camera shading, against the Matte frame under the same option
 *   HoldoutFullCellFallback  (raytrace only; the fourth argument is the directory of spec 037's implicit fixture module, which the scene reads through Option "searchpath" "procedural")
 *                         the default `camerahits` "cells", an implicit surface: it has no cell, so its camera hit takes the per-hit fallback, where CHider::shadeCameraHits marks a full
 *                         holdout as it marks Matte (Phase 9). The image equals, bit for bit, the same frame with the surface as a Surface "constant" under Attribute Matte 1; the
 *                         frame's `numCellFallbackHits` grew (the surface is a fallback, not a cell); no radiance and opacity 0 on the covered left column, the lit wall on the right
 *   HoldoutPartial        a partial holdout 0.5 scales the radiance only: 0.5 L, opacity 1, and exactly one notice for the frame (M7)
 *   EmissiveRadiance      Bxdf "emissive" "color emittance" [0.2 0.4 0.6] with Os 0.5 renders 0.5 e, opacity 0.5; with no parameter the default emittance 1 renders 0.5 (FR-052)
 *   EmissiveIgnoresLights the same emissive plane under a much brighter light and a second one: the same image bit for bit
 *
 * zbuffer notes: its coverage is the alpha it writes (1 for a covered pixel, 0 for a matte one since GitHub #367), so the holdout comparison on zbuffer asserts no alpha; its matte branch keeps the
 * sample's depth and writes colour (0, 0, 0) since GitHub #364 (`initv(sample + 1, 0)`), so the red, green and blue of the covered region are asserted on every hider.
 *
 * Usage: test_emission_presence_holdout <Section> <reyes|zbuffer|raytrace>.
 */
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "common/stats.h"
#include "directHarness.h"
#include "phase3Support.h"
#include "test_tree_vehicle.h"

using namespace directtest;

namespace {

    constexpr int kSize = 8;
    constexpr double kWindow = 0.05, kKd = 0.8, kI = 10.0;
    constexpr double kRelTolerance = 1.5e-4; // Phase 3's bound for the closed forms of this frame
    constexpr double kFloat = 1e-5;          // float rounding of a constant: a recorded measurement (validation.md), never widened
    const double kEmittance[3] = {0.2, 0.4, 0.6};

    bool isZbuffer() { return testHider() == "zbuffer"; }

    // The largest |pixel - expected| of channel c over the columns [x0, x1) of every row; `expected` is the closed form or a constant
    double maxDeviation(const SessionResult &r, int c, int x0, int x1, const std::function<double(double, double)> &form) {
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = x0; px < x1; ++px)
                worst = std::max(worst, std::fabs((double)pixelAt(r, px, py, c) - pixelMean(px, py, kSize, kWindow, form)));
        return worst;
    }
    double maxDeviationConst(const SessionResult &r, int c, int x0, int x1, double value) {
        return maxDeviation(r, c, x0, x1, [value](double, double) { return value; });
    }

    double lambert(double x, double y, double dist) { return pointPlane(x, y, kKd, kI, dist); }
    const double kCentre = pointPlane(0, 0, kKd, kI, 2.0); // 2.0

    // The alpha a covered pixel carries: opacity on the hiders that write it, coverage (1) on zbuffer
    double alphaOf(double opacity) { return isZbuffer() ? 1.0 : opacity; }

    void report(const char *what, double deviation, double limit) {
        std::printf("%s [%s]: max deviation %.3e (limit %.3e)\n", what, testHider().c_str(), deviation, limit);
        DR_CHECK(deviation <= limit);
    }

    // rgb equal to e * scale and alpha equal to alphaOf(opacity), over the whole frame
    void checkConstantImage(const char *what, const SessionResult &r, const double e[3], double scale, double opacity) {
        for (int c = 0; c < 3; ++c)
            report((std::string(what) + " rgb").c_str(), maxDeviationConst(r, c, 0, kSize, e[c] * scale), kFloat);
        report((std::string(what) + " alpha").c_str(), maxDeviationConst(r, 3, 0, kSize, alphaOf(opacity)), kFloat);
    }

    void sectionEmission() {
        const Rendered plain = renderScene("dr-vh-edf.rib", rayOptions());
        const Rendered bright = renderScene("dr-vh-edf-bright.rib", rayOptions());
        const Rendered os = renderScene("dr-vh-edf-os.rib", rayOptions());
        const bool a = checkRendered("Emission", plain, kSize * kSize);
        const bool b = checkRendered("Emission, bright lights", bright, kSize * kSize);
        const bool c = checkRendered("Emission, Os 0.5", os, kSize * kSize);
        if (!(a && b && c))
            return;
        checkConstantImage("Emission Os 1", plain.result, kEmittance, 1.0, 1.0);
        // no light term: another set of lights changes nothing, bit for bit
        DR_CHECK(DR_CHECK_IMAGES("a uniform_edf-only tree under another set of lights", plain.result, bright.result, kSize * kSize, 0.0));
        // the radiance is premultiplied by Os (RISpec 3.2 Appendix A)
        checkConstantImage("Emission Os 0.5", os.result, kEmittance, 0.5, 0.5);
    }

    void sectionEmissionPlusDiffuse() {
        const Rendered r = renderScene("dr-vh-diffuse-edf.rib", rayOptions());
        if (!checkRendered("EmissionPlusDiffuse", r, kSize * kSize))
            return;
        const double e[3] = {0.1, 0.2, 0.3};
        for (int c = 0; c < 3; ++c)
            report("EmissionPlusDiffuse rgb", maxDeviation(r.result, c, 0, kSize, [&](double x, double y) { return lambert(x, y, 2.0) + e[c]; }), kRelTolerance * (kCentre + e[c]));
        report("EmissionPlusDiffuse alpha", maxDeviationConst(r.result, 3, 0, kSize, 1.0), kFloat);
        // the control: the diffuse term alone is what dr-plane-point shows, so the emittance is really there (the difference of the images' means is the emittance)
        const double mean0 = blockMean(r.result, 0, 0, kSize, kSize, 0);
        std::printf("EmissionPlusDiffuse [%s]: mean red %.6f (diffuse mean + 0.1)\n", testHider().c_str(), mean0);
        DR_CHECK(mean0 > kCentre * 0.99 + 0.1 - 0.01);
    }

    void sectionPresence() {
        const Rendered alone = renderScene("dr-vh-presence-alone.rib", rayOptions());
        const Rendered os = renderScene("dr-vh-presence-os.rib", rayOptions());
        const Rendered over = renderScene("dr-vh-presence.rib", rayOptions());
        const bool a = checkRendered("Presence alone", alone, kSize * kSize);
        const bool b = checkRendered("Presence with Os 0.5", os, kSize * kSize);
        const bool c = checkRendered("Presence over a wall", over, kSize * kSize);
        if (!(a && b && c))
            return;
        const double tol = kRelTolerance * kCentre;
        // Oi = Os * presence: opacity 0.5 alone, 0.25 with Os 0.5; the radiance is premultiplied by it
        for (int ch = 0; ch < 3; ++ch) {
            report("Presence alone rgb (0.5 L)", maxDeviation(alone.result, ch, 0, kSize, [](double x, double y) { return 0.5 * lambert(x, y, 2.0); }), tol);
            report("Presence Os 0.5 rgb (0.25 L)", maxDeviation(os.result, ch, 0, kSize, [](double x, double y) { return 0.25 * lambert(x, y, 2.0); }), tol);
        }
        report("Presence alone alpha", maxDeviationConst(alone.result, 3, 0, kSize, alphaOf(0.5)), kFloat);
        report("Presence Os 0.5 alpha", maxDeviationConst(os.result, 3, 0, kSize, alphaOf(0.25)), kFloat);
        // over a lit wall: the layer composite on the hiders that composite; the front object alone on zbuffer (the nearest surface only)
        for (int ch = 0; ch < 3; ++ch) {
            if (isZbuffer())
                report("Presence over a wall rgb (zbuffer: 0.5 L_front)", maxDeviation(over.result, ch, 0, kSize, [](double x, double y) { return 0.5 * lambert(x, y, 2.0); }), tol);
            else
                report("Presence over a wall rgb (0.5 L_front + 0.5 L_wall)", maxDeviation(over.result, ch, 0, kSize, [](double x, double y) { return 0.5 * lambert(x, y, 2.0) + 0.5 * lambert(x, y, 3.0); }), tol);
        }
        report("Presence over a wall alpha", maxDeviationConst(over.result, 3, 0, kSize, 1.0), kFloat);
    }

    // cameraHits: "cells" (the default of every hider's row) or "hits" (the raytrace hider's per-hit camera shading, Phase 9: Direct_Holdout_Full_raytrace_hits)
    void sectionHoldoutFull(const std::string &cameraHits = "cells") {
        const Rendered holdout = renderScene("dr-vh-holdout-full.rib", rayOptions(cameraHits));
        const Rendered matte = renderScene("dr-vh-holdout-full-matte.rib", rayOptions(cameraHits));
        const bool a = checkRendered("HoldoutFull", holdout);
        const bool b = checkRendered("HoldoutFull reference (Matte 1)", matte);
        if (!(a && b))
            return;
        // the hider's matte behaviour, as the attribute gives it: the same image, bit for bit
        DR_CHECK(DR_CHECK_IMAGES("a full-holdout plane against the Matte attribute", holdout.result, matte.result, kSize * kSize, 0.0));
        // the right half of the frame is the lit wall (three below the light)
        const double tol = kRelTolerance * pointPlane(0, 0, kKd, kI, 3.0);
        for (int ch = 0; ch < 3; ++ch)
            report("HoldoutFull wall rgb", maxDeviation(holdout.result, ch, 4, kSize, [](double x, double y) { return lambert(x, y, 3.0); }), tol);
        // the left half: no radiance and the wall hidden, on every hider: zbuffer's matte branch writes colour (0, 0, 0) since GitHub #364 (and alpha 0 since #367)
        for (int ch = 0; ch < 3; ++ch)
            report("HoldoutFull left rgb (no radiance)", maxDeviationConst(holdout.result, ch, 0, 4, 0.0), 0.0);
        if (!isZbuffer())
            report("HoldoutFull left alpha (matte: opacity 0)", maxDeviationConst(holdout.result, 3, 0, 4, 0.0), 0.0);
        // a full holdout is not a partial one
        DR_CHECK_INT(countWarnings(holdout.result, "partial holdout"), 0);
    }

    // `directory` holds the fixture module (the test's fourth argument)
    void sectionHoldoutFullCellFallback(const std::string &directory) {
        const std::string search = "Option \"searchpath\" \"procedural\" [\"" + directory + "\"]\n";
        const int fallbacks0 = stats.numCellFallbackHits.load();
        const Rendered holdout = renderScene("dr-vh-holdout-implicit.rib", rayOptions("cells"), search);
        const int fallbacks = stats.numCellFallbackHits.load() - fallbacks0;
        const Rendered matte = renderScene("dr-vh-holdout-implicit-matte.rib", rayOptions("cells"), search);
        const bool a = checkRendered("HoldoutFullCellFallback", holdout);
        const bool b = checkRendered("HoldoutFullCellFallback reference (Matte 1)", matte);
        if (!(a && b))
            return;
        std::printf("HoldoutFullCellFallback: %d fallback hit(s) in the holdout frame\n", fallbacks);
        // the implicit surface is a fallback hit (it has no cell): the row is about that path, not the cell one
        DR_CHECK(fallbacks > 0);
        DR_CHECK(DR_CHECK_IMAGES("a full-holdout implicit surface (cell fallback) against the Matte attribute", holdout.result, matte.result, kSize * kSize, 0.0));
        // the sphere covers the left column and not the right one: no radiance and no opacity on the left, the lit wall (three below the light) on the right
        const double tol = kRelTolerance * pointPlane(0, 0, kKd, kI, 3.0);
        for (int ch = 0; ch < 3; ++ch) {
            report("HoldoutFullCellFallback wall rgb (right column)", maxDeviation(holdout.result, ch, 7, kSize, [](double x, double y) { return lambert(x, y, 3.0); }), tol);
            report("HoldoutFullCellFallback left rgb (no radiance)", maxDeviationConst(holdout.result, ch, 0, 1, 0.0), 0.0);
        }
        report("HoldoutFullCellFallback left alpha (matte: opacity 0)", maxDeviationConst(holdout.result, 3, 0, 1, 0.0), 0.0);
        DR_CHECK_INT(countWarnings(holdout.result, "partial holdout"), 0);
    }

    void sectionHoldoutPartial() {
        const Rendered r = renderScene("dr-vh-holdout-half.rib", rayOptions());
        if (!checkRendered("HoldoutPartial", r, kSize * kSize))
            return;
        const double tol = kRelTolerance * kCentre;
        for (int ch = 0; ch < 3; ++ch)
            report("HoldoutPartial rgb (0.5 L)", maxDeviation(r.result, ch, 0, kSize, [](double x, double y) { return 0.5 * lambert(x, y, 2.0); }), tol);
        // the opacity is left alone
        report("HoldoutPartial alpha (opacity 1)", maxDeviationConst(r.result, 3, 0, kSize, 1.0), kFloat);
        DR_CHECK_INT(countWarnings(r.result, "Integrator \"direct\": a partial holdout scales the radiance only"), 1);
    }

    void sectionEmissiveRadiance() {
        const Rendered given = renderScene("dr-vh-emissive.rib", rayOptions());
        const Rendered dflt = renderScene("dr-vh-emissive-default.rib", rayOptions());
        const bool a = checkRendered("EmissiveRadiance", given, kSize * kSize);
        const bool b = checkRendered("EmissiveRadiance default", dflt, kSize * kSize);
        if (!(a && b))
            return;
        checkConstantImage("Emissive emittance 0.2 0.4 0.6, Os 0.5", given.result, kEmittance, 0.5, 0.5);
        const double one[3] = {1.0, 1.0, 1.0};
        checkConstantImage("Emissive default emittance, Os 0.5", dflt.result, one, 0.5, 0.5);
    }

    void sectionEmissiveIgnoresLights() {
        const Rendered plain = renderScene("dr-vh-emissive.rib", rayOptions());
        const Rendered bright = renderScene("dr-vh-emissive-bright.rib", rayOptions());
        const bool a = checkRendered("EmissiveIgnoresLights", plain, kSize * kSize);
        const bool b = checkRendered("EmissiveIgnoresLights, bright lights", bright, kSize * kSize);
        if (!(a && b))
            return;
        DR_CHECK(DR_CHECK_IMAGES("an emissive plane under another set of lights", plain.result, bright.result, kSize * kSize, 0.0));
        checkConstantImage("Emissive under bright lights", bright.result, kEmittance, 0.5, 0.5);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    // the optional third argument is "hits" for the HoldoutFull section on the raytrace hider (Direct_Holdout_Full_raytrace_hits)
    const bool hits = argc == 4 && std::string(argv[3]) == "hits";
    const bool fallback = which == "HoldoutFullCellFallback";
    if ((argc != 3 && !(argc == 4 && hits && which == "HoldoutFull") && !(argc == 4 && fallback)) || !selectHider(argv[2]) || ((hits || fallback) && testHider() != "raytrace")) {
        std::printf("usage: test_emission_presence_holdout <Emission|EmissionPlusDiffuse|Presence|HoldoutFull|HoldoutPartial|EmissiveRadiance|EmissiveIgnoresLights> <reyes|zbuffer|raytrace> [hits: HoldoutFull on raytrace only]\n"
                    "       test_emission_presence_holdout HoldoutFullCellFallback raytrace <directory of the implicit fixture module>\n");
        return 2;
    }
    DR_CHECK(registerTreeVehicle());
    std::string name;
    if (which == "Emission") {
        sectionEmission();
        name = "Direct_Emission_";
    }
    else if (which == "EmissionPlusDiffuse") {
        sectionEmissionPlusDiffuse();
        name = "Direct_EmissionPlusDiffuse_";
    }
    else if (which == "Presence") {
        sectionPresence();
        name = "Direct_Presence_";
    }
    else if (which == "HoldoutFull") {
        sectionHoldoutFull(hits ? "hits" : "cells");
        name = "Direct_Holdout_Full_";
    }
    else if (fallback) {
        sectionHoldoutFullCellFallback(argv[3]);
        name = "Direct_Holdout_Full_CellFallback_";
    }
    else if (which == "HoldoutPartial") {
        sectionHoldoutPartial();
        name = "Direct_Holdout_Partial_";
    }
    else if (which == "EmissiveRadiance") {
        sectionEmissiveRadiance();
        name = "Direct_Emissive_Radiance_";
    }
    else if (which == "EmissiveIgnoresLights") {
        sectionEmissiveIgnoresLights();
        name = "Direct_Emissive_IgnoresLights_";
    }
    else {
        std::printf("unknown section %s\n", which.c_str());
        return 2;
    }
    return DR_RESULT((name + testHider() + (hits ? "_hits" : "")).c_str());
}
