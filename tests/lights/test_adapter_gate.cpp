/*
 * Spec 041, Phase 8 (T089), LightAdapter_ClosuresGate (labels light_service, shading, closuremode): US2-5, FR-017. Under closuremode "closures" the consumer is called after the
 * surface step, and an integrator's call is outside it: the adapter runs the light whatever the lighting gate says, and leaves the gate as it found it. In the hook (the session
 * runs under closuremode "closures" with a governing Bxdf), around the service's calls for the scene's lights (lt-adapter-state.rib):
 *   - the state's lightingSuppressed is the same before and after the calls (the surface step's gate is untouched; its value is printed),
 *   - the point light's samples have status OK and a non-zero contribution at every point (the light ran),
 * and a second run with the gate FORCED closed by the test (lightingSuppressed set to 1 around the call, restored after) answers the same samples bit for bit: the adapter does not
 * consult the gate. Not asserted: that iterateLights is gated (it is, and unchanged: its closed-gate early return stays in iterateLights).
 *
 * Red on the Phase 6 tree: the samples are UNSUPPORTED.
 */
#include <cstdio>
#include <mutex>

#include "adapterTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;

int main() {
    std::mutex lock;
    long points = 0, ran = 0, gateChanged = 0, gateOpenAtConsume = 0, differsWhenClosed = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findLight(ctx, "pointlight");
        if (light == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        CShadingState *ss = ctx.currentShadingState;
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const int before = ss->lightingSuppressed;
        if (before == 0)
            ++gateOpenAtConsume;
        const OrDirectAnswer open = adapterAnswer(*svc, *ref, light);
        if (ss->lightingSuppressed != before)
            ++gateChanged;
        ss->lightingSuppressed = 1; // the test closes the gate itself
        const OrDirectAnswer closed = adapterAnswer(*svc, *ref, light);
        const bool closedStayed = ss->lightingSuppressed == 1;
        ss->lightingSuppressed = before;
        if (!closedStayed)
            ++gateChanged;
        for (int i = 0; i < batch.numPoints; ++i) {
            ++points;
            if (i >= open.numPoints || open.count[(size_t)i] != 1 || i >= closed.numPoints || closed.count[(size_t)i] != 1)
                continue;
            const size_t a = (size_t)open.first[(size_t)i], b = (size_t)closed.first[(size_t)i];
            if (open.status[a] == OR_LIGHT_STATUS_OK && (open.contribution[3 * a] > 0.0f || open.contribution[3 * a + 1] > 0.0f || open.contribution[3 * a + 2] > 0.0f))
                ++ran;
            if (open.status[a] != closed.status[b] || std::memcmp(&open.contribution[3 * a], &closed.contribution[3 * b], 3 * sizeof(float)) != 0)
                ++differsWhenClosed;
        }
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-state.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %ld points, %ld with a lit sample, the gate open at consume in %ld batches, %ld gate changes, %ld answers that differ with the gate closed\n", points, ran, gateOpenAtConsume,
                gateChanged, differsWhenClosed);
    LT_CHECK_INT(points, 64);
    LT_CHECK_INT(ran, 64);
    LT_CHECK_INT(gateChanged, 0);
    LT_CHECK_INT(differsWhenClosed, 0);
    return LT_RESULT("LightAdapter_ClosuresGate");
}
