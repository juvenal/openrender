/*
 * Spec 041, Phase 5 (T056a), LightRegistry_TestKindSampled (labels light_service, shading): a kind defined OUTSIDE the core reaches the service as a seam light
 * and is sampled through it (SC-008, the contributor scenario of US8). The kind is the one of light_registry_testkind.cpp (T022, linked into this program): its
 * create now returns an instance and its direct entry points write fixed values, which the service must hand back unchanged:
 *   classify              AREA
 *   sampleDirect          per point i: status OK, class AREA, measure SOLID_ANGLE, pdf 0.375, wi (u0, u1, 1) as passed (so the split of the service's three
 *                         numbers per point into the kind's two is checked), contribution (0.25, 0.5, 0.75), opacity (1, 1, 1), distance 4.5, flags 0,
 *                         light point P (1, 2, 3) and N (0, 0, -1)
 *   pdfDirect             pdf 0.375, measure SOLID_ANGLE
 * Through CLightService::sampleDirect over two points with u = (a, b, c): the entry of each point holds exactly those values; wi.x = a and wi.y = b of that
 * point; pdfSelect = 1 (one sampleable light); the handle's kind is the test kind's table, found by its alias too; pdfDirect over the lights and points of the
 * answer returns pdf 0.375, measure SOLID_ANGLE and pdfSelect 1. The kind is never prepared by the service.
 *
 * Red on the Phase 4 tree: does not build (no lightService.h, lightFrame.h or lightSeam.h); inside the red guard. */
#include <cstdio>

#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;
using namespace lighttest::service;

extern const OrLightKindTable *ltTestKindTable(); // light_registry_testkind.cpp
extern int ltTestKindPrepareCalls();              // its counter

namespace {

    void sampled() {
        SeamSet seams;
        Params none;
        LT_CHECK(seams.add("lt_testkind_alias", none, 501)); // by the alias: the same table
        LT_CHECK_INT((int)seams.lights.size(), 1);
        if (seams.lights.size() != 1)
            return;
        LT_CHECK(seams.lights[0].kind == ltTestKindTable());
        StandaloneService s(seams);
        RefPoints ref({V3{0.1, 0.2, 0.0}, V3{-0.4, 0.3, 0.1}});
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        LT_CHECK_INT((int)el.lights.size(), 1);
        if (el.lights.size() != 1)
            return;
        LT_CHECK_INT(el.lights[0].lightClass, OR_LIGHT_AREA);
        LT_CHECK_INT((long long)el.lights[0].key, 501);
        const float u[6] = {0.125f, 0.625f, 0.4f, 0.875f, 0.0625f, 0.7f};
        const OrDirectAnswer a = s.service->sampleDirect(ref.batch, el, u, nullptr);
        LT_CHECK_INT(a.numPoints, 2);
        for (int p = 0; p < 2; ++p) {
            const int e = entryOf(a, p);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            LT_CHECK_INT(a.status[e], OR_LIGHT_STATUS_OK);
            LT_CHECK_INT(a.lightClass[e], OR_LIGHT_AREA);
            LT_CHECK_INT(a.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
            LT_CHECK_BITS(a.pdf[e], 0.375f);
            LT_CHECK_BITS(a.pdfSelect[e], 1.0f);
            LT_CHECK_BITS(a.wi[3 * (size_t)e + 0], u[3 * p + 0]); // the kind got (u0, u1) of its point
            LT_CHECK_BITS(a.wi[3 * (size_t)e + 1], u[3 * p + 1]);
            LT_CHECK_BITS(a.wi[3 * (size_t)e + 2], 1.0f);
            LT_CHECK_BITS(a.contribution[3 * (size_t)e + 0], 0.25f);
            LT_CHECK_BITS(a.contribution[3 * (size_t)e + 1], 0.5f);
            LT_CHECK_BITS(a.contribution[3 * (size_t)e + 2], 0.75f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(a.opacity[3 * (size_t)e + c], 1.0f);
            LT_CHECK_BITS(a.distance[e], 4.5f);
            LT_CHECK_INT(a.flags[e], 0);
            LT_CHECK_BITS(a.point[e].P[0], 1.0f);
            LT_CHECK_BITS(a.point[e].P[1], 2.0f);
            LT_CHECK_BITS(a.point[e].P[2], 3.0f);
            LT_CHECK_BITS(a.point[e].N[2], -1.0f);
            LT_CHECK(a.light[e].kind == ltTestKindTable());
        }
        // pdfDirect through the service
        std::vector<OrLightHandle> hs = {a.light[entryOf(a, 0)], a.light[entryOf(a, 1)]};
        std::vector<OrLightPoint> pts = {a.point[entryOf(a, 0)], a.point[entryOf(a, 1)]};
        std::vector<float> wi = {a.wi[3 * (size_t)entryOf(a, 0)], a.wi[3 * (size_t)entryOf(a, 0) + 1], a.wi[3 * (size_t)entryOf(a, 0) + 2],
                                 a.wi[3 * (size_t)entryOf(a, 1)], a.wi[3 * (size_t)entryOf(a, 1) + 1], a.wi[3 * (size_t)entryOf(a, 1) + 2]};
        float pdf[2] = {-1, -1}, ps[2] = {-1, -1};
        uint8_t measure[2] = {0xEE, 0xEE};
        s.service->pdfDirect(ref.batch, el, hs.data(), pts.data(), wi.data(), pdf, measure, ps);
        for (int p = 0; p < 2; ++p) {
            LT_CHECK_BITS(pdf[p], 0.375f);
            LT_CHECK_INT(measure[p], OR_LIGHT_MEASURE_SOLID_ANGLE);
            LT_CHECK_BITS(ps[p], 1.0f);
        }
        LT_CHECK_INT(ltTestKindPrepareCalls(), 0); // the service never prepares a shared instance
    }

} // namespace

int main() {
    sampled();
    return LT_RESULT("LightRegistry_TestKindSampled");
}
