/*
 * Spec 041, Phase 11: what the visibility tests that render share (contracts/visibility.md). Header only.
 *
 *   CountingTracer   an ITracer that forwards to the tracer the context had and counts the occlusion probes: a probe the service makes (or does not) is observed at the tracer
 *   withReceiver     one in-process session of a scene whose receiver is the plane z = 4 (x, y in [-1, 1]); `fn` runs once, in the consumer hook of the first batch whose points are that plane's,
 *                    with the context, the reference batch of the shading call and the light service
 *   seamRect         a seam rect light at x = 3 facing -x (P0 (3, -1, 1), edges (0, 0, 2) and (0, 2, 0)), intensity 1, prepared as the core prepares a seam light
 *   asked            the entries of an answer that are samples (status OK), as (entry, point) pairs
 */
#ifndef TESTS_LIGHTS_VISIBILITY_TEST_SUPPORT_H
#define TESTS_LIGHTS_VISIBILITY_TEST_SUPPORT_H

#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ray.h"
#include "attributes.h"
#include "boundTestSupport.h"
#include "libshader/shading/tracer.h"

namespace lighttest::visibility {

    using namespace lighttest::bound;
    using openrender::shading::ITracer;

    class CountingTracer : public ITracer {
        public:
            explicit CountingTracer(ITracer *next) : next_(next) {}
            int probes = 0;
            std::vector<const CShaderGroupRefTarget *> excluded;
            void traceRay(CShadingContext &c, CRay *r) override {
                if (next_ != nullptr)
                    next_->traceRay(c, r);
            }
            void traceBundle(CShadingContext &c, CRayBundle *b) override {
                if (next_ != nullptr)
                    next_->traceBundle(c, b);
            }
            bool occluded(CShadingContext &c, CRay *r, const CShaderGroupRefTarget *excludeLight) override {
                ++probes;
                excluded.push_back(excludeLight);
                return next_ != nullptr ? next_->occluded(c, r, excludeLight) : false;
            }

        private:
            ITracer *next_;
    };

    // Runs `fn(ctx, ref, svc)` once, inside the first shading call whose points are the receiver plane's. Returns false when it never ran
    inline bool withReceiver(const std::string &scene, const std::string &hider, const std::string &format, const std::function<void(CShadingContext &, const OrLightRefBatch &, CLightService &)> &fn) {
        std::mutex lock;
        bool done = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            if (ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 4)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            const std::optional<OrLightRefBatch> ref = ctx.lightService()->referenceFromState(1.5707964f);
            if (!ref.has_value() || ref->n < 4)
                return;
            for (int i = 0; i < ref->n; ++i)
                if (!(ref->P[3 * i + 2] > 3.9f && ref->P[3 * i + 2] < 4.1f))
                    return; // not the receiver's batch
            done = true;
            fn(ctx, *ref, *ctx.lightService());
        });
        SessionOptions o;
        o.hider = hider;
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/" + scene + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
        return done;
    }

    // a seam rect light facing the receiver across the wall, prepared as the core prepares a seam light
    inline bool seamRect(SeamSet &seams, uint64_t key) {
        Params p;
        p.f("intensity", 1.0f).point("P0", 3, -1, 1).vector("edge1", 0, 0, 2).vector("edge2", 0, 2, 0);
        if (!seams.add("rect", p, key))
            return false;
        OrLightFrameView view;
        std::memset(&view, 0, sizeof(view));
        for (int k = 0; k < 3; ++k) {
            view.worldMin[k] = -10.0f;
            view.worldMax[k] = 10.0f;
        }
        view.numChannels = 3;
        for (const openrender::shading::SeamLight &s : seams.lights)
            s.kind->prepare(s.instance, nullptr, &view);
        return true;
    }

    // the entries of an answer whose status is OK
    inline std::vector<int> sampleEntries(const OrDirectAnswer &a) {
        std::vector<int> out;
        for (size_t e = 0; e < a.status.size(); ++e)
            if (a.status[e] == OR_LIGHT_STATUS_OK)
                out.push_back((int)e);
        return out;
    }

    // eight answers of the light `handle` over the batch (draws from a fixed-seed generator); the answers are kept, with their results for `requested`
    struct Answers {
            std::vector<OrDirectAnswer> answers;
            std::vector<std::vector<OrVisibilityResult>> results;
    };
    inline Answers sampleAndSee(CLightService &svc, const OrLightRefBatch &ref, const EligibleLights &el, const OrLightHandle &handle, OrVisibilityQuality requested, int rounds = 8) {
        Answers out;
        Pcg rng(0x5EE0000u);
        std::vector<float> u(2 * (size_t)ref.n);
        for (int r = 0; r < rounds; ++r) {
            for (float &v : u)
                v = rng.next();
            out.answers.push_back(svc.sampleLight(ref, el, handle, u.data()));
            std::vector<OrVisibilityResult> res(out.answers.back().status.size());
            if (!res.empty())
                svc.visibility(ref, out.answers.back(), requested, res.data());
            out.results.push_back(std::move(res));
        }
        return out;
    }

} // namespace lighttest::visibility

#endif
