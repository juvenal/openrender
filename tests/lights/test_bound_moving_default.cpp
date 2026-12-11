/*
 * Spec 041, Phase 9 (T104), LightBound_MovingDefault294-{rslo,slo} (labels light_service, shading, shading_parity): FR-019, GitHub #294. A bound light whose parameter default is the origin
 * of its own moving "shader" space (lt_bound_moving: Cl = x + 10, whatever the emitter point; tests/lights/scenes/lt-bound-moving.rib, the camera moves 2 units over the shutter, so
 * the space's origin is at x = -2 t in camera space at the shutter fraction t).
 *
 *   iterateBoundAreaLight (the public iterateLights over the batch) reads such a default at SHUTTER OPEN, #294: every entry's Cl, un-scaled by its V / (n pdfA), is 10, whatever the
 *   point's own fraction; the service reads it at the point's own fraction, FR-019. The test pins three things:
 *     agreement at fraction 0   with every shutter fraction of the reference batch replaced by 0, the service's Cl is 10: the reference's value, point for point;
 *     the difference at t > 0   with the batch's own fractions, the service's Cl at each point is 10 - 2 t (the closed form), so it differs from the reference's 10 by the motion of the
 *                               space at t: -2 t. Points with t above 0.25 and above 0.75 exist (counted and printed);
 *     the sign of #294          the reference's value does NOT depend on t.
 * THIS TEST'S EXPECTATION CHANGES WHEN #294 IS FIXED: iterateBoundAreaLight will then read the default at the point's fraction, the difference above disappears, and the second and third
 * checks flip to agreement. Do not "fix" the test before the bug is fixed; when it is, rewrite them (the closed form 10 - 2 t then holds for both).
 *
 * Red on the Phase 8 tree: the service has no bound-light sample.
 */
#include <cmath>
#include <cstdio>
#include <mutex>

#include "boundTestSupport.h"

using namespace lighttest;
using namespace lighttest::bound;

int main(int argc, char **argv) {
    const std::string format = argc > 1 ? argv[1] : "rslo";
    std::mutex lock;
    long points = 0, late = 0, veryLate = 0, atZeroBad = 0, closedBad = 0, refDependsOnT = 0, missing = 0, refMissing = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findBoundLight(ctx, "lt_bound_moving");
        if (light == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const double totalArea = ctx.areaLightSampler()->areaLight(ctx, light).totalArea;
        std::vector<float> u(2 * (size_t)ref->n, 0.5f);
        auto answer = [&](const OrLightRefBatch &r) {
            const EligibleLights el = svc->eligibleLights(r);
            const int idx = eligibleIndex(el, light);
            return idx < 0 ? OrDirectAnswer{} : svc->sampleLight(r, el, el.lights[(size_t)idx].handle, u.data());
        };
        const RefCopy zero(*ref, 0.0f);
        const OrDirectAnswer atZero = answer(zero.batch), atT = answer(*ref);
        // the reference: every entry's Cl is 10 + x(shutter open) scaled by V / (n pdfA) = area / n
        const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, nullptr);
        for (int i = 0; i < batch.numPoints; ++i) {
            ++points;
            const float t = ref->time[i];
            late += t > 0.25f ? 1 : 0;
            veryLate += t > 0.75f ? 1 : 0;
            if (i >= atZero.numPoints || atZero.count[(size_t)i] != 1 || atZero.status[(size_t)atZero.first[(size_t)i]] != OR_LIGHT_STATUS_OK || i >= atT.numPoints || atT.count[(size_t)i] != 1 ||
                atT.status[(size_t)atT.first[(size_t)i]] != OR_LIGHT_STATUS_OK) {
                ++missing;
                continue;
            }
            const float cl0 = atZero.contribution[3 * (size_t)atZero.first[(size_t)i]], clT = atT.contribution[3 * (size_t)atT.first[(size_t)i]];
            if (entries.empty() || entries[0]->lightTags[i] != 0) {
                ++refMissing;
                continue;
            }
            const double refCl = (double)entries[0]->savedState[1][3 * i] * (double)entries.size() / totalArea; // un-scale the entry
            if (std::fabs(cl0 - refCl) > 1e-3)
                ++atZeroBad;
            if (std::fabs(clT - (10.0 - 2.0 * t)) > 1e-3)
                ++closedBad;
            if (std::fabs(refCl - 10.0) > 1e-3) // #294: the reference does not follow the space
                ++refDependsOnT;
        }
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.format = format;
    o.threads = 1;
    o.size = 8;
    o.pixelSamples = 4;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-bound-moving.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %s: %ld points (%ld with t > 0.25, %ld with t > 0.75); at fraction 0 the service differs from iterateBoundAreaLight at %ld; at t it is off 10 - 2 t at %ld; the reference is not 10 at %ld; "
                "%ld without a service sample, %ld without a reference entry\n",
                format.c_str(), points, late, veryLate, atZeroBad, closedBad, refDependsOnT, missing, refMissing);
    LT_CHECK(points > 0);
    LT_CHECK(late > 0);
    LT_CHECK(veryLate > 0);
    LT_CHECK_INT(missing, 0);
    LT_CHECK_INT(refMissing, 0);
    LT_CHECK_INT(atZeroBad, 0);
    LT_CHECK_INT(closedBad, 0);
    LT_CHECK_INT(refDependsOnT, 0);
    return LT_RESULT(("LightBound_MovingDefault294-" + format).c_str());
}
