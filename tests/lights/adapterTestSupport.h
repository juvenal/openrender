/*
 * Spec 041, Phase 8: what the classic adapter tests share (classic-adapter.md, tests.md "LightAdapter_*"). Header only; included by the test programs of tests/lights that run
 * the adapter inside a shading call (a consumer hook, called from shade() under closuremode "closures", before any light has run in the call).
 *
 *   findLight      the first light of the shading call's attributes with a shader name
 *   adapterAnswer  the service's answer for one classic light over the reference batch the state gives (referenceFromState, the angle the tests use)
 *   runReference   the INDEPENDENT reference: the public iterateLights, with every tag zero, over the same batch, and the entries it leaves for one light in EXECUTION order
 *                  (ss->lights is newest first). It does not touch the service, so it is the same code illuminance runs.
 *   record*        the two sides' records, keyed (point key, light key = instanceKey, ordinal, k), the numbers the SC-004 comparison is made of
 *
 * Record layout (k): 0 the light point (receiver P + savedState[0], the same float expression on both sides), 1 Cl, 2 Ol, 3 {flag}: 0 a sample, 1 culled (lightTags != 0, or
 * NO_SAMPLE), and -1 - status for any other status (so an answer that is not a sample shows its status in a failure), 4 {distance, wi}: |L| (+infinity for a distant entry) and
 * L / |L|, 5 the receiver's P of the batch (so a difference of the INPUTS of the two runs is told from one of their results). A culled entry records zeros for k 0 to 2 and 4:
 * what a culled point's Cl and Ol are is not part of the contract, only that it is culled.
 */
#ifndef TESTS_LIGHTS_ADAPTER_TEST_SUPPORT_H
#define TESTS_LIGHTS_ADAPTER_TEST_SUPPORT_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "attributes.h"
#include "lightHarness.h"
#include "lightService.h"
#include "shaderRefs.h"
#include "libshader/shading/shading.h"

namespace lighttest::adapter {

    using openrender::shading::CLightService;
    using openrender::shading::ClosureBatch;
    using openrender::shading::EligibleLights;
    using openrender::shading::OrDirectAnswer;
    using openrender::shading::OrLightHandle;

    // the cone angle the tests ask referenceFromState for: illuminance(P, N, PI/2), the cone of every surface
    inline float coneAngle() { return 1.5707964f; }

