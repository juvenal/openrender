/*
 * Spec 042, Phase 3 (T066), Direct_Hits_*_raytrace, Direct_Atmosphere_{raytrace,hits} (label direct; research R1, contracts/visibility-samples.md section 2):
 * the paths that are not the 054 cells. A hit that no cell serves reaches the integrator's frame consumer, which lights it in the batch's own state.
 *
 *   CameraHitsHits   Option "shadingrate" "string camerahits" ["hits"]: the closed form of dr-plane-point (FR-033)
 *   SecondaryHit     a classic Surface (dr_probe) at z = 1 whose trace(), environment("raytrace") or one-sample gather() finds the Bxdf plane at z = 2: the hit is
 *                    lit in line by the same estimator, so the Surface's pixel is the plane's radiance at the hit under a light 3 above it
 *   PointHit         one Bxdf point wider than the frame, lit as a 0-D point set: every pixel is 0.8 * 10 / 4
 *   CellFallbackHit  the same point under "cells": a point has no cell (gotcha 50), so the camera hit takes the per-hit fallback and is lit by the consumer
 *   Atmosphere       a fog over the lit plane equals the same fog over the lit colour (FR-021, contracts/estimator-and-cells.md section 3), under cells and hits
 *   VolumeNotice     Interior bound on a Bxdf object: one notice per frame, and the object renders lit as without it
 *
 * Red on the Phase 2 tree: `direct` is refused on raytrace (the first assertion of each test names it).
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "directHarness.h"
#include "phase3Support.h"

using namespace directtest;

namespace {

    constexpr int kSize = 8;
    constexpr double kKd = 0.8, kI = 10.0;
    constexpr double kRelTolerance = 1.5e-4; // the closed-form tolerance of test_closed_forms.cpp, relative to the centre value

    double maxDeviation(const SessionResult &r, double window, const std::function<double(double, double)> &form) {
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px)
                for (int c = 0; c < 3; ++c)
                    worst = std::max(worst, std::fabs((double)pixelAt(r, px, py, c) - pixelMean(px, py, kSize, window, form)));
        return worst;
    }

    void sectionCameraHitsHits() {
        const Rendered r = renderScene("dr-plane-point.rib", rayOptions("hits"));
        if (!checkRendered("CameraHitsHits", r, kSize * kSize))
            return;
        const double centre = pointPlane(0, 0, kKd, kI, 2.0);
        const double dev = maxDeviation(r.result, 0.05, [](double x, double y) { return pointPlane(x, y, kKd, kI, 2.0); });
        std::printf("CameraHitsHits: max |pixel - closed form| = %.3e (limit %.3e)\n", dev, kRelTolerance * centre);
        DR_CHECK(dev <= kRelTolerance * centre);
    }

    // A secondary hit is compared with the classic render of the same traced scene (a classic matte receiver, the same probe, light, camera hits and samples),
    // at the same relative bound as the primary rows (maintainer decision S1, 2026-12-16). The closed form cannot be the reference here: the classic trace() ray
    // lands off its origin by a per-pixel constant that the pixel's samples never average out (GitHub #362, validation.md "S1 diagnosis"); the rows return to the
    // closed form once it is fixed.
    void sectionSecondaryHit() {
        for (const char *mode : {"trace", "environment", "gather"}) {
            const std::string name = std::string("SecondaryHit ") + mode;
            const Rendered r = renderScene(std::string("dr-secondary-") + mode + ".rib", rayOptions("hits"));
            const Rendered c = renderScene(std::string("dr-secondary-") + mode + "-classic.rib", rayOptions("hits"));
            if (!checkRendered(name.c_str(), r, kSize * kSize))
                continue;
            if (c.result.errors != 0 || c.renders != 0 || litPixels(c.result) != kSize * kSize) {
                std::printf("FAIL: %s: the classic reference did not render cleanly (%d error(s), %d direct render(s), %d lit pixel(s))\n", name.c_str(), c.result.errors, c.renders,
                            litPixels(c.result));
                DR_CHECK(false);
                continue;
            }
            const double centre = pointPlane(0, 0, kKd, kI, 3.0);
            double worst = 0;
            for (int py = 0; py < kSize; ++py)
                for (int px = 0; px < kSize; ++px)
                    for (int ch = 0; ch < 3; ++ch)
                        worst = std::max(worst, std::fabs((double)pixelAt(r.result, px, py, ch) - (double)pixelAt(c.result, px, py, ch)));
            std::printf("%s: max |direct - classic| = %.3e (limit %.3e)\n", name.c_str(), worst, kRelTolerance * centre);
            DR_CHECK(worst <= kRelTolerance * centre);
        }
    }

    void sectionPoint(const char *cameraHits, const char *what) {
        const Rendered r = renderScene("dr-points.rib", rayOptions(cameraHits));
        if (!checkRendered(what, r, kSize * kSize))
            return;
        const double dev = maxDeviation(r.result, 0.05, [](double, double) { return pointPlane(0, 0, kKd, kI, 2.0); });
        std::printf("%s: max |pixel - 2.0| = %.3e (limit 1e-5)\n", what, dev);
        DR_CHECK(dev <= 1e-5);
    }

    void sectionAtmosphere(const char *cameraHits) {
        const Rendered lit = renderScene("dr-fog-lit.rib", rayOptions(cameraHits));
        const Rendered flat = renderScene("dr-fog-flat.rib", rayOptions(cameraHits));
        if (!checkRendered("Atmosphere lit", lit, kSize * kSize))
            return;
        DR_CHECK_INT(flat.result.errors, 0);
        DR_CHECK_INT(litPixels(flat.result), kSize * kSize);
        // the fog of the lit colour (2.0, 4e-5 of variation over the window), within the closed-form tolerance
        const double tol = 2 * kRelTolerance * 2.0;
        DR_CHECK(DR_CHECK_IMAGES("fog over the lit plane against fog over the lit colour", lit.result, flat.result, kSize * kSize, tol));
        // the fog is not a no-op and is not applied to black: the pixel is neither the unfogged 2.0 nor the background alone
        const float p = pixelAt(lit.result, 4, 4, 0);
        DR_CHECK(std::fabs(p - 2.0f) > 0.1f);
        DR_CHECK(p > 0.11f);
    }

    void sectionVolumeNotice() {
        const Rendered plain = renderScene("dr-plane-point.rib", rayOptions("cells"));
        const Rendered volume = renderScene("dr-volume.rib", rayOptions("cells"));
        const bool a = checkRendered("VolumeNotice plain", plain, kSize * kSize);
        const bool b = checkRendered("VolumeNotice bound", volume, kSize * kSize);
        if (!(a && b))
            return;
        const char *text = "volume shaders do not apply to a Bxdf object's own transport";
        DR_CHECK_INT(countWarnings(plain.result, text), 0);
        DR_CHECK_INT(countWarnings(volume.result, text), 1);
        DR_CHECK(DR_CHECK_IMAGES("a Bxdf object with an Interior shader renders as without it", volume.result, plain.result, kSize * kSize, 1e-6));
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string arg = argc > 2 ? argv[2] : "";
    std::string name;
    if (which == "CameraHitsHits") {
        sectionCameraHitsHits();
        name = "Direct_Hits_CameraHitsHits_raytrace";
    }
    else if (which == "SecondaryHit") {
        sectionSecondaryHit();
        name = "Direct_Hits_SecondaryHit_raytrace";
    }
    else if (which == "PointHit") {
        sectionPoint("hits", "PointHit");
        name = "Direct_Hits_PointHit_raytrace";
    }
    else if (which == "CellFallbackHit") {
        sectionPoint("cells", "CellFallbackHit");
        name = "Direct_Hits_CellFallbackHit_raytrace";
    }
    else if (which == "Atmosphere" && (arg == "reyes" || arg == "zbuffer")) {
        // Phase 5 (T097): the atmosphere runs on the lit result in the bucket's resolve (T106); the same scenes and tolerance as the raytrace row
        selectHider(arg);
        sectionAtmosphere("cells");
        name = "Direct_Atmosphere_" + arg;
    }
    else if (which == "Atmosphere" && (arg == "cells" || arg == "hits")) {
        sectionAtmosphere(arg.c_str());
        name = std::string("Direct_Atmosphere_") + (arg == "cells" ? "raytrace" : "hits");
    }
    else if (which == "VolumeNotice") {
        sectionVolumeNotice();
        name = "Direct_Hits_VolumeNotice_raytrace";
    }
    else {
        std::printf("usage: test_per_hit_paths <CameraHitsHits|SecondaryHit|PointHit|CellFallbackHit|Atmosphere cells|hits|reyes|zbuffer|VolumeNotice>\n");
        return 2;
    }
    return DR_RESULT(name.c_str());
}
