/*
 * Spec 041, Phase 5 (T052), LightService_Purity (labels light_service, shading): the analytic kinds are pure through the service (SC-006, light-service.md
 * "Repeatability"), and a shared seam instance is prepared once per frame, on the main thread, before any render thread starts.
 *
 *   Repeat   six seam lights (point, spot, distant, rect, sphere, environment; the `mesh` kind joins when it is written, Phase 7) answer a direct batch of 6 points
 *            twice with the same bits, and with the same bits at the shutter fractions 0, 0.37 and 1 (a seam light does not move), through sampleDirect over
 *            eight sets of u; and an emission batch of 64 samples (sampleEmission, then evalEmission and pdfEmission at its points) twice with the same bits.
 *   Threads  four threads, each with a context and a service of its own over the SAME seam instances (the frame of each context lists them), run the same
 *            queries at once and return, bit for bit, what the main thread's service answered.
 *   Prepare  a counting test kind ("lt_counting", defined here) is handed to the core as a seam light through setSeamLightProvider, and a two-frame session on
 *            four raytrace threads renders (tests/lights/scenes/lt-frames-plain.rib): its prepare is called exactly once per frame (twice in all), always on the
 *            thread that called RiWorldEnd (this one), never concurrently (the largest number of calls in flight is 1), and before the first render thread
 *            reaches a shading call of that frame (at every consume, the number of preparations equals the frame's number).
 *
 * The classic and boundarea kinds are not repeated here: their answers are functions of the call sequence within a shading call, and their thread identity is
 * T132. Red on the Phase 4 tree: does not build (no lightService.h, lightFrame.h or lightSeam.h).
 */
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

#include "lightAbi.hpp"
#include "lightKindSupport.h"
#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;
using namespace lighttest::service;

namespace {

    // ---- the counting kind ------------------------------------------------------------------------------------------------------

    struct SPrepareLog {
            std::mutex lock;
            int calls = 0;
            std::vector<std::thread::id> threads;
            std::atomic<int> inFlight{0}, maxInFlight{0};
    } g_log;

