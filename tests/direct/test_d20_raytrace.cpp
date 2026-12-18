/*
 * Spec 042, Phase 3 (T067), D20_{DeferredEqualsInline,Constant}_raytrace and D20_WoNotLensRay (label direct_d20; contracts/visibility-samples.md section 8): geometry per hit, material per cell, lighting per
 * visibility sample, on the raytrace hider's 054 cells.
 *
 *   FrameConsumerRefusesGrids  an unarmed camera Grid batch that reaches the integrator's frame consumer is one CODE_BUG per frame and gives black with
 *                              opacity Os; driven by a test-only in-process call of the consumer from inside a live frame's batch
 *   DeferredEqualsInline       dr-plane-near (a light 0.7 above the plane, window +-1) under "cells" against "hits": the same estimator at the same hit
 *                              points, equal within float rounding; the image is not flat, so a grid lit at its vertices would differ
 *   ReconstructCorners         reconstructSample: P, Ng, I, Os and the tree at a cell corner equal that vertex; interior weights blend; two time keys blend
 *   Constant                   ShadingInterpolation "constant" takes each cell's v0 tree (weights (1, 0, 0, 0)): two levels of Cs where "smooth" gives many
 *   WoNotLensRay               the I the estimator is handed is the camera-space position direction of the hit, with a pinhole and with a lens ray
 *   TreeFieldSize              CTreeField: numKeys 1 for a static cell, 2 for the second-stage form, 17 with strata; no other count
 *
 * This executable holds the render sections (DeferredEqualsInline, Constant, WoNotLensRay); the sections that name the new types (the frame consumer,
 * reconstructSample, strataFor, CTreeField) are in test_d20_units.cpp, so that these fail by assertion on the Phase 2 tree and those fail to build.
 * Red on the Phase 2 tree: `direct` is refused on raytrace.
 */
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "directHarness.h"
#include "mcSeeds.h"
#include "phase3Support.h"
#include "transport/integratorAbi.hpp"
#include "transport/transportServices.h"

using namespace directtest;

namespace {

    constexpr int kSize = 8;
    constexpr double kKd = 0.8, kI = 10.0;

    // ---- the spy integrator: the direct integrator's table with a render that records what it is handed ------------------------------------

    struct SpyLog {
            std::mutex lock;
            std::vector<std::array<float, 6>> samples; // P, I
    };
    SpyLog &spyLog() {
        static SpyLog log;
        return log;
    }

    OrStatus spyRender(OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work) {
        if (work != nullptr && work->P != nullptr && work->I != nullptr) {
            SpyLog &log = spyLog();
            std::lock_guard<std::mutex> l(log.lock);
            for (int i = 0; i < work->n; ++i)
                log.samples.push_back({work->P[3 * i], work->P[3 * i + 1], work->P[3 * i + 2], work->I[3 * i], work->I[3 * i + 1], work->I[3 * i + 2]});
        }
        return orIntegratorTableDirect()->render(instance, host, work);
    }

    const OrIntegratorTable *spyTable() {
        static OrIntegratorTable table = *orIntegratorTableDirect();
        table.name = "direct-spy";
        table.render = spyRender;
        return &table;
    }

} // namespace
OR_REGISTER_INTEGRATOR(spyTable)

namespace {

    // ---- helpers ------------------------------------------------------------------------------------------------------------------------

    // ---- DeferredEqualsInline ------------------------------------------------------------------------------------------------------------

