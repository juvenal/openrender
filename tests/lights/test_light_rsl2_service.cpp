/*
 * Spec 041, Phase 5 (T056), LightRegistry_Rsl2ServiceNotWired (labels light_service, shading): the service half of the RSL 2.0 slot (FR-013, SC-008,
 * light-abi.md rule 6; the registry half is LightRegistry_Rsl2Refuses). A seam light of kind `rsl2` is made by makeSeamLight, whose create returns NULL after one
 * CODE_INCAPABLE error (exactly one diagnostic, at make time). The seam light keeps its kind (the rsl2 table) with a null instance, and the service maps that
 * to NOT_WIRED and substitutes no other kind:
 *   - eligibleLights lists it, class NOT_WIRED_CLASS, next to a point light that is sampleable;
 *   - selection never chooses it (uniform and weighted, over 2000 values of u);
 *   - sampleLight on its handle answers status NOT_WIRED, measure NONE, class NOT_WIRED_CLASS, pdf 0 and a zero contribution, and the answer's light is still the
 *     rsl2 handle: no other kind answered in its place;
 *   - it is not in the emission set: every emission sample comes from the point light;
 *   - none of these queries reports a diagnostic (the sink still holds the one of make time).
 *
 * Red on the Phase 4 tree: does not build (no lightService.h, lightFrame.h or lightSeam.h); inside the red guard, as the task says. */
#include <cstdio>

#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;
using namespace lighttest::service;

namespace {

    void rsl2() {
        CaptureSink sink;
        SeamSet seams;
        Params point;
        point.f("intensity", 2.0f).point("from", 0, 0, 3);
        LT_CHECK(seams.add("point", point, 401));
        Params none;
        const bool made = seams.add("rsl2", none, 402);
        LT_CHECK(!made);
        LT_CHECK_INT((int)seams.lights.size(), 2);
        if (seams.lights.size() != 2)
            return;
        const OrLightKindTable *rsl2Table = openrender::shading::findLightKind("rsl2");
        LT_CHECK(rsl2Table != nullptr);
        LT_CHECK(seams.lights[1].kind == rsl2Table);
        LT_CHECK(seams.lights[1].instance == nullptr);
        LT_CHECK_INT(sink.total(), 1); // make time: one error naming spec 047
        LT_CHECK_INT(sink.first().code, CODE_INCAPABLE);
        LT_CHECK_INT(sink.countContaining("047"), 1);
        sink.clear();

        StandaloneService s(seams);
        RefPoints ref({V3{0.1, 0.2, 0.0}});
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        LT_CHECK_INT((int)el.lights.size(), 2);
        if (el.lights.size() != 2)
            return;
        LT_CHECK_INT(el.lights[0].lightClass, OR_LIGHT_DELTA_POSITION);
        LT_CHECK_INT(el.lights[1].lightClass, OR_LIGHT_NOT_WIRED_CLASS);
        LT_CHECK(el.lights[1].handle.kind == rsl2Table);

        // never selected
        const float w[2] = {1.0f, 1000.0f};
        for (int i = 0; i < 2000; ++i) {
            const float u[1] = {(float)((i + 0.5) / 2000.0)};
            OrLightHandle h{-5, nullptr};
            float ps = -1.0f;
            s.service->selectLight(ref.batch, el, u, nullptr, &h, &ps);
            if (h.kind != el.lights[0].handle.kind)
                lighttest::fail(__FILE__, __LINE__, "uniform selection chose something but the point light");
            s.service->selectLight(ref.batch, el, u, w, &h, &ps);
            if (h.kind != el.lights[0].handle.kind)
                lighttest::fail(__FILE__, __LINE__, "weighted selection chose something but the point light");
        }
        // asked for by its handle: NOT_WIRED, and nothing answers in its place
        const float u2[2] = {0.5f, 0.5f};
        const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[1].handle, u2);
        const int e = entryOf(a, 0);
        LT_CHECK(e >= 0);
        if (e >= 0) {
            LT_CHECK_INT(a.status[e], OR_LIGHT_STATUS_NOT_WIRED);
            LT_CHECK_INT(a.measure[e], OR_LIGHT_MEASURE_NONE);
            LT_CHECK_INT(a.lightClass[e], OR_LIGHT_NOT_WIRED_CLASS);
            LT_CHECK_BITS(a.pdf[e], 0.0f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(a.contribution[3 * (size_t)e + c], 0.0f);
            LT_CHECK(a.light[e].kind == rsl2Table);
        }
        // not in the emission set
        std::vector<float> ue = uniforms(0x25, 32, 4), te(32, 0.0f);
        std::vector<uint64_t> keys(32);
        for (size_t i = 0; i < 32; ++i)
            keys[i] = i;
        const OrEmissionAnswer em = s.service->sampleEmission(32, ue.data(), te.data(), keys.data());
        for (int i = 0; i < em.n; ++i) {
            LT_CHECK_INT(em.status[i], OR_LIGHT_STATUS_OK);
            LT_CHECK(em.light[i].kind == el.lights[0].handle.kind);
        }
        LT_CHECK_INT(sink.total(), 0); // no query reports anything
    }

} // namespace

int main() {
    rsl2();
    return LT_RESULT("LightRegistry_Rsl2ServiceNotWired");
}
