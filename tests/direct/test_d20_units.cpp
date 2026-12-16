/*
 * Spec 042, Phase 3 (T067), D20_{FrameConsumerRefusesGrids,TreeFieldSize} and D20_{ReconstructCorners,Motion}_raytrace (label direct_d20): the unit sections of
 * test_d20_raytrace.cpp's contract (contracts/visibility-samples.md section 8) that name the types T073, T074 and T075 create.
 *
 *   FrameConsumerRefusesGrids  an unarmed camera Grid batch that reaches the integrator's frame consumer is one CODE_BUG per frame and gives black with
 *                              opacity Os; driven by a test-only in-process call of the consumer from inside a live frame's batch
 *   ReconstructCorners         reconstructSample: P, Ng, I, Os and the tree at a cell corner equal that vertex; interior weights blend; two time keys blend
 *   Motion                     strataFor: k = min(floor(16 t), 15) and the blend fraction between keys k and k + 1; then the time-averaged value of a receding plane against its
 *                              closed form (the 17-stratum cells, 30 seeds)
 *   TreeFieldSize              CTreeField: numKeys 1 for a static cell, 2 for the second-stage form, 17 with strata; no other count
 *
 * Red on the Phase 2 tree: does not build (hiders/treeField.h, hiders/visibilitySamples.h and render/directFrameConsumer.h do not exist).
 *
 * Phase 5 (T097): FrameConsumerRefusesGrids and Motion take a trailing hider argument (`reyes`, `zbuffer`; none is raytrace) and register the rows
 * D20_FrameConsumerRefusesGrids_{reyes,zbuffer} and D20_Motion_reyes. The first runs under the classic integrator on that hider (its probe consumer receives the
 * real Grid batch of the frame), so it is green on arrival; the second is red until the rasterizer's strata are lit at the visibility samples.
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "closureBlend.h"
#include "closureBuiltins.h"
#include "closureRegistry.h"
#include "closureTree.h"
#include "common/memory.h"
#include "directHarness.h"
#include "hiders/treeField.h"
#include "hiders/visibilitySamples.h"
#include "mcSeeds.h"
#include "phase3Support.h"
#include "render/directFrameConsumer.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    constexpr int kSize = 8;
    constexpr double kKd = 0.8, kI = 10.0;

    const OrClosureNode *diffuse(ClosureTreeBuilder &b, const float N[3], const float w[3]) {
        ClosureDiffuseBlock d;
        std::memcpy(d.N, N, sizeof(d.N));
        return b.component(kClosureDiffuse, w, &d, sizeof(d));
    }
    const OrClosureComponent *asComponent(const OrClosureNode *n) { return (const OrClosureComponent *)n; }

    // ---- FrameConsumerRefusesGrids ----------------------------------------------------------------------------------------------------

    void sectionFrameConsumerRefusesGrids() {
        int driven = 0;
        CHarnessConsumer probe([&](CShadingContext &ctx, const ClosureBatch &real, CRecorder &) {
            if (driven > 0 || real.numPoints < 1)
                return;
            ++driven;
            CDirectFrameConsumer consumer(orIntegratorTableDirect(), nullptr); // a refusal touches neither the table nor an instance
            DR_CHECK(consumer.wantsOutput());
            const int n = real.numPoints;
            std::vector<float> os((size_t)n * 3, 0.5f), ci((size_t)n * 3, 7.0f), oi((size_t)n * 3, 7.0f);
            ClosureBatch grid = real;
            grid.shape = BatchShape::Grid;
            grid.rayType = RayType::Camera;
            grid.Os = os.data();
            grid.Ci = ci.data();
            grid.Oi = oi.data();
            consumer.consume(ctx, grid);
            consumer.consume(ctx, grid); // the second refusal of the same frame is silent
            for (size_t i = 0; i < ci.size(); ++i) {
                DR_CHECK(ci[i] == 0.0f);   // black, never lit at the vertices
                DR_CHECK(oi[i] == 0.5f);   // opacity Os
            }
        });
        SessionOptions o = rayOptions("hits");
        o.consumer = &probe;
        o.rib = "Projection \"orthographic\"\nWorldBegin\nAttributeBegin\nBxdf \"diffuse\"\nPolygon \"P\" [-4 4 1  4 4 1  4 -4 1  -4 -4 1]\nAttributeEnd\nWorldEnd\n";
        const SessionResult r = runSession(o);
        DR_CHECK_INT(driven, 1); // the body ran
        DR_CHECK_INT(r.errors, 1);
        bool named = false;
        for (const std::string &t : r.errorTexts)
            named = named || t.find("unarmed") != std::string::npos;
        DR_CHECK(named);
    }

    // ---- ReconstructCorners ----------------------------------------------------------------------------------------------------------------

    void setVertex(CTreeField &f, ClosureTreeBuilder &b, int key, int v, float px, float scale) {
        const float N[3] = {0, 0, -1};
        const float w[3] = {0.2f * scale, 0.4f * scale, 0.6f * scale};
        const float P[3] = {px, 2.0f * (float)v, 3.0f};
        const float Ng[3] = {0, 0, -1};
        const float I[3] = {0, 0, 1};
        const float Oi[3] = {0.1f * (v + 1), 0.2f * (v + 1), 0.3f * (v + 1)};
        f.set(key, v, diffuse(b, N, w), P, Ng, I, Oi, 0.1f * (float)v);
    }

    void sectionReconstructCorners() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        CTreeField field(4, 1);
        for (int v = 0; v < 4; ++v)
            setVertex(field, b, 0, v, (float)v, (float)(v + 1));
        const int corner[4] = {0, 1, 2, 3};
        SVisibilitySample s;
        // a corner is that vertex, bit for bit
        for (int c = 0; c < 4; ++c) {
            float w[4] = {0, 0, 0, 0};
            w[c] = 1;
            reconstructSample(field, corner, w, 0, 0.0f, 0.5f, arena, s);
            DR_CHECK_BITS(s.P[0], (float)c);
            DR_CHECK_BITS(s.P[1], 2.0f * (float)c);
            DR_CHECK_BITS(s.Ng[2], -1.0f);
            DR_CHECK_BITS(s.I[2], 1.0f);
            DR_CHECK_BITS(s.Os[1], 0.2f * (c + 1));
            DR_CHECK_BITS(s.holdout, 0.1f * (float)c);
            DR_CHECK(s.tree != nullptr && s.tree->id == kClosureDiffuse);
            if (s.tree != nullptr)
                DR_CHECK_BITS(asComponent(s.tree)->w[1], 0.4f * (float)(c + 1));
        }
        // the interior blends: P, Os, holdout and the colour weight are the means
        const float q[4] = {0.25f, 0.25f, 0.25f, 0.25f};
        reconstructSample(field, corner, q, 0, 0.0f, 0.5f, arena, s);
        DR_CHECK_NEAR(s.P[0], 1.5, 1e-6);
        DR_CHECK_NEAR(s.P[1], 3.0, 1e-6);
        DR_CHECK_NEAR(s.Os[2], 0.3 * 2.5, 1e-6);
        DR_CHECK_NEAR(s.holdout, 0.15, 1e-6);
        DR_CHECK_NEAR(std::sqrt(s.Ng[0] * s.Ng[0] + s.Ng[1] * s.Ng[1] + s.Ng[2] * s.Ng[2]), 1.0, 1e-6);
        DR_CHECK(s.tree != nullptr);
        if (s.tree != nullptr)
            DR_CHECK_NEAR(asComponent(s.tree)->w[2], 0.6 * 2.5, 1e-6);
        // two time keys: key 0 holds P.x = 1 and key 1 P.x = 3 at every vertex; f = 0.25 gives 1.5 under any spatial weights
        CTreeField moving(4, 2);
        for (int v = 0; v < 4; ++v) {
            setVertex(moving, b, 0, v, 1.0f, 1.0f);
            setVertex(moving, b, 1, v, 3.0f, 1.0f);
        }
        reconstructSample(moving, corner, q, 0, 0.25f, 0.5f, arena, s);
        DR_CHECK_NEAR(s.P[0], 1.5, 1e-6);
        const float w1[4] = {1, 0, 0, 0};
        reconstructSample(moving, corner, w1, 0, 1.0f, 0.5f, arena, s);
        DR_CHECK_NEAR(s.P[0], 3.0, 1e-6);
        memoryTini(arena);
    }

    // ---- Motion ----------------------------------------------------------------------------------------------------------------------

    void sectionMotion() {
        struct Case { float t; int key; float f; } cases[] = {{0.0f, 0, 0.0f}, {0.5f, 8, 0.0f}, {0.53125f, 8, 0.5f}, {1.0f, 15, 1.0f}, {0.9999f, 15, 0.9984f}};
        for (const Case &c : cases) {
            int key = -1;
            float f = -1;
            strataFor(c.t, key, f);
            DR_CHECK_INT(key, c.key);
            DR_CHECK_NEAR(f, c.f, 1e-4);
        }
        // the receding plane: z = 1 + 0.5 t, the light 1 behind the camera: the time mean of Kd * I * d / (d^2 + r^2)^(3/2), d = 2 + 0.5 t
        double expected = 0;
        {
            double sum = 0;
            const int steps = 64;
            for (int s = 0; s < steps; ++s) {
                const double d = 2.0 + 0.5 * ((s + 0.5) / steps);
                for (int py = 0; py < kSize; ++py)
                    for (int px = 0; px < kSize; ++px)
                        sum += pixelMean(px, py, kSize, 0.05, [d](double x, double y) { return pointPlane(x, y, kKd, kI, d); });
            }
            expected = sum / (steps * kSize * kSize);
        }
        std::printf("Motion: closed form of the shutter mean %.6f\n", expected);
        bool first = true;
        DR_MC_CHECK_SEEDS("the receding plane's shutter mean", [&](uint32_t seed) {
            const Rendered r = renderScene("dr-motion.rib", rayOptions("cells"), "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n");
            if (first) {
                first = false;
                checkRendered("Motion", r, kSize * kSize);
            }
            return blockMean(r.result, 0, 0, kSize, kSize, 0);
        }, expected);
    }

    // ---- TreeFieldSize ----------------------------------------------------------------------------------------------------------------

    void sectionTreeFieldSize() {
        DR_CHECK_INT(CTreeField::numKeysFor(false, false), 1); // a static cell
        DR_CHECK_INT(CTreeField::numKeysFor(false, true), 2);  // the second-stage form (a moving grid without strata)
        DR_CHECK_INT(CTreeField::numKeysFor(true, false), 17); // strata
        DR_CHECK_INT(CTreeField::numKeysFor(true, true), 17);
        DR_CHECK(CTreeField::validNumKeys(1) && CTreeField::validNumKeys(2) && CTreeField::validNumKeys(17));
        DR_CHECK(!CTreeField::validNumKeys(0) && !CTreeField::validNumKeys(3) && !CTreeField::validNumKeys(16) && !CTreeField::validNumKeys(18));
        for (int keys : {1, 2, 17}) {
            CTreeField f(5, keys);
            DR_CHECK_INT(f.numVertices(), 5);
            DR_CHECK_INT(f.numKeys(), keys);
            DR_CHECK_NEAR(f.keyTime(0), 0.0, 1e-9);
            if (keys > 1)
                DR_CHECK_NEAR(f.keyTime(keys - 1), 1.0, 1e-9);
            DR_CHECK(f.tree(0, 0) == nullptr); // nothing stored yet: no material
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    std::string name;
    std::string suffix;
    if (argc > 2) {
        if (!selectHider(argv[2])) {
            std::printf("usage: test_d20_units <section> [raytrace|reyes|zbuffer]\n");
            return 2;
        }
        suffix = testHider() == "raytrace" ? "" : "_" + testHider();
    }
    if (which == "FrameConsumerRefusesGrids") {
        sectionFrameConsumerRefusesGrids();
        name = "D20_FrameConsumerRefusesGrids" + suffix;
    }
    else if (which == "ReconstructCorners") {
        sectionReconstructCorners();
        name = "D20_ReconstructCorners_raytrace";
    }
    else if (which == "Motion") {
        sectionMotion();
        name = "D20_Motion_" + (suffix.empty() ? std::string("raytrace") : testHider());
    }
    else if (which == "TreeFieldSize") {
        sectionTreeFieldSize();
        name = "D20_TreeFieldSize";
    }
    else {
        std::printf("usage: test_d20_units <FrameConsumerRefusesGrids|ReconstructCorners|Motion|TreeFieldSize>\n");
        return 2;
    }
    return DR_RESULT(name.c_str());
}