    void sectionDeferredEqualsInline() {
        const Rendered cells = renderScene("dr-plane-near.rib", rayOptions("cells"));
        const Rendered hits = renderScene("dr-plane-near.rib", rayOptions("hits"));
        const bool a = checkRendered("DeferredEqualsInline cells", cells, kSize * kSize);
        const bool b = checkRendered("DeferredEqualsInline hits", hits, kSize * kSize);
        if (!(a && b))
            return;
        // the image has a real gradient (the plane is lit from 0.7 above): a vertex-lit grid would not equal a hit-lit one
        float lo = 1e9f, hi = -1e9f;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px) {
                lo = std::min(lo, pixelAt(cells.result, px, py, 0));
                hi = std::max(hi, pixelAt(cells.result, px, py, 0));
            }
        DR_CHECK(hi > 1.5f * lo);
        const ImageComparison c = compareImages(cells.result, hits.result);
        std::printf("DeferredEqualsInline: image range [%.4f, %.4f], max |cells - hits| = %.3e (limit 1e-5)\n", lo, hi, c.maxAbsolute);
        DR_CHECK(DR_CHECK_IMAGES("cells against hits", cells.result, hits.result, kSize * kSize, 1e-5));
    }

    // ---- Constant ---------------------------------------------------------------------------------------------------------------------------

    // The distinct levels of Cs read back from a render of dr-interp-*: the pixel over the closed-form light, per pixel, clustered to 0.02
    std::vector<double> levels(const SessionResult &r) {
        std::vector<double> out;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px) {
                const double light = pixelMean(px, py, kSize, 0.05, [](double x, double y) { return pointPlane(x, y, kKd, kI, 2.0); });
                const double cs = (double)pixelAt(r, px, py, 0) / light;
                bool known = false;
                for (double l : out)
                    known = known || std::fabs(l - cs) < 0.02;
                if (!known)
                    out.push_back(cs);
            }
        return out;
    }

    void sectionConstant() {
        const Rendered constant = renderScene("dr-interp-constant.rib", rayOptions("cells"));
        const Rendered smooth = renderScene("dr-interp-smooth.rib", rayOptions("cells"));
        const bool a = checkRendered("Constant", constant, kSize * kSize);
        const bool b = checkRendered("Constant control (smooth)", smooth, kSize * kSize);
        if (!(a && b))
            return;
        const std::vector<double> lc = levels(constant.result), ls = levels(smooth.result);
        std::printf("Constant: %zu level(s) of Cs under constant, %zu under smooth\n", lc.size(), ls.size());
        DR_CHECK(ls.size() >= 6);         // the control: a smooth patch shows a gradient
        DR_CHECK_INT((int)lc.size(), 2);  // two cells, one level each
        for (double l : lc)               // and the level is the Cs of the cell's v0 corner: 0.2 at u = 0 and 0.6 at u = 0.5
            DR_CHECK(std::fabs(l - 0.2) < 0.02 || std::fabs(l - 0.6) < 0.02);
    }

    // ---- WoNotLensRay -------------------------------------------------------------------------------------------------------------------

    void sectionWoNotLensRay() {
        for (const char *hits : {"cells", "hits"}) {
            for (const char *scene : {"dr-wo-pinhole.rib", "dr-wo-lens.rib"}) {
                {
                    std::lock_guard<std::mutex> l(spyLog().lock);
                    spyLog().samples.clear();
                }
                const Rendered r = renderScene(scene, rayOptions(hits));
                const std::string what = std::string("WoNotLensRay ") + scene + " " + hits;
                if (!checkRendered(what.c_str(), r))
                    continue;
                std::lock_guard<std::mutex> l(spyLog().lock);
                DR_CHECK(spyLog().samples.size() >= (size_t)(kSize * kSize));
                double worst = 0;
                for (const auto &s : spyLog().samples) {
                    const double lp = std::sqrt((double)s[0] * s[0] + (double)s[1] * s[1] + (double)s[2] * s[2]);
                    const double li = std::sqrt((double)s[3] * s[3] + (double)s[4] * s[4] + (double)s[5] * s[5]);
                    for (int k = 0; k < 3; ++k)
                        worst = std::max(worst, std::fabs(s[3 + k] / li - s[k] / lp));
                }
                std::printf("%s: %zu samples, max |I/|I| - P/|P|| = %.3e (limit 1e-5)\n", what.c_str(), spyLog().samples.size(), worst);
                DR_CHECK(worst <= 1e-5);
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "DeferredEqualsInline")
        sectionDeferredEqualsInline();
    else if (which == "Constant")
        sectionConstant();
    else if (which == "WoNotLensRay")
        sectionWoNotLensRay();
    else {
        std::printf("usage: test_d20_raytrace <DeferredEqualsInline|Constant|WoNotLensRay>\n");
        return 2;
    }
    return DR_RESULT(("D20_" + which + (which == "WoNotLensRay" ? "" : "_raytrace")).c_str());
}
