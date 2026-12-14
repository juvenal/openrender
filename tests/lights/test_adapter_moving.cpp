/*
 * Spec 041, Phase 8 (T089), LightAdapter_MovingDefaults-{rslo,slo} (labels light_service, shading, shading_parity): US2-4, FR-014, GitHub #285. A light whose position is a parameter
 * default written in its own "shader" space (lt_moving_default: Plight = point "shader" (0, 0, 0), Cl = Plight.x + 10) under a camera that translates 2 units over the shutter
 * (tests/lights/scenes/lt-adapter-moving.rib, the frame of tests/cellshading's ShutterSpaceLight_): the light's space moves, so its origin is at x = -2 t in camera space at the
 * point's shutter fraction t, and the default must follow it.
 * For every camera hit, the adapter's answer (asked first, it restores the state) is compared with the public iterateLights run over the same batch:
 *   - the light point (P + savedState[0]) and Cl equal the entry's bit for bit (the adapter refreshes the moving defaults itself, as iterateLights does);
 *   - and independently of that: Cl.r equals 10 - 2 t to 1e-3 for the point's own fraction t (ref.time), which fails for a default taken at shutter open (10);
 * the scene has hits at many fractions (the counts of points with t above 0.25 and above 0.75 are printed and asserted greater than 0).
 *
 * Red on the Phase 6 tree: the samples are UNSUPPORTED.
 */
#include <cmath>
#include <cstdio>
#include <mutex>

#include "boundTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;
using namespace lighttest::bound;

int main(int argc, char **argv) {
    const std::string format = argc > 1 ? argv[1] : "rslo";
    std::mutex lock;
    long points = 0, late = 0, veryLate = 0, notEqual = 0, wrongValue = 0, noSample = 0, openBad = 0, fractionBad = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findLight(ctx, "lt_moving_default");
        if (light == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const OrDirectAnswer a = adapterAnswer(*svc, *ref, light);
        // ref.time is what the run uses (classic-adapter.md): the batch with every fraction replaced by 0 gives the shutter-open value at every point, by 0.75 the value there
        {
            const RefCopy r0(*ref, 0.0f), r75(*ref, 0.75f);
            const OrDirectAnswer a0 = adapterAnswer(*svc, r0.batch, light), a75 = adapterAnswer(*svc, r75.batch, light);
            for (int i = 0; i < batch.numPoints; ++i) {
                if (i >= a0.numPoints || i >= a75.numPoints || a0.count[(size_t)i] != 1 || a75.count[(size_t)i] != 1) {
                    ++openBad;
                    continue;
                }
                if (std::fabs(a0.contribution[3 * (size_t)a0.first[(size_t)i]] - 10.0f) > 1e-3f)
                    ++openBad;
                if (std::fabs(a75.contribution[3 * (size_t)a75.first[(size_t)i]] - (10.0f - 2.0f * 0.75f)) > 1e-3f)
                    ++fractionBad;
            }
        }
        const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, light);
        if (entries.size() != 1) {
            ++noSample;
            return;
        }
        const CShadedLight *e = entries[0];
        for (int i = 0; i < batch.numPoints; ++i) {
            ++points;
            const float t = ref->time[i];
            if (t > 0.25f)
                ++late;
            if (t > 0.75f)
                ++veryLate;
            if (i >= a.numPoints || a.count[(size_t)i] != 1 || a.status[(size_t)a.first[(size_t)i]] != OR_LIGHT_STATUS_OK) {
                ++noSample;
                continue;
            }
            const size_t k = (size_t)a.first[(size_t)i];
            for (int c = 0; c < 3; ++c) {
                const float Lp = ref->P[3 * i + c] + e->savedState[0][3 * i + c];
                if (bitsOf(a.point[k].P[c]) != bitsOf(Lp) || bitsOf(a.contribution[3 * k + (size_t)c]) != bitsOf(e->savedState[1][3 * i + c]))
                    ++notEqual;
            }
            if (std::fabs(a.contribution[3 * k] - (10.0f - 2.0f * t)) > 1e-3f)
                ++wrongValue;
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
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-moving.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %s: %ld points (%ld with t > 0.25, %ld with t > 0.75), %ld unequal components, %ld values off 10 - 2 t, %ld missing samples; with every fraction replaced by 0 %ld points are not 10, by 0.75 %ld are not 8.5\n", format.c_str(), points, late, veryLate,
                notEqual, wrongValue, noSample, openBad, fractionBad);
    LT_CHECK(points > 0);
    LT_CHECK(late > 0);
    LT_CHECK(veryLate > 0);
    LT_CHECK_INT(noSample, 0);
    LT_CHECK_INT(notEqual, 0);
    LT_CHECK_INT(wrongValue, 0);
    LT_CHECK_INT(openBad, 0);     // every fraction replaced by 0: the shutter-open value (10) at every point
    LT_CHECK_INT(fractionBad, 0); // every fraction replaced by 0.75: 10 - 1.5
    return LT_RESULT(("LightAdapter_MovingDefaults-" + format).c_str());
}
