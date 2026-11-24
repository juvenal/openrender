/**
 * Project: openRender
 *
 * File: tests/cellshading/test_frustum_equivalence.cpp
 *
 * Description:
 *   Spec 054, Geometry_FrustumEquivalence (contracts/tests.md; FR-060, plan Q18). tasks.md T028.
 *   Consumer program. The Geometry frustum test, inFrustum(geometryFrame(), bmin, bmax) over the frame's plane coefficients, answers
 *   exactly what CRenderer::inFrustrum(bmin, bmax) answers, on 100000 pseudo-random boxes for each of five frames: a perspective
 *   camera, a wide perspective camera, an orthographic camera with its default screen window, an orthographic one with a skewed
 *   screen window and a perspective camera with a crop window. Every query is made from INSIDE the frame (the capture context's
 *   addObject() runs between RiWorldBegin and RiWorldEnd), where the core has installed the frame values. The boxes are drawn so
 *   that both answers occur (guarded: a frame that answers only true or only false tests nothing).
 *
 *   Red on the starting tree: does not compile (inFrustum(const CGeometryFrame &, ...) does not exist).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "geometryFrame.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "riHooks.h"

namespace {

    int g_failures = 0;
    int g_checks = 0;

    struct SConfig {
            const char *name;
            bool orthographic;
            float fov;
            bool crop;
            bool skewedWindow;
    };

    // xorshift64*: fixed, no global state
    struct CRandom {
            uint64_t s = 0x9E3779B97F4A7C15ull;
            float next() { // [0, 1)
                s ^= s >> 12;
                s ^= s << 25;
                s ^= s >> 27;
                return (float)(((s * 0x2545F4914F6CDD1Dull) >> 40) & 0xFFFFFF) / 16777216.0f;
            }
    };

    void compareBoxes(const SConfig &c) {
        CRandom rng;
        int inside = 0, outside = 0;
        const int kBoxes = 100000;
        for (int n = 0; n < kBoxes; ++n) {
            float bmin[3], bmax[3];
            const float centre[3] = {(rng.next() - 0.5f) * 40.0f, (rng.next() - 0.5f) * 40.0f, rng.next() * 45.0f - 5.0f};
            // a third of the boxes are tiny, the rest span up to 10 units
            const float scale = (n % 3 == 0) ? 0.05f : 10.0f;
            for (int i = 0; i < 3; ++i) {
                const float h = rng.next() * scale * 0.5f;
                bmin[i] = centre[i] - h;
                bmax[i] = centre[i] + h;
            }
            const bool want = CRenderer::inFrustrum(bmin, bmax) != 0;
            const bool got = inFrustum(geometryFrame(), bmin, bmax) != 0;
            ++g_checks;
            if (want != got) {
                ++g_failures;
                if (g_failures < 10)
                    fprintf(stderr, "FAIL [%s] box %d (%g %g %g)-(%g %g %g): CRenderer %d, Geometry %d\n", c.name, n, bmin[0], bmin[1], bmin[2], bmax[0], bmax[1], bmax[2], (int)want, (int)got);
            }
            (want ? inside : outside)++;
        }
        printf("  %s: %d inside, %d outside\n", c.name, inside, outside);
        ++g_checks;
        if (inside < kBoxes / 100 || outside < kBoxes / 100) {
            ++g_failures;
            fprintf(stderr, "FAIL [%s] the boxes do not exercise both answers (%d inside, %d outside)\n", c.name, inside, outside);
        }
    }

    class CCheckContext : public CRendererContext {
        public:
            const SConfig *config = nullptr;
            int objects = 0;
            virtual void addObject(CObject *o) {
                if (config != nullptr) {
                    compareBoxes(*config);
                    ++objects;
                }
                CRendererContext::addObject(o);
            }
    };

    CCheckContext *g_context = nullptr;
    CRiInterface *makeContext() {
        g_context = new CCheckContext();
        return g_context;
    }

    void session(const SConfig &c) {
        RiSetContextFactory(makeContext);
        RiBegin(RI_NULL);
        RiHider("raytrace", RI_NULL);
        RiFormat(48, 32, 1);
        RiPixelSamples(1, 1);
        if (c.crop)
            RiCropWindow(0.25f, 0.8f, 0.1f, 0.9f);
        if (c.orthographic)
            RiProjection(RI_ORTHOGRAPHIC, RI_NULL);
        else {
            float fov = c.fov;
            RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
        }
        if (c.skewedWindow)
            RiScreenWindow(-2.0f, 3.0f, -1.0f, 1.5f);
        RiWorldBegin();
        g_context->config = &c;
        RiAttributeBegin();
        RiTranslate(0.0f, 0.0f, 5.0f);
        RiSphere(1.0f, -1.0f, 1.0f, 360.0f, RI_NULL);
        RiAttributeEnd();
        g_context->config = nullptr;
        ++g_checks;
        if (g_context->objects != 1) {
            ++g_failures;
            fprintf(stderr, "FAIL [%s] the capture context did not see the sphere\n", c.name);
        }
        RiWorldEnd();
        RiEnd();
        RiSetContextFactory(NULL);
        g_context = nullptr;
    }

} // namespace

int main() {
    const SConfig configs[] = {
        {"perspective-50", false, 50.0f, false, false},
        {"perspective-110", false, 110.0f, false, false},
        {"orthographic", true, 0.0f, false, false},
        {"orthographic-skewed-window", true, 0.0f, false, true},
        {"perspective-crop", false, 50.0f, true, false},
    };
    for (const SConfig &c : configs)
        session(c);
    printf("Geometry_FrustumEquivalence: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
