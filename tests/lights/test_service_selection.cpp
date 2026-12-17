/*
 * Spec 041, Phase 5 (T051), LightService_Selection_{Uniform,Weights,AllZero,NeverAmbientOrCone} (labels light_service, shading): light selection as
 * light-service.md "Eligibility and selection" states it (FR-008, US1-7, decision 4), on a standalone context with no shading state, so the eligible set is
 * the frame's seam lights, in their order, and nothing else. The seam lights are seven (keys 101 to 107):
 *
 *     index  kind          class                 sampleable
 *       0    point         DELTA_POSITION        yes
 *       1    lt_ambient    AMBIENT               no  (a table double of this file: classify answers AMBIENT)
 *       2    spot          DELTA_POSITION        yes
 *       3    lt_cone       CONE                  no  (a double)
 *       4    rect          AREA                  yes  (edge1 x edge2 = -z: it faces the reference points at z = 0)
 *       5    lt_notwired   NOT_WIRED_CLASS       no  (a double)
 *       6    distant       DELTA_DIRECTION       yes
 *
 * so m = 4 lights are sampleable. Every closed form below is arithmetic on those numbers, not a re-run of the code under test.
 *
 *   Uniform             selection is uniform over the m sampleable lights: index min(floor(u * m), m - 1) among them, pdfSelect = 1 / m exactly (0.25f) for every u,
 *                       at the edges 0, 0.25, 0.5, 0.75, the largest float below 1 and 1 itself, and over 2000 evenly spaced u; three points select independently,
 *                       each by its own u. pdfSelect is its own field: the answer's pdf is the kind's own density (an area light's, read from the kind directly)
 *                       and a delta light's is exactly 0, neither multiplied by pdfSelect.
 *   Weights             one weight per eligible light (a weight on a light that is not sampleable is ignored); with the sampleable weights 1, 3, 0, 4 (sum 8) the
 *                       choice follows the CDF: over 8000 evenly spaced u (u = (i + 0.5) / 8000) the lights are chosen 1000, 3000, 0 and 4000 times, the zero-weight
 *                       light never, and pdfSelect = w / sum w (0.125f, 0.375f, 0.5f).
 *   AllZero             every sampleable weight 0 (the ignored ones not 0), or no sampleable light at all: no handle, pdfSelect 0, and sampleDirect answers
 *                       NO_SAMPLE with measure NONE, pdf 0 and a zero contribution.
 *   NeverAmbientOrCone  the three doubles are listed by eligibleLights with their class and are never selected, by u or by weights; their sampleDirect is never called.
 *
 * Red on the Phase 4 tree: does not build (no lightService.h, lightFrame.h or lightSeam.h).
 */
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "lightAbi.hpp"
#include "lightKindSupport.h"
#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;
using namespace lighttest::service;

namespace {

    // ---- the three table doubles ------------------------------------------------------------------------------------------------

    std::atomic<int> g_doubleSamples{0}; // sampleDirect calls of any double

