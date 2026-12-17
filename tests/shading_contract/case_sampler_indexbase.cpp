/**
 * Project: openRender
 *
 * File: case_sampler_indexbase.cpp
 *
 * Description:
 *   GitHub #362: the draws of the camera samples of one pixel. A pixel sample's sub-stream is seeded by the pixel alone (SampleKey::path, which never
 *   holds the camera sample index) and carries `indexBase = pixelSampleIndex * samplesPerCall`: the draws of one call site over the camera samples of
 *   a pixel are one set only if every draw is taken at `indexBase + i` (sampling.h, "substream"). This case shades kN points whose keys are the kN
 *   camera samples of ONE pixel (cameraKey, sample index 0 to kN - 1) and checks, at the same call sites:
 *     RANDOM  the three random() values of every point are pairwise distinct from the other points' (the same call site draws a different value for
 *             every camera sample), and, with the Sobol backend, the first call site's kN values fall in kN distinct strata of width 1/kN (a net
 *             of the sequence: one stratified set across the pixel's camera samples);
 *     CONE    the direction of the one traced ray of each point (trace() with a cone of 0.3, whose direction is a keyed draw) is pairwise distinct.
 *   A point whose key is a cell key (no pixel sample, indexBase 0) is not part of this case: its draws are the existing tests'.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include "cases_362.h"

#include <cmath>
#include <cstring>
#include <set>
#include <vector>

#include "case_common.h"
#include "contract_forwarder.h"
#include "recording_tracer.h"
#include "rendered_harness.h"

namespace {

    constexpr int kN = 16;

    void keyPoints(CRProbeContext *ctx) {
        CShadingState *ss = ctx->currentShadingState;
        for (int i = 0; i < kN; i++)
            ss->pointKeys[i] = openrender::sampling::cameraKey(openrender::sampling::SampleId{10, 20, static_cast<uint32_t>(i), 3u, 0u});
    }

    // Runs `surface` over the kN camera samples of one pixel
    SHarnessResult runKeyed(CRProbeContext *ctx, CProgrammableShaderInstance *surface, CSurface *obj) {
        CRenderedSession::setupState(ctx, kN, obj);
        CShadingState *ss = ctx->currentShadingState;
        ss->currentShaderInstance = surface;
        CT_EXPECT(ss->pointKeys != nullptr);
        if (ss->pointKeys == nullptr)
            return SHarnessResult();
        keyPoints(ctx);

        CMemPage *mem = nullptr;
        memoryInit(mem);
        float **locals = surface->prepare(mem, ss->varying, ss->numVertices);
        ctx->execute(surface, locals);
        SHarnessResult r;
        for (int i = 0; i < kN; i++) {
            r.ci.insert(r.ci.end(), ss->varying[VARIABLE_CI] + 3 * i, ss->varying[VARIABLE_CI] + 3 * i + 3);
            r.oi.insert(r.oi.end(), ss->varying[VARIABLE_OI] + 3 * i, ss->varying[VARIABLE_OI] + 3 * i + 3);
        }
        ss->lights = nullptr;
        ss->freeLights = nullptr;
        ss->currentShaderInstance = nullptr;
        memoryTini(mem);
        return r;
    }

    int distinctCount(const std::vector<float> &v) {
        std::set<float> s(v.begin(), v.end());
        return static_cast<int>(s.size());
    }

} // namespace

int caseSamplerIndexBase(bool jit) {
    CRenderedSession s(jit);
    CContractForwarder fwd(s.original);
    CCannedTracer tracer;
    fwd.tracerOverride = &tracer;
    tracer.hitObject = s.object;
    tracer.answer = [](const CRay &, float *, float *) { return false; }; // every ray a miss
    CRProbeContext *ctx = s.makeContext(&fwd);

    // ---- random(): the same call site, a different draw for every camera sample ----------------------------
    {
        printf("  si_random (%s)\n", jit ? "slo" : "rslo");
        CProgrammableShaderInstance *shader = s.load("si_random", SL_SURFACE);
        CT_EXPECT(shader != nullptr);
        if (shader != nullptr) {
            const SHarnessResult r = runKeyed(ctx, shader, s.object);
            for (int site = 0; site < 3; site++) {
                std::vector<float> values;
                for (int i = 0; i < kN; i++)
                    values.push_back(r.ciAt(i, site));
                printf("    call site %d: %d distinct values of %d camera samples\n", site, distinctCount(values), kN);
                CT_EXPECT(distinctCount(values) == kN);
            }
            if (ctx->samplingConfig().backend == openrender::sampling::Backend::Sobol) {
                std::set<int> strata;
                for (int i = 0; i < kN; i++)
                    strata.insert(static_cast<int>(r.ciAt(i, 0) * kN));
                printf("    call site 0: %d of %d strata of width 1/%d occupied\n", static_cast<int>(strata.size()), kN, kN);
                CT_EXPECT(static_cast<int>(strata.size()) == kN);
            }
        }
    }

    // ---- trace() in a cone: the ray's direction is a keyed draw ------------------------------------------------
    {
        printf("  si_cone (%s)\n", jit ? "slo" : "rslo");
        tracer.requests.clear();
        CProgrammableShaderInstance *shader = s.load("si_cone", SL_SURFACE);
        CT_EXPECT(shader != nullptr);
        if (shader != nullptr) {
            runKeyed(ctx, shader, s.object);
            std::vector<float> dirX, dirY;
            for (const STraceRequest &q : tracer.requests)
                for (const STraceRay &ray : q.rays) {
                    dirX.push_back(ray.dir[0]);
                    dirY.push_back(ray.dir[1]);
                }
            printf("    %d rays; %d distinct x, %d distinct y\n", static_cast<int>(dirX.size()), distinctCount(dirX), distinctCount(dirY));
            CT_EXPECT(static_cast<int>(dirX.size()) == kN);
            CT_EXPECT(distinctCount(dirX) == kN);
            CT_EXPECT(distinctCount(dirY) == kN);
        }
    }

    delete ctx;
    return contract_test::finish();
}
