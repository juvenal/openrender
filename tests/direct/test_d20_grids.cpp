/*
 * Spec 042, Phase 5 (T096), the D20 rows of the rasterizers (label direct_d20; contracts/visibility-samples.md section 8): geometry per hit, material per cell, lighting per
 * visibility sample, on the reyes and zbuffer hiders. The rasterizers record, per visible fragment, a reference to the material (a grid, a vertex, bilinear weights, a time)
 * instead of a lit colour; at the bucket's end, before the composite, the hider rebuilds each sample, lights it with the integrator and writes the colour back.
 *
 *   HookClassicInert        a frame without the direct integrator: no bucket is a direct bucket, no reference, pool block, per-sample key array, pin or tree field exists, the generated
 *                           stochasticPrimitives.h is byte for byte the Phase 4 file (SHA-256 of tests/direct/fixtures), RASTER_DEFERRED_LIGHTING sits above RASTER_GLOBAL_MASK
 *   MixedSurfaceOverBxdf    a Surface sphere and a Bxdf plane: the sphere's fragments carry no reference (a stale one would light the sphere as the plane), whatever the draw order, and a
 *                           half-opaque sphere over the plane composites as sphere + (1 - alpha) plane (reyes)
 *   PointsCaptured          a Bxdf point set (0-D, no grid quads) is deferred too: every pixel is the closed form
 *   PinLifetime             the grid a fragment refers to outlives the flush that would delete it, until the bucket's resolve has run
 *   ReconstructCorners      the P, Ng and I the estimator is handed (a spy integrator) are the surface's, at samples between the vertices
 *   TransparentLayers       three Bxdf planes, two half-present, composite as a closed form; every layer's sample has its own key
 *   Constant                ShadingInterpolation "constant": a cell takes its v0 corner's tree (two levels of Cs against many with "smooth")
 *   ZbufferTime0            the z-buffer shades at time 0 (RQ5): a receding plane is lit at its shutter-open position
 *   TreeFieldLifetime       every CTreeField of a frame is deleted with its grid: none is alive when the session is over, and some were alive in it
 *   RasterEndOnly           resolveVisibilitySamples is called from rasterEnd only (never from the deep shadow path), once, in stochastic.cpp and zbuffer.cpp
 *
 * Usage: test_d20_grids <Section> [reyes|zbuffer]. Each section's rows are D20_<Section>_<hider>; HookClassicInert, ZbufferTime0, TreeFieldLifetime and RasterEndOnly have no hider
 * in their name where they are not about one (see the registrations). D20_Motion_reyes and D20_FrameConsumerRefusesGrids_{reyes,zbuffer} are in test_d20_units.cpp.
 * Red on the Phase 4 tree: does not build (hiders/deferredReport.h does not exist).
 */
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "../gi_split/gi_testkit.h"
#include "directHarness.h"
#include "hiders/deferredReport.h"
#include "hiders/treeField.h"
#include "mcSeeds.h"
#include "phase3Support.h"
#include "phase4Support.h"
#include "phase5Support.h"
#include "transport/integratorAbi.hpp"
#include "transport/transportServices.h"

using namespace directtest;

namespace {

    constexpr int kSize = 8;
    constexpr double kKd = 0.8, kI = 10.0;
    constexpr double kRelTolerance = 1.5e-4; // Phase 3's bound, the same scenes and closed forms
    const std::string kDirect = "Integrator \"direct\"\n"; // the Phase 4 scenes carry no Integrator statement

    // ---- the spy integrator: the direct integrator's table with a render that records what it is handed ------------------------------------

    struct SpyLog {
            std::mutex lock;
            std::vector<std::array<float, 9>> samples; // P, Ng, I
    };
    SpyLog &spyLog() {
        static SpyLog log;
        return log;
    }

