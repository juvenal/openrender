/*
 * Spec 041, Phase 8 (T089), LightAdapter_Culled (labels light_service, shading): US2-2. A spotlight whose cone covers part of the receiver plane (tests/lights/scenes/lt-adapter-culled.rib:
 * coneangle 0.7 radians at the camera origin looking along +z, the plane at z = 1: the pixels within about 0.7 radians of the axis are inside, the outer ones outside) leaves a sample whose point
 * the light's own cone test culled. In the same shading call the hook asks the adapter first (it restores the state) and then runs the public iterateLights the way illuminance does;
 * for every point of every camera hit:
 *   - the adapter's status is NO_SAMPLE with a zero contribution exactly when iterateLights' entry has lightTags != 0 (the point illuminance skips),
 *   - the adapter's status is OK, measure DELTA, with a contribution equal to the entry's Cl bit for bit, when it has not,
 * and the scene has both kinds of point (the counts are printed and asserted greater than 0, so a scene that culls nothing or everything cannot pass).
 *
 * Red on the Phase 6 tree: every status is UNSUPPORTED.
 */
#include <cstdio>
#include <mutex>

#include "adapterTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;

int main() {
    std::mutex lock;
    long inside = 0, outside = 0, mismatches = 0, badFields = 0, points = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findLight(ctx, "spotlight");
        if (light == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const OrDirectAnswer a = adapterAnswer(*svc, *ref, light);
        const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, light);
        if (entries.size() != 1) { // one illuminate: one entry whenever a point is active
            ++mismatches;
            return;
        }
        const CShadedLight *e = entries[0];
        for (int i = 0; i < batch.numPoints; ++i) {
            ++points;
            if (i >= a.numPoints || a.count[(size_t)i] != 1) {
                ++mismatches;
                continue;
            }
            const size_t k = (size_t)a.first[(size_t)i];
            const bool culled = e->lightTags[i] != 0;
            if (culled) {
                ++outside;
                if (a.status[k] != OR_LIGHT_STATUS_NO_SAMPLE)
                    ++mismatches;
                for (int c = 0; c < 3; ++c)
                    if (bitsOf(a.contribution[3 * k + (size_t)c]) != bitsOf(0.0f))
                        ++badFields;
            }
            else {
                ++inside;
                if (a.status[k] != OR_LIGHT_STATUS_OK)
                    ++mismatches;
                if (a.measure[k] != OR_LIGHT_MEASURE_DELTA)
                    ++badFields;
                for (int c = 0; c < 3; ++c)
                    if (bitsOf(a.contribution[3 * k + (size_t)c]) != bitsOf(e->savedState[1][3 * i + c]))
                        ++badFields;
            }
        }
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-culled.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %ld points: %ld inside the cone, %ld culled, %ld status mismatches, %ld field mismatches\n", points, inside, outside, mismatches, badFields);
    LT_CHECK_INT(points, 64);
    LT_CHECK(inside > 0);
    LT_CHECK(outside > 0);
    LT_CHECK_INT(mismatches, 0);
    LT_CHECK_INT(badFields, 0);
    return LT_RESULT("LightAdapter_Culled");
}
