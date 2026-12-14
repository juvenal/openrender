/*
 * Spec 041, Phase 9 (T104a), LightBound_EmitterMotion-{rslo} (labels light_service, shading): FR-019, the edge case "Motion", spec 057 A8. A bound light whose emitter translates in
 * MotionBegin (tests/lights/scenes/lt-bound-emitter-motion.rib: the quad probe's emitter moves by (0, 1.5, 0) over the shutter) is sampled by the service AT THE SHUTTER FRACTION OF THE
 * REFERENCE POINT: with the same draws, the emitter point at fraction t is the emitter point at fraction 0 plus (0, 1.5 t, 0), to float rounding, for t in {0, 0.25, 0.5, 0.75, 1} (the
 * test asks `eligibleLights` and `sampleLight` for a copy of the reference batch with every shutter fraction replaced by t); the emitter's normal and the total area do not change;
 * and a SEAM light (a point light of the frame) answers the same at every fraction, bit for bit: it has no transform motion, and a classic light has none in this tree (gotcha 50), which
 * is the documented "reports so" of the edge case.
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
    bool done = false;
    long compared = 0, bad = 0, seamBad = 0;
    double worst = 0.0;
    std::string firstBad;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findBoundLight(ctx, "arealight");
        if (light == nullptr || ctx.lightService() == nullptr || batch.numPoints < 16)
            return;
        std::lock_guard<std::mutex> l(lock);
        if (done)
            return;
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        done = true;
        SeamSet seams;
        Params pp;
        pp.f("intensity", 3.0f).point("from", 0.5f, 0.25f, 1.0f);
        LT_CHECK(seams.add("point", pp, 910));
        SeamFrame frame(ctx, seams);
        std::vector<float> u(2 * (size_t)ref->n);
        Pcg rng(5);
        for (float &v : u)
            v = rng.next();
        auto boundAt = [&](float t) {
            const RefCopy copy(*ref, t);
            const EligibleLights el = svc->eligibleLights(copy.batch);
            const int idx = eligibleIndex(el, light);
            return idx < 0 ? OrDirectAnswer{} : svc->sampleLight(copy.batch, el, el.lights[(size_t)idx].handle, u.data());
        };
        auto seamAt = [&](float t) {
            const RefCopy copy(*ref, t);
            const EligibleLights el = svc->eligibleLights(copy.batch);
            int idx = -1;
            for (size_t k = 0; k < el.lights.size(); ++k)
                if (el.lights[k].seam)
                    idx = (int)k;
            return idx < 0 ? OrDirectAnswer{} : svc->sampleLight(copy.batch, el, el.lights[(size_t)idx].handle, u.data());
        };
        const OrDirectAnswer base = boundAt(0.0f), seamBase = seamAt(0.0f);
        const float fractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
        for (float t : fractions) {
            const OrDirectAnswer a = boundAt(t), s = seamAt(t);
            if (flatten(s) != flatten(seamBase) || seamBase.numPoints == 0)
                ++seamBad;
            for (int i = 0; i < batch.numPoints; ++i) {
                if (i >= a.numPoints || i >= base.numPoints || a.count[(size_t)i] != 1 || base.count[(size_t)i] != 1) {
                    ++bad;
                    if (firstBad.empty())
                        firstBad = "one entry per point";
                    continue;
                }
                const size_t ea = (size_t)a.first[(size_t)i], eb = (size_t)base.first[(size_t)i];
                if (a.status[ea] != OR_LIGHT_STATUS_OK || base.status[eb] != OR_LIGHT_STATUS_OK)
                    continue; // outside the cone at one of the two poses
                ++compared;
                const double expect[3] = {0.0, 1.5 * t, 0.0};
                for (int k = 0; k < 3; ++k) {
                    const double d = (double)a.point[ea].P[k] - (double)base.point[eb].P[k] - expect[k];
                    worst = std::max(worst, std::fabs(d));
                    if (std::fabs(d) > 2e-6) {
                        ++bad;
                        if (firstBad.empty())
                            firstBad = "the emitter point at t is the point at 0 plus (0, 1.5 t, 0)";
                    }
                }
                for (int k = 0; k < 3; ++k)
                    if (a.point[ea].N[k] != base.point[eb].N[k]) {
                        ++bad;
                        if (firstBad.empty())
                            firstBad = "the emitter normal does not change";
                    }
            }
        }
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.format = format;
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-bound-emitter-motion.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %s: %ld emitter points compared across five fractions, largest deviation from the closed form %.3g, %ld failures%s%s; %ld seam answers that changed with the fraction\n", format.c_str(),
                compared, worst, bad, firstBad.empty() ? "" : ", first: ", firstBad.c_str(), seamBad);
    LT_CHECK(done);
    LT_CHECK(compared >= 5 * 16);
    LT_CHECK_INT(bad, 0);
    LT_CHECK_INT(seamBad, 0);
    return LT_RESULT(("LightBound_EmitterMotion-" + format).c_str());
}
