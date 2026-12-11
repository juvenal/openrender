/*
 * Spec 041, Phase 8 (T089), LightAdapter_CategoryAndScales (labels light_service, shading): US2-3. A classic light's __category, __nondiffuse and __nonspecular travel unchanged
 * through the adapter (tests/lights/scenes/lt-adapter-scales.rib: lt_scales with the categories "catA,catB", __nondiffuse 0.25 and __nonspecular 0.5, a light that always lights
 * the plane). Every sample of every camera hit has `category` equal to the light's first category ID (the id the renderer made for "catA", non-zero: a test of the 0 of a light
 * without one would pass vacuously), `nonDiffuse` exactly 0.25 and `nonSpecular` exactly 0.5; and a light with no category, __nondiffuse or __nonspecular (pointlight, in the
 * same scene) answers category 0 and the defaults 0 for both scales.
 *
 * Red on the Phase 6 tree: the samples are UNSUPPORTED and carry none of them.
 */
#include <cstdio>
#include <mutex>

#include "adapterTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;

int main() {
    std::mutex lock;
    long points = 0, samples = 0, badCategory = 0, badScale = 0, plainSamples = 0, plainBad = 0;
    int firstCategory = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *scales = findLight(ctx, "lt_scales");
        if (scales == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const int want = (scales->categories != nullptr) ? scales->categories[0] : 0;
        firstCategory = want;
        const OrDirectAnswer a = adapterAnswer(*svc, *ref, scales);
        for (int i = 0; i < batch.numPoints; ++i) {
            ++points;
            if (i >= a.numPoints || a.count[(size_t)i] != 1) {
                ++badScale;
                continue;
            }
            const size_t k = (size_t)a.first[(size_t)i];
            if (a.status[k] != OR_LIGHT_STATUS_OK) {
                ++badScale;
                continue;
            }
            ++samples;
            if (a.category[k] != want)
                ++badCategory;
            if (bitsOf(a.nonDiffuse[k]) != bitsOf(0.25f) || bitsOf(a.nonSpecular[k]) != bitsOf(0.5f))
                ++badScale;
        }
        // a light with none of the three
        if (CShaderInstance *plain = findLight(ctx, "pointlight")) {
            const OrDirectAnswer b = adapterAnswer(*svc, *ref, plain);
            for (int i = 0; i < batch.numPoints && i < b.numPoints; ++i) {
                if (b.count[(size_t)i] != 1)
                    continue;
                const size_t k = (size_t)b.first[(size_t)i];
                ++plainSamples;
                if (b.status[k] != OR_LIGHT_STATUS_OK || b.category[k] != 0 || bitsOf(b.nonDiffuse[k]) != bitsOf(0.0f) || bitsOf(b.nonSpecular[k]) != bitsOf(0.0f))
                    ++plainBad;
            }
        }
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-scales.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %ld points, %ld samples of lt_scales (first category id %d), %ld of pointlight; %ld category and %ld scale mismatches, %ld plain mismatches\n", points, samples,
                firstCategory, plainSamples, badCategory, badScale, plainBad);
    LT_CHECK_INT(points, 64);
    LT_CHECK_INT(samples, 64);
    LT_CHECK(firstCategory != 0);
    LT_CHECK_INT(plainSamples, 64);
    LT_CHECK_INT(badCategory, 0);
    LT_CHECK_INT(badScale, 0);
    LT_CHECK_INT(plainBad, 0);
    return LT_RESULT("LightAdapter_CategoryAndScales");
}