    OrLightInstance *createCounting(int, const OrLightParam *) { return openrender::shading::lightkind::makeInstance("lt_counting"); }
    void destroyCounting(OrLightInstance *i) { delete i; }
    void prepareCounting(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {
        const int now = ++g_log.inFlight;
        int seen = g_log.maxInFlight.load();
        while (now > seen && !g_log.maxInFlight.compare_exchange_weak(seen, now)) {
        }
        {
            std::lock_guard<std::mutex> lock(g_log.lock);
            ++g_log.calls;
            g_log.threads.push_back(std::this_thread::get_id());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20)); // long enough for a second, concurrent call to be seen
        --g_log.inFlight;
    }
    void classifyCounting(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *c) {
        for (int p = 0; p < ref->n; ++p)
            c[p] = OR_LIGHT_DELTA_POSITION;
    }
    void sampleDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *, OrDirectSamples *) {}
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {}
    void sampleEmissionNone(OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {}
    void pdfEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {}
    void evalEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) {}

    const OrLightKindTable kCounting = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "lt_counting", nullptr, 0, createCounting, destroyCounting, prepareCounting,
                                        classifyCounting, sampleDirectNone, pdfDirectNone, sampleEmissionNone, pdfEmissionNone, evalEmissionNone,
                                        nullptr}; // evalDirect: spec 042 steps the light ABI to 1.1.0 (maintainer decision 2026-12-15)
    const OrLightKindTable *countingGetter() { return &kCounting; }

    // ---- the six analytic seam lights -------------------------------------------------------------------------------------------

    bool addAnalytic(SeamSet &set) {
        Params point, spot, distant, rect, sphere, env, color;
        point.f("intensity", 2.0f).point("from", 0, 0, 3);
        spot.f("intensity", 3.0f).point("from", 1, 0, 3).point("to", 0, 0, 0);
        distant.f("intensity", 0.5f).point("from", 0, 0, 5).point("to", 0, 0, 0);
        rect.f("intensity", 1.5f).point("P0", -1, -1, 2).vector("edge1", 0, 2, 0).vector("edge2", 2, 0, 0);
        sphere.f("intensity", 1.25f).point("center", 0, 3, 4).f("radius", 1.0f);
        env.f("intensity", 0.75f);
        return set.add("point", point, 11) && set.add("spot", spot, 12) && set.add("distant", distant, 13) && set.add("rect", rect, 14) && set.add("sphere", sphere, 15) &&
               set.add("environment", env, 16);
    }

    // the world bound the core would hand prepare(), called on the main thread as the core does
    void prepareSeams(const SeamSet &set) {
        OrLightFrameView v;
        std::memset(&v, 0, sizeof(v));
        for (int k = 0; k < 3; ++k) {
            v.worldMin[k] = -10.0f;
            v.worldMax[k] = 10.0f;
        }
        v.numChannels = 3;
        for (const SeamLight &l : set.lights)
            l.kind->prepare(l.instance, nullptr, &v);
    }

    const std::vector<V3> kPoints = {{0.1, 0.2, 0.0}, {-0.3, 0.1, 0.0}, {0.2, -0.4, 0.5}, {1.0, 1.0, 0.1}, {-2.0, 0.5, 0.0}, {0.0, 0.0, 0.0}};

    // the whole of what a service answers for the fixed queries, as bytes; `time` is the shutter fraction of every point
    std::vector<uint8_t> runQueries(StandaloneService &s, float time) {
        std::vector<uint8_t> all;
        RefPoints ref(kPoints, time);
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        for (int set = 0; set < 8; ++set) {
            std::vector<float> u = uniforms(0x70F1 + (uint64_t)set, (int)kPoints.size(), 3);
            const OrDirectAnswer a = s.service->sampleDirect(ref.batch, el, u.data(), nullptr);
            const std::vector<uint8_t> f = flatten(a);
            all.insert(all.end(), f.begin(), f.end());
        }
        // the emission side: 64 samples with their own times and keys
        constexpr int kN = 64;
        const std::vector<float> ue = uniforms(0xE31, kN, 4);
        std::vector<float> te((size_t)kN, time);
        std::vector<uint64_t> keys((size_t)kN);
        for (int i = 0; i < kN; ++i)
            keys[(size_t)i] = 1000 + (uint64_t)i;
        const OrEmissionAnswer e = s.service->sampleEmission(kN, ue.data(), te.data(), keys.data());
        const std::vector<uint8_t> f = flatten(e);
        all.insert(all.end(), f.begin(), f.end());
        std::vector<OrLightHandle> handles((size_t)kN);
        std::vector<OrLightPoint> points((size_t)kN);
        std::vector<float> dirs(3 * (size_t)kN);
        for (int i = 0; i < kN; ++i) {
            handles[(size_t)i] = e.light[i];
            points[(size_t)i] = e.point[i];
            for (int k = 0; k < 3; ++k)
                dirs[3 * (size_t)i + k] = e.direction[3 * i + k];
        }
        std::vector<float> pp((size_t)kN, -1.0f), pd((size_t)kN, -1.0f), Le(3 * (size_t)kN, -1.0f);
        std::vector<uint8_t> pm((size_t)kN, 0xEE), dm((size_t)kN, 0xEE), st((size_t)kN, 0xEE), st2((size_t)kN, 0xEE);
        OrEmissionPdfs pdfs;
        pdfs.pdfPosition = pp.data();
        pdfs.pdfDirection = pd.data();
        pdfs.positionMeasure = pm.data();
        pdfs.directionMeasure = dm.data();
        pdfs.status = st.data();
        s.service->pdfEmission(kN, handles.data(), points.data(), dirs.data(), &pdfs);
        s.service->evalEmission(kN, handles.data(), points.data(), dirs.data(), te.data(), keys.data(), Le.data(), st2.data());
        auto append = [&](const void *p, size_t bytes) {
            const uint8_t *b = static_cast<const uint8_t *>(p);
            all.insert(all.end(), b, b + bytes);
        };
        append(pp.data(), pp.size() * 4);
        append(pd.data(), pd.size() * 4);
        append(pm.data(), pm.size());
        append(dm.data(), dm.size());
        append(st.data(), st.size());
        append(Le.data(), Le.size() * 4);
        append(st2.data(), st2.size());
        return all;
    }

    void repeatAndThreads() {
        SeamSet seams;
        LT_CHECK(addAnalytic(seams));
        if (seams.lights.size() != 6)
            return;
        prepareSeams(seams);
        StandaloneService main(seams);
        const std::vector<uint8_t> first = runQueries(main, 0.0f);
        LT_CHECK(first.size() > 1000); // the answers are not empty
        LT_CHECK(runQueries(main, 0.0f) == first);   // twice
        LT_CHECK(runQueries(main, 0.37f) == first);  // at any shutter fraction
        LT_CHECK(runQueries(main, 1.0f) == first);
        // four threads at once over the same instances
        constexpr int kThreads = 4;
        std::vector<std::unique_ptr<StandaloneService>> services;
        for (int t = 0; t < kThreads; ++t)
            services.push_back(std::make_unique<StandaloneService>(seams));
        std::vector<std::vector<uint8_t>> results((size_t)kThreads);
        std::atomic<int> ready{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; ++t)
            threads.emplace_back([&, t] {
                ++ready;
                while (ready.load() < kThreads) {
                } // start together
                std::vector<uint8_t> r;
                for (int rep = 0; rep < 20; ++rep)
                    r = runQueries(*services[(size_t)t], (float)(rep % 3) * 0.5f);
                results[(size_t)t] = std::move(r);
            });
        for (std::thread &th : threads)
            th.join();
        for (int t = 0; t < kThreads; ++t)
            LT_CHECK(results[(size_t)t] == first);
    }

    // ---- the preparation count ----------------------------------------------------------------------------------------------------

    class CProvider : public openrender::shading::ISeamLightProvider {
        public:
            std::vector<SeamLight> lights;
            int seamLights(const SeamLight **out) override {
                *out = lights.data();
                return (int)lights.size();
            }
    };

    void prepareOncePerFrame() {
        SeamSet counting;
        Params none;
        LT_CHECK(counting.add("lt_counting", none, 301));
        if (counting.lights.size() != 1)
            return;
        // the preparations made by the add (none: makeSeamLight creates, it does not prepare)
        LT_CHECK_INT(g_log.calls, 0);
        CProvider provider;
        provider.lights = counting.lights;
        openrender::shading::setSeamLightProvider(&provider);

        std::mutex lock;
        int hooks = 0, wrongCount = 0, noFrame = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            const LightFrame *f = ctx.lightFrame();
            std::lock_guard<std::mutex> l(lock);
            ++hooks;
            if (f == nullptr || f->numSeamLights != 1 || f->seamLights[0].instance != provider.lights[0].instance) {
                ++noFrame;
                return;
            }
            int calls;
            {
                std::lock_guard<std::mutex> l2(g_log.lock);
                calls = g_log.calls;
            }
            if (calls != (int)f->frame) // frame 1 has seen one preparation, frame 2 two: never fewer (before the threads) and never more
                ++wrongCount;
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.threads = 4;
        o.size = 64;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-frames-plain.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        openrender::shading::setSeamLightProvider(nullptr);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(hooks > 0); // the frames were shaded
        LT_CHECK_INT(noFrame, 0);
        LT_CHECK_INT(wrongCount, 0);
        LT_CHECK_INT(g_log.calls, 2); // once per frame
        const std::thread::id self = std::this_thread::get_id();
        for (const std::thread::id &t : g_log.threads)
            LT_CHECK(t == self); // on the main thread
        LT_CHECK_INT(g_log.maxInFlight.load(), 1); // never concurrently
    }

} // namespace

OR_REGISTER_LIGHT(countingGetter)

int main() {
    repeatAndThreads();
    prepareOncePerFrame();
    return LT_RESULT("LightService_Purity");
}
