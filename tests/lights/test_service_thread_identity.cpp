/*
 * Spec 041, Phase 12 (T132), LightService_ThreadIdentity_{reyes,zbuffer,raytrace} (labels light_service, shading, determinism): SC-006, US6-1. Every answer of the light service is a function of the
 * point, the light and the sample alone: the same frame rendered with one thread and with four gives the same records, on each camera hider.
 *
 * The scene (tests/lights/scenes/lt-det-mixed.rib, 64 x 64 so that every hider has several buckets to spread over its threads) has a bound arealight, a shadowspot, a pointlight and a distantlight in
 * front of a flagged wall and a receiver; the frame's seam lights, handed to the core through setSeamLightProvider, are the six analytic kinds and a counting kind. A consumer hook, called on every
 * render thread for every shading call, asks the context's service everything it answers and records it in the harness recorder (mutex guarded, restricted to the first numRealVertices points of the
 * batch, a key recorded twice must carry the same bits: conflicts() counts the ones that do not):
 *   per point, for every eligible light (the classic lights, the bound light, the seam lights), with the draws of the keyed streams (lightkeys::lightDraw and selectDraw: functions of the point's key):
 *     k 1  sampleLight: status, class, measure, flags, wi, contribution, opacity, distance, pdf, pdfSelect, light point (position and normal), per entry, ordinal j of the entry
 *     k 2  visibility (EXACT requested) of each entry: transmittance, quality, valid
 *     k 3  sampleDirect (the selection among the lights): the first entry of the point
 *   per sample of the frame (a fixed query of 64 subpath roots, the same in every call): sampleEmission, pdfEmission and evalEmission at its own points (k 10 to 12)
 * in two passes: the frame as it is (the analytic seam lights and the counting kind), and a frame whose only seam light is a mesh light with the bound light's identity (made in the hook).
 * Checks, for each of `.rslo` and `.slo`:
 *   MAPS      the map of the render at -t:1 equals the map at -t:4, as maps keyed by (point key, light key, ordinal, k) and sorted, never compared in call order (checkRecordsEqual: the number of
 *             compared entries is greater than 0 and equal to the number the one-thread map holds); no key was recorded twice with other bits (conflicts() 0); no recorded point was out of range;
 *   PREPARE   the counting seam kind's prepare ran exactly once for the frame, at -t:1 and at -t:4 (the core prepares a shared seam instance once, before the threads);
 *   SEED      (once per hider, `.rslo`) another sampling seed (Option "sampling" "int seed") gives a different map with the same number of entries, equally distributed: the mean contribution of
 *             the direct samples of the two seeds agree to 10% (the sequences are different, not different in kind).
 *
 * The tests are green on arrival (no implementation is written in Phase 12); the mutations of T135 (a selection draw keyed by the light, a draw keyed by the thread index) are run after the
 * coordinator's approval.
 */
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "lightAbi.hpp"
#include "lightKindSupport.h"
#include "emissionTestSupport.h"

using namespace lighttest;
using namespace lighttest::emission;
using openrender::shading::SeamLight;

namespace {

    // ---- the counting seam kind -----------------------------------------------------------------------------------------------------

    std::atomic<int> g_prepareCalls{0};