    inline CShaderInstance *findLight(CShadingContext &ctx, const std::string &name) {
        const CShadingState *ss = ctx.currentShadingState;
        if (ss == nullptr || ss->currentAttributes == nullptr)
            return nullptr;
        for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next) {
            CShaderInstance *inst = lightInstanceOf(*a);
            if (inst != nullptr && name == inst->getName())
                return inst;
        }
        return nullptr;
    }

    // the eligible entry (and so the handle) of a light, by its key
    inline int eligibleIndex(const EligibleLights &el, const CShaderInstance *inst) {
        for (size_t i = 0; i < el.lights.size(); ++i)
            if (el.lights[i].key == inst->instanceKey)
                return (int)i;
        return -1;
    }

    // the adapter's answer for one light at every point of the batch (u = 0.5: a delta light draws nothing, a bound one is not asked here)
    inline OrDirectAnswer adapterAnswer(CLightService &svc, const OrLightRefBatch &ref, const CShaderInstance *inst, std::vector<float> *uOut = nullptr) {
        const EligibleLights el = svc.eligibleLights(ref);
        const int idx = eligibleIndex(el, inst);
        std::vector<float> u(2 * (size_t)std::max(ref.n, 1), 0.5f);
        if (uOut != nullptr)
            *uOut = u;
        if (idx < 0)
            return OrDirectAnswer{};
        return svc.sampleLight(ref, el, el.lights[(size_t)idx].handle, u.data());
    }

    // The entries one light leaves after iterateLights over the batch, in execution order. Runs the public iterateLights the way illuminance does (every point active, the batch's
    // own Ns and cone cosines, saveCat as given). `only` null: every light's entries.
    inline std::vector<const CShadedLight *> runReference(CShadingContext &ctx, const OrLightRefBatch &ref, const CShaderInstance *only, int saveCat = 0, int *totalEntries = nullptr) {
        CShadingState *ss = ctx.currentShadingState;
        std::vector<int> tags((size_t)ref.n, 0);
        int numActive = ref.n, numPassive = 0;
        // a light runs with the state's own tags (execute.cpp tagStart), not with the `tags` argument, which only fills the lighting-tag cache: every point active, as the adapter's
        // zeroed buffer makes them (classic-adapter.md step 2: "the test zeroes the tags before calling iterateLights")
        const std::vector<int> savedTags(ss->tags, ss->tags + ref.n);
        std::fill(ss->tags, ss->tags + ref.n, 0);
        ctx.iterateLights(ref.P, ref.Ns, ref.cosAngle, ref.n, tags.data(), numActive, numPassive, saveCat, FALSE, ss->varying, ss->currentShaderInstance);
        std::copy(savedTags.begin(), savedTags.end(), ss->tags);
        std::vector<const CShadedLight *> newestFirst;
        if (totalEntries != nullptr)
            *totalEntries = 0;
        for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next) {
            if (totalEntries != nullptr)
                ++*totalEntries;
            if (only == nullptr || e->instance == only)
                newestFirst.push_back(e);
        }
        return std::vector<const CShadedLight *>(newestFirst.rbegin(), newestFirst.rend());
    }

    // ---- the records -------------------------------------------------------------------------------------------------------------

    inline void recordSample(CRecorder &rec, const ClosureBatch &batch, int i, uint64_t lightKey, int ordinal, const float *lightPoint, const float *Cl, const float *Ol, float flag,
                             const float *distanceAndWi, const float *receiverP) {
        static const float zeros[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        const bool culled = flag != 0.0f;
        rec.recordPoint(batch, i, lightKey, ordinal, 0, culled ? zeros : lightPoint, 3);
        rec.recordPoint(batch, i, lightKey, ordinal, 1, culled ? zeros : Cl, 3);
        rec.recordPoint(batch, i, lightKey, ordinal, 2, culled ? zeros : Ol, 3);
        rec.recordPoint(batch, i, lightKey, ordinal, 3, &flag, 1);
        rec.recordPoint(batch, i, lightKey, ordinal, 4, culled ? zeros : distanceAndWi, 4);
        rec.recordPoint(batch, i, lightKey, ordinal, 5, receiverP, 3);
    }

    // the reference side: the entries of one light, execution order; the light point is P + L with the same float add the adapter does
    inline void recordReference(CRecorder &rec, const ClosureBatch &batch, const OrLightRefBatch &ref, const std::vector<const CShadedLight *> &entries, uint64_t lightKey) {
        for (size_t ord = 0; ord < entries.size(); ++ord) {
            const CShadedLight *e = entries[ord];
            for (int i = 0; i < ref.n; ++i) {
                const float Lp[3] = {ref.P[3 * i] + e->savedState[0][3 * i], ref.P[3 * i + 1] + e->savedState[0][3 * i + 1], ref.P[3 * i + 2] + e->savedState[0][3 * i + 2]};
                const float *L = e->savedState[0] + 3 * i;
                const float len = std::sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
                const float dw[4] = {e->distant ? std::numeric_limits<float>::infinity() : len, len > 0.0f ? L[0] / len : 0.0f, len > 0.0f ? L[1] / len : 0.0f,
                                     len > 0.0f ? L[2] / len : 0.0f};
                recordSample(rec, batch, i, lightKey, (int)ord, Lp, e->savedState[1] + 3 * i, e->savedOl + 3 * i, e->lightTags[i] != 0 ? 1.0f : 0.0f, dw, ref.P + 3 * i);
            }
        }
    }

    // the adapter side: one entry per (point, ordinal) of the answer
    inline void recordAdapter(CRecorder &rec, const ClosureBatch &batch, const OrLightRefBatch &ref, const OrDirectAnswer &a, uint64_t lightKey) {
        for (int p = 0; p < ref.n && p < a.numPoints; ++p)
            for (int j = 0; j < a.count[(size_t)p]; ++j) {
                const size_t e = (size_t)(a.first[(size_t)p] + j);
                const uint8_t st = a.status[e];
                float flag = 0.0f;
                if (st == OR_LIGHT_STATUS_NO_SAMPLE)
                    flag = 1.0f;
                else if (st != OR_LIGHT_STATUS_OK)
                    flag = -1.0f - (float)st;
                const float dw[4] = {a.distance[e], a.wi[3 * e], a.wi[3 * e + 1], a.wi[3 * e + 2]};
                recordSample(rec, batch, p, lightKey, j, a.point[e].P, &a.contribution[3 * e], &a.opacity[3 * e], flag, dw, ref.P + 3 * p);
            }
    }

} // namespace lighttest::adapter

#endif