    OrLightInstance *createDouble(const char *kind) { return openrender::shading::lightkind::makeInstance(kind); }
    void destroyDouble(OrLightInstance *i) { delete i; }
    void prepareNone(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}
    void sampleDirectCounted(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const float *, OrDirectSamples *out) {
        ++g_doubleSamples;
        for (int p = 0; p < ref->n; ++p) { // a sample that must never be asked for: say so in a way a consumer would notice
            out->first[p] = p;
            out->count[p] = 1;
            out->status[p] = OR_LIGHT_STATUS_OK;
            out->measure[p] = OR_LIGHT_MEASURE_SOLID_ANGLE;
            out->pdf[p] = 1.0f;
        }
    }
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {}
    void sampleEmissionNone(OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {}
    void pdfEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {}
    void evalEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) {}

#define LT_DOUBLE(NAME, KIND, CLASS)                                                                                                             \
    OrLightInstance *create##KIND(int, const OrLightParam *) { return createDouble(NAME); }                                                        \
    void classify##KIND(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *c) {                                                \
        for (int p = 0; p < ref->n; ++p)                                                                                                           \
            c[p] = (uint8_t)(CLASS);                                                                                                               \
    }                                                                                                                                              \
    const OrLightKindTable k##KIND = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, NAME, nullptr, 0, create##KIND, destroyDouble, prepareNone, \
                                      classify##KIND, sampleDirectCounted, pdfDirectNone, sampleEmissionNone, pdfEmissionNone, evalEmissionNone, nullptr}; /* evalDirect: spec 042 steps the light ABI by decision M3, 2026-12-15 */ \
    const OrLightKindTable *getter##KIND() { return &k##KIND; }

    LT_DOUBLE("lt_ambient", Ambient, OR_LIGHT_AMBIENT)
    LT_DOUBLE("lt_cone", Cone, OR_LIGHT_CONE)
    LT_DOUBLE("lt_notwired", NotWired, OR_LIGHT_NOT_WIRED_CLASS)

    // ---- the scene --------------------------------------------------------------------------------------------------------------

    struct Scene {
            SeamSet seams;
            // the sampleable lights, by eligible index
            const int sampleable[4] = {0, 2, 4, 6};
            bool ok = true;
            Scene() {
                Params point, spot, rect, distant;
                point.f("intensity", 2.0f).point("from", 0, 0, 3);
                spot.f("intensity", 3.0f).point("from", 1, 0, 3).point("to", 0, 0, 0);
                rect.f("intensity", 1.5f).point("P0", -1, -1, 2).vector("edge1", 0, 2, 0).vector("edge2", 2, 0, 0);
                distant.f("intensity", 0.5f).point("from", 0, 0, 5).point("to", 0, 0, 0);
                Params none;
                ok = seams.add("point", point, 101) && seams.add("lt_ambient", none, 102) && seams.add("spot", spot, 103) && seams.add("lt_cone", none, 104) &&
                     seams.add("rect", rect, 105) && seams.add("lt_notwired", none, 106) && seams.add("distant", distant, 107);
            }
    };

    const std::vector<V3> kPoints = {{0.1, 0.2, 0.0}, {-0.3, 0.1, 0.0}, {0.2, -0.4, 0.0}};

    // The eligible list of the scene on a standalone service: seven entries, in the seam's order
    void checkEligible(const EligibleLights &el, int expectedSampleable) {
        const uint8_t classes[7] = {OR_LIGHT_DELTA_POSITION, OR_LIGHT_AMBIENT, OR_LIGHT_DELTA_POSITION, OR_LIGHT_CONE, OR_LIGHT_AREA, OR_LIGHT_NOT_WIRED_CLASS, OR_LIGHT_DELTA_DIRECTION};
        LT_CHECK_INT((int)el.lights.size(), 7);
        for (size_t i = 0; i < el.lights.size() && i < 7; ++i) {
            LT_CHECK_INT(el.lights[i].handle.index, (int)i);
            LT_CHECK(el.lights[i].handle.kind != nullptr);
            LT_CHECK_INT((long long)el.lights[i].key, 101 + (int)i);
            LT_CHECK_INT(el.lights[i].lightClass, classes[i]);
            LT_CHECK(el.lights[i].seam);
        }
        int m = 0;
        for (const auto &l : el.lights)
            if (l.lightClass != OR_LIGHT_AMBIENT && l.lightClass != OR_LIGHT_CONE && l.lightClass != OR_LIGHT_NOT_WIRED_CLASS)
                ++m;
        LT_CHECK_INT(m, expectedSampleable);
    }

    // one selection of n points by the given u (one per point)
    void select(StandaloneService &s, const RefPoints &ref, const EligibleLights &el, const std::vector<float> &u, const float *weights, std::vector<OrLightHandle> &h,
                std::vector<float> &ps) {
        h.assign(u.size(), OrLightHandle{-5, nullptr});
        ps.assign(u.size(), -777.0f);
        s.service->selectLight(ref.batch, el, u.data(), weights, h.data(), ps.data());
    }

    // ---- Uniform -----------------------------------------------------------------------------------------------------------------

    void uniform() {
        Scene sc;
        LT_CHECK(sc.ok);
        if (!sc.ok)
            return;
        StandaloneService s(sc.seams);
        RefPoints ref({kPoints[0]});
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        checkEligible(el, 4);

        const int m = 4;
        auto expectedIndex = [&](double u) { return sc.sampleable[std::min((int)std::floor(u * m), m - 1)]; };
        std::vector<float> us = {0.0f, 0.25f, 0.5f, 0.75f, std::nextafter(1.0f, 0.0f), 1.0f};
        for (int i = 0; i < 2000; ++i)
            us.push_back((float)((i + 0.5) / 2000.0));
        for (float u : us) {
            std::vector<OrLightHandle> h;
            std::vector<float> ps;
            select(s, ref, el, {u}, nullptr, h, ps);
            LT_CHECK_INT(h[0].index, expectedIndex((double)u));
            LT_CHECK(h[0].kind == el.lights[(size_t)expectedIndex((double)u)].handle.kind);
            LT_CHECK_BITS(ps[0], 0.25f);
        }
        // three points select independently, each by its own u
        {
            RefPoints ref3(kPoints);
            const EligibleLights el3 = s.service->eligibleLights(ref3.batch);
            std::vector<OrLightHandle> h;
            std::vector<float> ps;
            select(s, ref3, el3, {0.1f, 0.6f, 0.9f}, nullptr, h, ps);
            LT_CHECK_INT(h[0].index, 0);
            LT_CHECK_INT(h[1].index, 4);
            LT_CHECK_INT(h[2].index, 6);
            for (int p = 0; p < 3; ++p)
                LT_CHECK_BITS(ps[(size_t)p], 0.25f);
        }
        // pdfSelect is its own field: the answer's pdf is the kind's own density (read from the kind), a delta's is exactly 0
        Params rectParams;
        rectParams.f("intensity", 1.5f).point("P0", -1, -1, 2).vector("edge1", 0, 2, 0).vector("edge2", 2, 0, 0);
        Kind rectKind("rect", rectParams);
        LT_CHECK(rectKind.ok());
        for (int light = 0; light < 4; ++light) {
            const double u2 = (light + 0.5) / 4.0; // selects sampleable light `light`
            const float u[3] = {0.3f, 0.7f, (float)u2};
            const OrDirectAnswer a = s.service->sampleDirect(ref.batch, el, u, nullptr);
            const int e = entryOf(a, 0);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            LT_CHECK_INT(a.light[e].index, sc.sampleable[light]);
            LT_CHECK_BITS(a.pdfSelect[e], 0.25f);
            if (sc.sampleable[light] == 4) { // the rect
                LT_CHECK_INT(a.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
                const DirectOut ko = sampleDirect(rectKind, std::vector<float>(ref.P), std::vector<float>(ref.Ns), {0.3f, 0.7f});
                const int ke = ko.entry(0);
                LT_CHECK(ke >= 0);
                if (ke >= 0) {
                    LT_CHECK_BITS(a.pdf[e], ko.pdf[ke]); // the kind's own density...
                    LT_CHECK(a.pdf[e] > 0.0f && a.pdf[e] != a.pdf[e] * 0.25f); // ...never folded with pdfSelect
                }
            }
            else {
                LT_CHECK_INT(a.measure[e], OR_LIGHT_MEASURE_DELTA);
                LT_CHECK_BITS(a.pdf[e], 0.0f);
            }
        }
        LT_CHECK_INT(g_doubleSamples.load(), 0);
    }

    // ---- Weights ----------------------------------------------------------------------------------------------------------------

    void weights() {
        Scene sc;
        LT_CHECK(sc.ok);
        if (!sc.ok)
            return;
        StandaloneService s(sc.seams);
        RefPoints ref({kPoints[0]});
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        // one weight per eligible light: the sampleable ones 1, 3, 0, 4; the three that are not sampleable carry weights that must be ignored
        const float w[7] = {1.0f, 5.0f, 3.0f, 9.0f, 0.0f, 2.0f, 4.0f};
        constexpr int kN = 8000;
        int counts[7] = {0, 0, 0, 0, 0, 0, 0};
        for (int i = 0; i < kN; ++i) {
            std::vector<OrLightHandle> h;
            std::vector<float> ps;
            select(s, ref, el, {(float)((i + 0.5) / kN)}, w, h, ps);
            const int idx = h[0].index;
            LT_CHECK(idx >= 0 && idx < 7);
            if (idx < 0 || idx >= 7)
                continue;
            ++counts[idx];
            const float expected = idx == 0 ? 0.125f : idx == 2 ? 0.375f : idx == 6 ? 0.5f : -1.0f;
            LT_CHECK_BITS(ps[0], expected);
        }
        LT_CHECK(std::abs(counts[0] - 1000) <= 1);
        LT_CHECK(std::abs(counts[2] - 3000) <= 1);
        LT_CHECK_INT(counts[4], 0); // the zero-weight light is never chosen
        LT_CHECK(std::abs(counts[6] - 4000) <= 1);
        LT_CHECK_INT(counts[1] + counts[3] + counts[5], 0); // nor a light that is not sampleable, whatever its weight
        LT_CHECK_INT(g_doubleSamples.load(), 0);
        // through sampleDirect: the weights are passed, the selected light and pdfSelect come back
        {
            const float u[3] = {0.2f, 0.4f, 0.6f}; // 0.6 * 8 = 4.8: cumulative 1, 4, 4, 8 -> the distant light (index 6)
            const OrDirectAnswer a = s.service->sampleDirect(ref.batch, el, u, w);
            const int e = entryOf(a, 0);
            LT_CHECK(e >= 0);
            if (e >= 0) {
                LT_CHECK_INT(a.light[e].index, 6);
                LT_CHECK_BITS(a.pdfSelect[e], 0.5f);
            }
        }
    }

    // ---- AllZero ----------------------------------------------------------------------------------------------------------------

    void checkNoSample(StandaloneService &s, const RefPoints &ref, const EligibleLights &el, const float *weights, const char *what) {
        const std::vector<float> us = {0.0f, 0.3f, 0.99f};
        for (float u : us) {
            std::vector<OrLightHandle> h;
            std::vector<float> ps;
            select(s, ref, el, {u}, weights, h, ps);
            if (h[0].kind != nullptr || h[0].index >= 0)
                lighttest::fail(__FILE__, __LINE__, std::string(what) + ": a handle was returned");
            LT_CHECK_BITS(ps[0], 0.0f);
            const float u3[3] = {0.5f, 0.5f, u};
            const OrDirectAnswer a = s.service->sampleDirect(ref.batch, el, u3, weights);
            const int e = entryOf(a, 0);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            LT_CHECK_INT(a.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
            LT_CHECK_INT(a.measure[e], OR_LIGHT_MEASURE_NONE);
            LT_CHECK_BITS(a.pdf[e], 0.0f);
            LT_CHECK_BITS(a.pdfSelect[e], 0.0f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(a.contribution[3 * (size_t)e + c], 0.0f);
        }
    }

    void allZero() {
        {
            Scene sc;
            LT_CHECK(sc.ok);
            if (!sc.ok)
                return;
            StandaloneService s(sc.seams);
            RefPoints ref({kPoints[0]});
            const EligibleLights el = s.service->eligibleLights(ref.batch);
            // every sampleable weight 0, the three ignored ones not 0: the sum over the sampleable lights is 0
            const float w[7] = {0.0f, 7.0f, 0.0f, 7.0f, 0.0f, 7.0f, 0.0f};
            checkNoSample(s, ref, el, w, "weights all zero over the sampleable lights");
        }
        {
            // no sampleable light at all: uniform selection has nothing to choose from
            SeamSet only;
            Params none;
            LT_CHECK(only.add("lt_ambient", none, 201) && only.add("lt_cone", none, 202) && only.add("lt_notwired", none, 203));
            StandaloneService s(only);
            RefPoints ref({kPoints[0]});
            const EligibleLights el = s.service->eligibleLights(ref.batch);
            LT_CHECK_INT((int)el.lights.size(), 3);
            checkNoSample(s, ref, el, nullptr, "no sampleable light");
        }
        {
            // an empty frame: no eligible light
            SeamSet none;
            StandaloneService s(none);
            RefPoints ref({kPoints[0]});
            const EligibleLights el = s.service->eligibleLights(ref.batch);
            LT_CHECK_INT((int)el.lights.size(), 0);
            checkNoSample(s, ref, el, nullptr, "no light");
        }
        LT_CHECK_INT(g_doubleSamples.load(), 0);
    }

    // ---- NeverAmbientOrCone -----------------------------------------------------------------------------------------------------

    void neverAmbientOrCone() {
        Scene sc;
        LT_CHECK(sc.ok);
        if (!sc.ok)
            return;
        StandaloneService s(sc.seams);
        RefPoints ref({kPoints[0]});
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        checkEligible(el, 4);
        const OrLightKindTable *doubles[3] = {&kAmbient, &kCone, &kNotWired};
        for (int i = 0; i < 10000; ++i) {
            const float u = (float)((i + 0.5) / 10000.0);
            std::vector<OrLightHandle> h;
            std::vector<float> ps;
            select(s, ref, el, {u}, nullptr, h, ps);
            for (const OrLightKindTable *d : doubles)
                if (h[0].kind == d)
                    lighttest::fail(__FILE__, __LINE__, "a light that is not sampleable was selected (uniform)");
            const float wAll[7] = {1.0f, 1000.0f, 1.0f, 1000.0f, 1.0f, 1000.0f, 1.0f};
            select(s, ref, el, {u}, wAll, h, ps);
            for (const OrLightKindTable *d : doubles)
                if (h[0].kind == d)
                    lighttest::fail(__FILE__, __LINE__, "a light that is not sampleable was selected (weights)");
        }
        // an explicit query of a double's handle answers a status that is not a sample, and its sampleDirect is still not called
        const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[1].handle, std::vector<float>{0.5f, 0.5f}.data());
        const int e = entryOf(a, 0);
        LT_CHECK(e >= 0);
        if (e >= 0)
            LT_CHECK(a.status[e] != OR_LIGHT_STATUS_OK);
        LT_CHECK_INT(g_doubleSamples.load(), 0);
    }

} // namespace

OR_REGISTER_LIGHT(getterAmbient)
OR_REGISTER_LIGHT(getterCone)
OR_REGISTER_LIGHT(getterNotWired)

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "Uniform")
        uniform();
    else if (c.section == "Weights")
        weights();
    else if (c.section == "AllZero")
        allZero();
    else if (c.section == "NeverAmbientOrCone")
        neverAmbientOrCone();
    else {
        std::fprintf(stderr, "usage: test_service_selection Uniform|Weights|AllZero|NeverAmbientOrCone\n");
        return 2;
    }
    return LT_RESULT(("LightService_Selection_" + c.section).c_str());
}