    OrLightInstance *createCounting(int, const OrLightParam *) { return openrender::shading::lightkind::makeInstance("lt_counting_ti"); }
    void destroyCounting(OrLightInstance *i) { delete i; }
    void prepareCounting(OrLightInstance *, OrLightHost *, const OrLightFrameView *) { ++g_prepareCalls; }
    void classifyCounting(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *c) {
        for (int p = 0; p < ref->n; ++p)
            c[p] = OR_LIGHT_DELTA_POSITION;
    }
    void sampleDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *, OrDirectSamples *) {}
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {}
    void sampleEmissionNone(OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {}
    void pdfEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {}
    void evalEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) {}

    const OrLightKindTable kCounting = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "lt_counting_ti", nullptr, 0, createCounting, destroyCounting, prepareCounting,
                                        classifyCounting, sampleDirectNone, pdfDirectNone, sampleEmissionNone, pdfEmissionNone, evalEmissionNone,
                                        nullptr}; // evalDirect: spec 042 steps the light ABI to 1.1.0 (maintainer decision 2026-12-15)
    const OrLightKindTable *countingGetter() { return &kCounting; }

    class CProvider : public openrender::shading::ISeamLightProvider {
        public:
            std::vector<SeamLight> lights;
            int seamLights(const SeamLight **out) override {
                *out = lights.data();
                return (int)lights.size();
            }
    };

    bool addSeams(SeamSet &set) {
        Params point, spot, distant, rect, sphere, env, none;
        point.f("intensity", 2.0f).point("from", 0, 0, 3);
        spot.f("intensity", 3.0f).point("from", 1, 0, 3).point("to", 0, 0, 0);
        distant.f("intensity", 0.5f).point("from", 0, 0, 5).point("to", 0, 0, 0);
        rect.f("intensity", 1.5f).point("P0", -1, -1, 2).vector("edge1", 0, 2, 0).vector("edge2", 2, 0, 0);
        sphere.f("intensity", 1.25f).point("center", 0, 3, 4).f("radius", 1.0f);
        env.f("intensity", 0.75f);
        return set.add("point", point, 11) && set.add("spot", spot, 12) && set.add("distant", distant, 13) && set.add("rect", rect, 14) && set.add("sphere", sphere, 15) &&
               set.add("environment", env, 16) && set.add("lt_counting_ti", none, 17);
    }

    // ---- what the hook records -----------------------------------------------------------------------------------------------------

    void queries(CShadingContext &ctx, const ClosureBatch &batch, CRecorder &rec, uint64_t passTag, std::atomic<long> &directSamples, std::atomic<double> &contributionSum) {
        CLightService &svc = *ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc.referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        const int n = ref->n;
        const CShadingState *ss = ctx.currentShadingState;
        const openrender::sampling::Backend backend = ctx.samplingConfig().backend;
        const uint16_t depth = (uint16_t)ctx.rayDepth();
        const EligibleLights el = svc.eligibleLights(*ref);
        auto put = [&](int i, uint64_t lightKey, int ordinal, int k, const std::vector<float> &v) { rec.recordPoint(batch, i, lightKey ^ (passTag << 56), ordinal, k, v.data(), (int)v.size()); };
        auto entryValues = [&](const OrDirectAnswer &a, size_t e) {
            std::vector<float> v = {(float)a.status[e], (float)a.lightClass[e], (float)a.measure[e], (float)a.flags[e], a.wi[3 * e], a.wi[3 * e + 1], a.wi[3 * e + 2], a.contribution[3 * e],
                                    a.contribution[3 * e + 1], a.contribution[3 * e + 2], a.opacity[3 * e], a.opacity[3 * e + 1], a.opacity[3 * e + 2], a.distance[e], a.pdf[e], a.pdfSelect[e],
                                    a.point[e].P[0], a.point[e].P[1], a.point[e].P[2], a.point[e].N[0], a.point[e].N[1], a.point[e].N[2]};
            return v;
        };
        // every eligible light, with the draws of the point's own keyed stream
        for (size_t k = 0; k < el.lights.size(); ++k) {
            std::vector<float> u((size_t)n * 2);
            for (int i = 0; i < n; ++i) {
                const openrender::sampling::Sample2D d = openrender::shading::lightkeys::lightDraw(backend, ss->pointKeys[i], el.lights[k].key, 0, 1, depth);
                u[2 * (size_t)i] = d.u;
                u[2 * (size_t)i + 1] = d.v;
            }
            const OrDirectAnswer a = svc.sampleLight(*ref, el, el.lights[k].handle, u.data());
            std::vector<OrVisibilityResult> vis(a.status.size());
            if (!vis.empty())
                svc.visibility(*ref, a, OR_VISIBILITY_EXACT, vis.data());
            for (int i = 0; i < n && i < batch.numPoints; ++i)
                for (int j = 0; j < a.count[(size_t)i]; ++j) {
                    const size_t e = (size_t)(a.first[(size_t)i] + j);
                    put(i, el.lights[k].key, j, 1, entryValues(a, e));
                    put(i, el.lights[k].key, j, 2, {vis[e].transmittance[0], (float)vis[e].quality, (float)vis[e].valid});
                    if (a.status[e] == OR_LIGHT_STATUS_OK) {
                        ++directSamples;
                        double expected = contributionSum.load();
                        while (!contributionSum.compare_exchange_weak(expected, expected + (double)a.contribution[3 * e])) {
                        }
                    }
                }
        }
        // the selection among them
        {
            std::vector<float> u((size_t)n * 3);
            for (int i = 0; i < n; ++i) {
                const openrender::sampling::Sample2D d = openrender::shading::lightkeys::lightDraw(backend, ss->pointKeys[i], 0, 0, 1, depth);
                u[3 * (size_t)i] = d.u;
                u[3 * (size_t)i + 1] = d.v;
                u[3 * (size_t)i + 2] = openrender::shading::lightkeys::selectDraw(backend, ss->pointKeys[i], 0, 1, depth);
            }
            const OrDirectAnswer a = svc.sampleDirect(*ref, el, u.data(), nullptr);
            for (int i = 0; i < n && i < batch.numPoints; ++i)
                if (a.count[(size_t)i] > 0) {
                    std::vector<float> v = entryValues(a, (size_t)a.first[(size_t)i]);
                    v.push_back((float)a.light[(size_t)a.first[(size_t)i]].index);
                    put(i, 0xD1, 0, 3, v);
                }
        }
        // the frame's emission: the same fixed query in every call, a key recorded again must carry the same bits
        {
            constexpr int kN = 64;
            const Query q = makeQuery(*ctx.lightFrame(), kN, 0x7E57ull);
            const Asked r = ask(svc, q);
            for (int i = 0; i < kN; ++i) {
                const size_t s = (size_t)i;
                std::vector<float> v = {(float)r.a.status[s], (float)r.a.positionMeasure[s], (float)r.a.directionMeasure[s], (float)r.a.flags[s], (float)r.a.light[s].index, r.a.origin[3 * s],
                                        r.a.origin[3 * s + 1], r.a.origin[3 * s + 2], r.a.direction[3 * s], r.a.direction[3 * s + 1], r.a.direction[3 * s + 2], r.a.Le[3 * s],
                                        r.a.Le[3 * s + 1], r.a.Le[3 * s + 2], r.a.pdfPosition[s], r.a.pdfDirection[s], r.a.pdfSelect[s]};
                RecordKey key;
                key.pointKey = q.keys[s];
                key.lightKey = 0xE31 ^ (passTag << 56);
                key.ordinal = 0;
                key.k = 10;
                rec.record(key, v.data(), (int)v.size());
                if (r.allOk) {
                    key.k = 11;
                    const float pv[2] = {r.pdfPosition[s], r.pdfDirection[s]};
                    rec.record(key, pv, 2);
                    key.k = 12;
                    rec.record(key, &r.evalLe[3 * s], 3);
                }
            }
        }
    }

    struct Outcome {
            RecordMap map;
            long conflicts = 0, outOfRange = 0, hooks = 0, directSamples = 0;
            double contributionSum = 0;
            int prepares = 0;
    };

    Outcome render(const std::string &hider, const std::string &format, int threads, int seed) {
        Outcome out;
        SeamSet seams;
        LT_CHECK(addSeams(seams));
        CProvider provider;
        provider.lights = seams.lights;
        openrender::shading::setSeamLightProvider(&provider);
        g_prepareCalls = 0;
        std::atomic<long> hooks{0}, directSamples{0};
        std::atomic<double> contributionSum{0.0};
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &rec) {
            if (ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 1 || ctx.currentShadingState == nullptr)
                return;
            ++hooks;
            queries(ctx, batch, rec, 1, directSamples, contributionSum);
            CShaderInstance *bound = findBoundLight(ctx, "arealight");
            if (bound != nullptr) { // pass 2: the frame whose only seam light is a mesh light with the bound light's identity
                SeamSet meshSeams;
                if (addMesh(meshSeams, static_cast<const CShaderGroupRefTarget *>(bound), 2.0f, 77)) {
                    SeamFrame sf(ctx, meshSeams);
                    queries(ctx, batch, rec, 2, directSamples, contributionSum);
                }
            }
        });
        SessionOptions o;
        o.hider = hider;
        o.format = format;
        o.threads = threads;
        o.size = 64;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-det-mixed.rib");
        LT_CHECK(!o.rib.empty());
        if (seed != 0)
            o.rib = "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n" + o.rib;
        const SessionResult r = runSession(o);
        openrender::shading::setSeamLightProvider(nullptr);
        LT_CHECK_INT(r.errors, 0);
        out.map = consumer.recorder().snapshot();
        out.conflicts = consumer.recorder().conflicts();
        out.outOfRange = consumer.recorder().outOfRange();
        out.hooks = hooks;
        out.directSamples = directSamples;
        out.contributionSum = contributionSum;
        out.prepares = g_prepareCalls.load();
        return out;
    }

    void run(const std::string &hider, const std::vector<std::string> &formats) {
        for (const std::string &format : formats) {
            const std::string what = "thread identity " + hider + " " + format;
            const Outcome one = render(hider, format, 1, 0);
            const Outcome four = render(hider, format, 4, 0);
            std::printf("  %s: %zu records at -t:1 (%ld shading calls), %zu at -t:4 (%ld), conflicts %ld and %ld, out of range %ld and %ld, prepares %d and %d\n", what.c_str(), one.map.size(),
                        one.hooks, four.map.size(), four.hooks, one.conflicts, four.conflicts, one.outOfRange, four.outOfRange, one.prepares, four.prepares);
            LT_CHECK(one.hooks > 0);
            LT_CHECK(one.map.size() > 0);
            LT_CHECK_INT(one.conflicts, 0);
            LT_CHECK_INT(four.conflicts, 0);
            LT_CHECK_INT(one.outOfRange, 0);
            LT_CHECK_INT(four.outOfRange, 0);
            LT_CHECK_INT(one.prepares, 1);
            LT_CHECK_INT(four.prepares, 1);
            checkRecordsEqual(__FILE__, __LINE__, what.c_str(), one.map, four.map, one.map.size());
        }
        // another seed: a different map, as many entries, the same distribution
        const Outcome a = render(hider, "rslo", 1, 0), b = render(hider, "rslo", 1, 7);
        const double meanA = a.directSamples > 0 ? a.contributionSum / (double)a.directSamples : 0.0, meanB = b.directSamples > 0 ? b.contributionSum / (double)b.directSamples : 0.0;
        std::printf("  seed %s: %zu and %zu records, mean contribution of the direct samples %.5f (seed 0) and %.5f (seed 7)\n", hider.c_str(), a.map.size(), b.map.size(), meanA, meanB);
        LT_CHECK(a.map.size() > 0);
        LT_CHECK(compareRecords(a.map, b.map).equal() == false); // a different sequence
        LT_CHECK(std::fabs((double)a.map.size() - (double)b.map.size()) <= 0.02 * (double)a.map.size()); // as many entries (the same lights at the same points)
        LT_CHECK(meanA > 0.0 && std::fabs(meanA - meanB) <= 0.10 * meanA); // equally distributed
    }

} // namespace

OR_REGISTER_LIGHT(countingGetter)

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_service_thread_identity <reyes|zbuffer|raytrace> [rslo] [slo]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<std::string> formats;
    for (int i = 2; i < argc; ++i)
        formats.push_back(argv[i]);
    if (formats.empty())
        formats.push_back("rslo");
    run(argv[1], formats);
    return LT_RESULT((std::string("LightService_ThreadIdentity_") + argv[1]).c_str());
}