    OrStatus spyRender(OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work) {
        if (work != nullptr && work->P != nullptr && work->I != nullptr && work->Ng != nullptr) {
            SpyLog &log = spyLog();
            std::lock_guard<std::mutex> l(log.lock);
            for (int i = 0; i < work->n; ++i)
                log.samples.push_back({work->P[3 * i], work->P[3 * i + 1], work->P[3 * i + 2], work->Ng[3 * i], work->Ng[3 * i + 1], work->Ng[3 * i + 2], work->I[3 * i],
                                       work->I[3 * i + 1], work->I[3 * i + 2]});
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

    SessionOptions grid(const std::string &hider, int size = kSize) { return optionsFor(hider, "rslo", 1, "cells", size); }

    // A rendered frame is evidence only if it ran under the integrator and clean
    bool direct(const char *what, const FbFrame &f, int wantLit = -1) {
        bool ok = true;
        if (f.result.errors != 0) {
            std::printf("FAIL: %s: %d error(s); first: %s", what, f.result.errors, f.result.errorTexts.empty() ? "?\n" : f.result.errorTexts[0].c_str());
            ok = false;
        }
        if (!accepted(f)) {
            std::printf("FAIL: %s: the frame did not run under the direct integrator (create %llu, prepare %llu, finish %llu)\n", what, (unsigned long long)f.delta.create,
                        (unsigned long long)f.delta.prepare, (unsigned long long)f.delta.finish);
            ok = false;
        }
        if (f.delta.render <= 0) {
            std::printf("FAIL: %s: the integrator's render slot was never called\n", what);
            ok = false;
        }
        const int lit = litCount(f.result);
        if (wantLit < 0 ? lit == 0 : lit != wantLit) {
            std::printf("FAIL: %s: %d lit pixel(s), expected %s\n", what, lit, wantLit < 0 ? "some" : std::to_string(wantLit).c_str());
            ok = false;
        }
        if (!ok)
            DR_CHECK(false);
        return ok;
    }

    // ---- HookClassicInert ---------------------------------------------------------------------------------------------------------------

    void sectionHookClassicInert() {
        for (const char *hider : {"reyes", "zbuffer"}) {
            DeferredLog::Scope log;
            const FbFrame f = renderFb("dr-fb-mixed-plane.rib", grid(hider)); // no Integrator statement: the classic integrator
            const std::string what = std::string("HookClassicInert ") + hider;
            DR_CHECK_INT(f.result.errors, 0);
            DR_CHECK_INT(f.delta.render, 0);
            DR_CHECK(litCount(f.result) > 0);
            DR_CHECK(log.buckets() > 0); // the body ran: the observer saw the frame's buckets
            DR_CHECK_INT((int)log.directBuckets(), 0);
            DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.deferred; }), 0);
            DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.poolBlocks; }), 0);
            DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.keyEntries; }), 0);
            DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.pinsTaken; }), 0);
            DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.liveTreeFields; }), 0);
            std::printf("%s: %zu bucket(s), none direct, no reference, pool block, key, pin or tree field\n", what.c_str(), log.buckets());
        }
        // the generated rasterizer file is the Phase 4 file byte for byte: the hook is a runtime test, not a dispatch bit
        gitest::Bytes bytes;
        DR_CHECK(gitest::readFile(std::string(DR_SOURCE_DIR) + "/src/ri/hiders/stochasticPrimitives.h", bytes));
        const std::string sum = gitest::sha256Hex(bytes);
        std::string want = readSourceFile("tests/direct/fixtures/stochasticPrimitives.sha256");
        want = want.substr(0, want.find_first_of(" \t\r\n"));
        std::printf("HookClassicInert: stochasticPrimitives.h %s (fixture %s)\n", sum.c_str(), want.c_str());
        DR_CHECK(!want.empty() && sum == want);
        // the flag is above RASTER_GLOBAL_MASK (a grid's flags are masked by it for dispatch) and is no dispatch bit
        const std::string flags = readSourceFile("src/ri/hiders/rasterFlags.h");
        const size_t mask = flags.find("RASTER_GLOBAL_MASK = (1 << 10) - 1");
        const size_t flag = flags.find("RASTER_DEFERRED_LIGHTING = 1 << 15");
        DR_CHECK(mask != std::string::npos && flag != std::string::npos && flag > mask);
    }

    // ---- MixedSurfaceOverBxdf -----------------------------------------------------------------------------------------------------------

    void sectionMixedSurfaceOverBxdf(const std::string &hider) {
        const SessionOptions o = grid(hider);
        DeferredLog::Scope log;
        const FbFrame both = renderFb("dr-fb-mixed.rib", o, kDirect);
        const FbFrame plane = renderFb("dr-fb-mixed-plane.rib", o, kDirect);
        const FbFrame sphere = renderFb("dr-fb-mixed-sphere.rib", o, kDirect);
        const FbFrame reversed = renderFb("dr-d20-reversed.rib", o, kDirect);
        if (!(direct("Mixed both", both) && direct("Mixed plane", plane, kSize * kSize) && direct("Mixed reversed", reversed)) || sphere.result.errors != 0) {
            DR_CHECK(false);
            return;
        }
        DR_CHECK(log.directBuckets() > 0);
        DR_CHECK(log.total([](const SDeferredReport &r) { return r.deferred; }) > 0);
        DR_CHECK(log.total([](const SDeferredReport &r) { return r.nullRefs; }) > 0); // the Surface sphere's fragments have none
        DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.stale; }), 0);
        const bool opacityWritten = hider != "zbuffer";
        int full = 0, none = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px) {
                const int cover = sphereCoverage(hider, sphere.result, px, py, kSize);
                const FbFrame *want = cover == 1 ? &sphere : (cover == 0 ? &plane : nullptr);
                if (want == nullptr)
                    continue;
                (cover == 1 ? full : none) += 1;
                for (int c = 0; c < (opacityWritten ? 4 : 3); ++c) {
                    DR_CHECK_BITS(pixelAt(both.result, px, py, c), pixelAt(want->result, px, py, c));     // the sphere's pixel is the sphere's, the plane's the plane's
                    DR_CHECK_BITS(pixelAt(reversed.result, px, py, c), pixelAt(want->result, px, py, c)); // in either draw order
                }
            }
        std::printf("MixedSurfaceOverBxdf %s: %d fully covered and %d uncovered pixel(s) compared, bit for bit, in both draw orders\n", hider.c_str(), full, none);
        DR_CHECK(full >= 8 && none >= 8);
        {
            // a tilted Bxdf plane is drawn before the sphere (its bound reaches in front of the sphere) and lies behind the sphere over the window's right half: the sphere's opaque store
            // overwrites the plane's sample, which holds the plane's reference unless every store of a Surface fragment writes its (null) one. Right of the axis the sphere's pixels are the
            // sphere's alone, as they are with no plane at all.
            const FbFrame slope = renderFb("dr-d20-slope.rib", o, kDirect);
            if (!direct("Mixed slope", slope)) {
                DR_CHECK(false);
                return;
            }
            int checked = 0;
            for (int py = 0; py < kSize; ++py)
                for (int px = kSize / 2; px < kSize; ++px) {
                    if (sphereCoverage(hider, sphere.result, px, py, kSize) != 1)
                        continue;
                    for (int c = 0; c < (opacityWritten ? 4 : 3); ++c)
                        DR_CHECK_BITS(pixelAt(slope.result, px, py, c), pixelAt(sphere.result, px, py, c));
                    ++checked;
                }
            std::printf("MixedSurfaceOverBxdf %s: %d sphere pixel(s) behind which the tilted plane lies equal the sphere alone, bit for bit\n", hider.c_str(), checked);
            DR_CHECK(checked >= 4);
        }
        if (hider != "reyes")
            return; // the z-buffer keeps one opaque sample per position: no layers
        // a half-opaque Surface sphere over the Bxdf plane: sphere (premultiplied) + (1 - alpha) * plane, in either order
        const FbFrame transSphere = renderFb("dr-d20-trans-sphere.rib", o, kDirect);
        for (const char *scene : {"dr-d20-trans.rib", "dr-d20-trans-plane-last.rib"}) {
            const FbFrame t = renderFb(scene, o, kDirect);
            if (!direct(scene, t) || transSphere.result.errors != 0) {
                DR_CHECK(false);
                continue;
            }
            int checked = 0;
            double worst = 0;
            for (int py = 0; py < kSize; ++py)
                for (int px = 0; px < kSize; ++px) {
                    if (sphereCoverage(hider, sphere.result, px, py, kSize) != 1)
                        continue;
                    const double alpha = pixelAt(transSphere.result, px, py, 3);
                    for (int c = 0; c < 3; ++c) {
                        const double expected = pixelAt(transSphere.result, px, py, c) + (1.0 - alpha) * pixelAt(plane.result, px, py, c);
                        worst = std::max(worst, std::fabs((double)pixelAt(t.result, px, py, c) - expected));
                    }
                    ++checked;
                }
            std::printf("MixedSurfaceOverBxdf reyes %s: %d pixel(s), max |composite - (sphere + (1 - alpha) plane)| = %.3e (limit 1e-5)\n", scene, checked, worst);
            DR_CHECK(checked >= 8);
            DR_CHECK(worst <= 1e-5);
        }
    }

    // ---- PointsCaptured -----------------------------------------------------------------------------------------------------------------

    void sectionPointsCaptured(const std::string &hider) {
        DeferredLog::Scope log;
        const FbFrame f = renderFb("dr-points.rib", grid(hider));
        if (!direct("PointsCaptured", f, kSize * kSize))
            return;
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px)
                for (int c = 0; c < 3; ++c)
                    worst = std::max(worst, std::fabs((double)pixelAt(f.result, px, py, c) - pointPlane(0, 0, kKd, kI, 2.0)));
        std::printf("PointsCaptured %s: max |pixel - 2.0| = %.3e (limit 1e-5)\n", hider.c_str(), worst);
        DR_CHECK(worst <= 1e-5);
        DR_CHECK(log.total([](const SDeferredReport &r) { return r.deferred; }) > 0); // the points were deferred, not lit at their shading
    }

    // ---- PinLifetime --------------------------------------------------------------------------------------------------------------------

    void sectionPinLifetime(const std::string &hider) {
        DeferredLog::Scope log;
        // 32 x 32 pixels in buckets of 8 x 8: the large plane is drawn by every one of the sixteen buckets, so a grid is pinned by several and freed by the last
        const FbFrame f = renderFb("dr-fb-mixed.rib", grid(hider, 32), "Option \"limits\" \"bucketsize\" [8 8]\n" + kDirect);
        if (!direct("PinLifetime", f))
            return;
        std::printf("PinLifetime %s: %zu bucket(s)\n", hider.c_str(), log.buckets());
        DR_CHECK(log.buckets() >= 16);
        const long pins = log.total([](const SDeferredReport &r) { return r.pinsTaken; });
        const long last = log.total([](const SDeferredReport &r) { return r.pinsLastRef; });
        std::printf("PinLifetime %s: %ld pin(s) taken, %ld of them the last reference when released\n", hider.c_str(), pins, last);
        DR_CHECK(pins >= (long)log.buckets()); // every bucket drew the plane
        DR_CHECK(last > 0); // without the pin the flush of the primitive queues would have deleted these grids before the resolve
        DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.stale; }), 0);
        DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.pinsTaken - r.pinsReleased; }), 0);
    }

    // ---- ReconstructCorners -------------------------------------------------------------------------------------------------------------

    void sectionReconstructCorners(const std::string &hider) {
        {
            std::lock_guard<std::mutex> l(spyLog().lock);
            spyLog().samples.clear();
        }
        const FbFrame f = renderFb("dr-wo-pinhole.rib", grid(hider));
        if (!direct("ReconstructCorners", f))
            return;
        std::lock_guard<std::mutex> l(spyLog().lock);
        const size_t n = spyLog().samples.size();
        DR_CHECK(n >= (size_t)(kSize * kSize));
        double worstZ = 0, worstI = 0, worstN = 0;
        std::set<std::pair<float, float>> distinct;
        for (const auto &s : spyLog().samples) {
            worstZ = std::max(worstZ, std::fabs((double)s[2] - 3.0)); // the plane is z = 3
            const double lp = std::sqrt((double)s[0] * s[0] + (double)s[1] * s[1] + (double)s[2] * s[2]);
            const double li = std::sqrt((double)s[6] * s[6] + (double)s[7] * s[7] + (double)s[8] * s[8]);
            for (int k = 0; k < 3; ++k)
                worstI = std::max(worstI, std::fabs(s[6 + k] / li - s[k] / lp));
            const double ln = std::sqrt((double)s[3] * s[3] + (double)s[4] * s[4] + (double)s[5] * s[5]);
            worstN = std::max(worstN, std::fabs(ln - 1.0));
            worstN = std::max(worstN, std::fabs(std::fabs((double)s[5]) - 1.0)); // the plane's normal is +-z
            distinct.insert({s[0], s[1]});
        }
        std::printf("ReconstructCorners %s: %zu sample(s), %zu distinct (x, y); max |P.z - 3| %.3e, max |I/|I| - P/|P|| %.3e, max normal error %.3e (limit 1e-5 each)\n", hider.c_str(), n,
                    distinct.size(), worstZ, worstI, worstN);
        DR_CHECK(worstZ <= 1e-5);
        DR_CHECK(worstI <= 1e-5);
        DR_CHECK(worstN <= 1e-5);
        DR_CHECK(distinct.size() >= n - n / 100); // blended positions between the vertices: every sample has a position of its own, not the position of a vertex of its grid
    }

    // ---- TransparentLayers --------------------------------------------------------------------------------------------------------------

    void sectionTransparentLayers() {
        DeferredLog::Scope log;
        const FbFrame f = renderFb("dr-d20-layers.rib", grid("reyes"));
        if (!direct("TransparentLayers", f, kSize * kSize))
            return;
        // a1 L1 + (1 - a1) (a2 L2 + (1 - a2) L3) with the planes at heights 2.2, 2.6 and 3.0 over the light
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px) {
                const double expected = pixelMean(px, py, kSize, 0.05, [](double x, double y) {
                    return 0.5 * pointPlane(x, y, kKd, kI, 2.2) + 0.25 * pointPlane(x, y, kKd, kI, 2.6) + 0.25 * pointPlane(x, y, kKd, kI, 3.0);
                });
                for (int c = 0; c < 3; ++c)
                    worst = std::max(worst, std::fabs((double)pixelAt(f.result, px, py, c) - expected));
            }
        const double centre = 0.5 * pointPlane(0, 0, kKd, kI, 2.2) + 0.25 * pointPlane(0, 0, kKd, kI, 2.6) + 0.25 * pointPlane(0, 0, kKd, kI, 3.0);
        std::printf("TransparentLayers: max |pixel - closed form| = %.3e (limit %.3e)\n", worst, kRelTolerance * centre);
        DR_CHECK(worst <= kRelTolerance * centre);
        DR_CHECK(log.total([](const SDeferredReport &r) { return r.layerFragments; }) > 0); // layers beyond the first exist
        DR_CHECK_INT((int)log.total([](const SDeferredReport &r) { return r.duplicateKeys; }), 0); // and each has its own key
    }

    // ---- Constant -----------------------------------------------------------------------------------------------------------------------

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

    void sectionConstant(const std::string &hider) {
        const FbFrame constant = renderFb("dr-interp-constant.rib", grid(hider));
        const FbFrame smooth = renderFb("dr-interp-smooth.rib", grid(hider));
        if (!(direct("Constant", constant, kSize * kSize) && direct("Constant control (smooth)", smooth, kSize * kSize)))
            return;
        const std::vector<double> lc = levels(constant.result), ls = levels(smooth.result);
        std::printf("Constant %s: %zu level(s) of Cs under constant, %zu under smooth\n", hider.c_str(), lc.size(), ls.size());
        DR_CHECK(ls.size() >= 6);
        DR_CHECK_INT((int)lc.size(), 2);
        for (double l : lc)
            DR_CHECK(std::fabs(l - 0.2) < 0.02 || std::fabs(l - 0.6) < 0.02);
    }

    // ---- ZbufferTime0 -------------------------------------------------------------------------------------------------------------------

    void sectionZbufferTime0() {
        const FbFrame f = renderFb("dr-motion.rib", grid("zbuffer"));
        if (!direct("ZbufferTime0", f, kSize * kSize))
            return;
        double worst = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px)
                for (int c = 0; c < 3; ++c)
                    worst = std::max(worst, std::fabs((double)pixelAt(f.result, px, py, c) - pixelMean(px, py, kSize, 0.05, [](double x, double y) { return pointPlane(x, y, kKd, kI, 2.0); })));
        const double centre = pointPlane(0, 0, kKd, kI, 2.0);
        std::printf("ZbufferTime0: max |pixel - closed form at the shutter-open position| = %.3e (limit %.3e)\n", worst, kRelTolerance * centre);
        DR_CHECK(worst <= kRelTolerance * centre);
    }

    // ---- TreeFieldLifetime --------------------------------------------------------------------------------------------------------------

    void sectionTreeFieldLifetime() {
        for (const char *hider : {"reyes", "zbuffer"}) {
            for (const char *scene : {"dr-plane-near.rib", "dr-motion.rib"}) {
                DeferredLog::Scope log;
                const FbFrame f = renderFb(scene, grid(hider));
                const std::string what = std::string("TreeFieldLifetime ") + hider + " " + scene;
                if (!direct(what.c_str(), f))
                    continue;
                long peak = 0;
                {
                    std::lock_guard<std::mutex> l(DeferredLog::instance().lock);
                    for (const SDeferredReport &r : DeferredLog::instance().reports)
                        peak = std::max<long>(peak, r.liveTreeFields);
                }
                std::printf("%s: %ld tree field(s) alive at the most, %d after the session\n", what.c_str(), peak, CTreeField::liveFields());
                DR_CHECK(peak > 0);
                DR_CHECK_INT(CTreeField::liveFields(), 0);
            }
        }
    }

    // ---- RasterEndOnly ------------------------------------------------------------------------------------------------------------------

    std::string stripComments(const std::string &text) {
        std::string out;
        for (size_t i = 0; i < text.size();) {
            if (text.compare(i, 2, "//") == 0) {
                while (i < text.size() && text[i] != '\n')
                    ++i;
            }
            else if (text.compare(i, 2, "/*") == 0) {
                const size_t e = text.find("*/", i + 2);
                i = e == std::string::npos ? text.size() : e + 2;
            }
            else
                out += text[i++];
        }
        // the preprocessor lines go too, with their continuations: a macro body may open a brace that another closes (stochastic.cpp's loops), which no brace count of the text can balance
        std::string code;
        for (size_t i = 0; i < out.size();) {
            const size_t end = out.find('\n', i);
            const size_t stop = end == std::string::npos ? out.size() : end + 1;
            size_t first = out.find_first_not_of(" \t", i);
            if (first != std::string::npos && first < stop && out[first] == '#') {
                // a directive and every line it continues with a trailing backslash
                size_t at = i;
                while (true) {
                    const size_t e = out.find('\n', at);
                    if (e == std::string::npos) {
                        at = out.size();
                        break;
                    }
                    const bool continued = e > at && out[e - 1] == '\\';
                    at = e + 1;
                    if (!continued)
                        break;
                }
                i = at;
                continue;
            }
            code.append(out, i, stop - i);
            i = stop;
        }
        return code;
    }

    // The brace-balanced body of the first definition whose signature text is `signature` (the position of the opening brace to its match); empty when absent
    std::pair<size_t, size_t> bodyOf(const std::string &text, const std::string &signature) {
        size_t at = text.find(signature);
        while (at != std::string::npos) {
            const size_t open = text.find_first_of("{;", at);
            if (open != std::string::npos && text[open] == '{') {
                int depth = 0;
                for (size_t i = open; i < text.size(); ++i) {
                    depth += text[i] == '{' ? 1 : (text[i] == '}' ? -1 : 0);
                    if (depth == 0)
                        return {open, i};
                }
            }
            at = text.find(signature, at + 1);
        }
        return {std::string::npos, std::string::npos};
    }

    int countCalls(const std::string &text) {
        int n = 0;
        for (size_t at = text.find("resolveVisibilitySamples("); at != std::string::npos; at = text.find("resolveVisibilitySamples(", at + 1)) {
            const size_t lineStart = text.rfind('\n', at) == std::string::npos ? 0 : text.rfind('\n', at) + 1;
            const std::string prefix = text.substr(lineStart, at - lineStart);
            if (prefix.find("::") != std::string::npos && prefix.find("CHider::") != std::string::npos)
                continue; // the definition
            n += 1;
        }
        return n;
    }

    void sectionRasterEndOnly() {
        for (const char *file : {"stochastic.cpp", "zbuffer.cpp"}) {
            const std::string text = stripComments(readSourceFile(std::string("src/ri/hiders/") + file));
            const std::string cls = std::string(file) == "zbuffer.cpp" ? "CZbuffer" : "CStochastic";
            const auto end = bodyOf(text, cls + "::rasterEnd(");
            DR_CHECK(end.first != std::string::npos);
            if (end.first == std::string::npos)
                continue;
            DR_CHECK_INT(countCalls(text), 1);
            const size_t call = text.find("resolveVisibilitySamples(", end.first);
            DR_CHECK(call != std::string::npos && call < end.second); // the one call is inside rasterEnd
            const std::string body = text.substr(end.first, end.second - end.first);
            const size_t deep = body.find("DEEP_SHADOW");
            DR_CHECK(deep == std::string::npos || call - end.first > deep); // after the deep shadow path
            const auto dsc = bodyOf(text, "deepShadowCompute(");
            DR_CHECK(dsc.first == std::string::npos || text.find("resolveVisibilitySamples(", dsc.first) == std::string::npos || text.find("resolveVisibilitySamples(", dsc.first) > dsc.second);
        }
        // and no other hider source calls it
        int others = 0;
        for (const auto &entry : std::filesystem::directory_iterator(std::string(DR_SOURCE_DIR) + "/src/ri/hiders")) {
            const std::string name = entry.path().filename().string();
            if (entry.path().extension() != ".cpp" || name == "stochastic.cpp" || name == "zbuffer.cpp")
                continue;
            std::ifstream in(entry.path());
            const std::string text = stripComments(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
            others += countCalls(text);
        }
        std::printf("RasterEndOnly: %d call(s) outside stochastic.cpp and zbuffer.cpp\n", others);
        DR_CHECK_INT(others, 0);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string hider = argc > 2 ? argv[2] : "";
    const bool gridHider = hider == "reyes" || hider == "zbuffer";
    std::string name = "D20_" + which + (hider.empty() ? "" : "_" + hider);
    if (which == "HookClassicInert")
        sectionHookClassicInert();
    else if (which == "TransparentLayers" && hider == "reyes")
        sectionTransparentLayers();
    else if (which == "ZbufferTime0" && hider.empty())
        sectionZbufferTime0();
    else if (which == "TreeFieldLifetime" && hider.empty())
        sectionTreeFieldLifetime();
    else if (which == "RasterEndOnly" && hider.empty())
        sectionRasterEndOnly();
    else if (gridHider && which == "MixedSurfaceOverBxdf")
        sectionMixedSurfaceOverBxdf(hider);
    else if (gridHider && which == "PointsCaptured")
        sectionPointsCaptured(hider);
    else if (gridHider && which == "PinLifetime")
        sectionPinLifetime(hider);
    else if (gridHider && which == "ReconstructCorners")
        sectionReconstructCorners(hider);
    else if (gridHider && which == "Constant")
        sectionConstant(hider);
    else {
        std::printf("usage: test_d20_grids <HookClassicInert|TreeFieldLifetime|RasterEndOnly|ZbufferTime0|TransparentLayers reyes|{MixedSurfaceOverBxdf|PointsCaptured|PinLifetime|ReconstructCorners|Constant} reyes|zbuffer>\n");
        return 2;
    }
    return DR_RESULT(name.c_str());
}
