/*
 * Spec 041, Phase 10, LightBound_EmissionSelection-{rslo,slo} (labels light_service, shading): the emission set of a frame with several kinds of light, FR-016 and light-service.md "Emission
 * set". The scene (tests/lights/scenes/lt-bound-select.rib) holds two bound lights of different areas (the quad probe's, area 4, and a 1 x 1 quad, area 1; arealight, intensity 10) and a
 * classic pointlight; the test adds a seam point light (intensity 5) to the frame of the shading call it runs in (SeamFrame, prepared as the core prepares a seam light).
 *
 *   SET        the emission set is the two bound lights and the seam light, m_e = 3: every sample's pdfSelect is (float)(1/3), the three lights are drawn, and the pdfSelect of the lights drawn
 *              sums to 1; the classic light is never drawn (no handle of the frame's lights that AreaLightSource did not bind, and a classic handle answers UNSUPPORTED from pdfEmission);
 *   FREQUENCY  the lights are drawn with the frequency they report: the counts of the three handles in 98304 samples pass a chi-square against 1/3 each (2 degrees of freedom, p = 0.001);
 *   POWER      the estimator Le w / (pdfPosition pdfDirection pdfSelect) (a DELTA density counted as 1; w is inside Le for a bound light) conditioned on each light has the power of its kind
 *              times m_e, pi 10 A for the bound lights (125.66 and 31.42) and 4 pi 5 for the point light (62.83), and over all samples the mean is their sum, 219.91 (mcCheck, N = 32 batches).
 *
 * Red on the Phase 9 tree: the bound lights are not in the emission set (only the seam light is, m_e = 1) and answer UNSUPPORTED.
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "emissionTestSupport.h"
#include "lightRegistry.h"
#include "mcStats.h"

using namespace lighttest;
using namespace lighttest::emission;

namespace {

    constexpr int kBatches = 32, kPer = 3072;
    constexpr double kPi = 3.14159265358979323846;

    void run(const std::string &format) {
        std::mutex lock;
        bool done = false, haveSamples = false;
        const std::string what = "emission selection " + format;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            if (ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 1)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            done = true;
            const openrender::shading::LightFrame *frame0 = ctx.lightFrame();
            LT_CHECK(frame0->numLights >= 3); // the two bound lights and the classic light (and whatever else the frame has bound: the set is what is bound AND emits)
            SeamSet seams;
            Params point;
            point.f("intensity", 5.0f).point("from", 0, 0, 0);
            LT_CHECK(seams.add("point", point, 77));
            OrLightFrameView view;
            std::memset(&view, 0, sizeof(view));
            for (int k = 0; k < 3; ++k) {
                view.worldMin[k] = -10.0f;
                view.worldMax[k] = 10.0f;
            }
            view.numChannels = 3;
            for (const openrender::shading::SeamLight &s : seams.lights)
                s.kind->prepare(s.instance, nullptr, &view);
            SeamFrame sf(ctx, seams);
            const openrender::shading::LightFrame *frame = ctx.lightFrame();
            CLightService &svc = *ctx.lightService();

            // the power of each light of the set: index in the frame's lights (bound) or the seam's, by what AreaLightSource bound
            std::map<int, double> power; // handle index -> its power
            std::map<int, long> count;
            std::map<int, std::vector<double>> perBatch, perBatchCount;
            std::map<int, std::string> name;
            long samples = 0, notOk = 0, badSelect = 0, classicDrawn = 0;
            std::vector<double> total((size_t)kBatches, 0.0);
            double selectSum = 0;
            std::map<int, float> selectOf;
            for (int b = 0; b < kBatches; ++b) {
                const Query q = makeQuery(*frame, kPer, 0x5E1EC700ull + (uint64_t)b, (uint32_t)(b * kPer));
                const Asked r = ask(svc, q);
                if (!r.allOk) {
                    for (int i = 0; i < kPer; ++i)
                        notOk += r.a.status[(size_t)i] != OR_LIGHT_STATUS_OK;
                    continue;
                }
                std::map<int, double> sum, cnt;
                for (int i = 0; i < kPer; ++i) {
                    const size_t s = (size_t)i;
                    ++samples;
                    const OrLightHandle &h = r.a.light[s];
                    ++count[h.index];
                    badSelect += bitsOf(r.a.pdfSelect[s]) != bitsOf((float)(1.0 / 3.0));
                    selectOf[h.index] = r.a.pdfSelect[s];
                    if (h.index < frame->numLights) {
                        const openrender::shading::AreaLightInfo info = ctx.areaLightSampler()->areaLight(ctx, frame->lights[h.index]);
                        classicDrawn += !info.bound;
                    }
                    const double pp = r.a.positionMeasure[s] == OR_LIGHT_MEASURE_DELTA ? 1.0 : (double)r.a.pdfPosition[s];
                    const double pd = r.a.directionMeasure[s] == OR_LIGHT_MEASURE_DELTA ? 1.0 : (double)r.a.pdfDirection[s];
                    const double e = (double)r.a.Le[3 * s] / (pp * pd * (double)r.a.pdfSelect[s]);
                    total[(size_t)b] += e / kPer;
                    sum[h.index] += e;
                    cnt[h.index] += 1.0;
                }
                for (auto &kv : sum) {
                    perBatch[kv.first].push_back(kv.second / cnt[kv.first]);
                }
            }
            haveSamples = samples > 0;
            for (auto &kv : selectOf)
                selectSum += kv.second;
            std::printf("  %s: %ld samples, %ld not OK, %zu lights drawn, %ld with pdfSelect != 1/3, %ld samples of a classic light, sum of the pdfSelect of the lights drawn %.7f\n", what.c_str(), samples,
                        notOk, count.size(), badSelect, classicDrawn, selectSum);
            LT_CHECK_INT(samples, (long)kBatches * kPer);
            LT_CHECK_INT(notOk, 0);
            LT_CHECK_INT(count.size(), 3);
            LT_CHECK_INT(badSelect, 0);
            LT_CHECK_INT(classicDrawn, 0);
            LT_CHECK_NEAR(selectSum, 1.0, 1e-6);
            if (samples == 0 || count.size() != 3)
                return;
            // frequency: chi-square of the three counts against 1/3 each
            double chi = 0;
            for (auto &kv : count)
                chi += ((double)kv.second - samples / 3.0) * ((double)kv.second - samples / 3.0) / (samples / 3.0);
            std::printf("  %s: draw frequencies chi-square %.2f (critical %.3f at p = 0.001, 2 degrees of freedom)\n", what.c_str(), chi, chiSquareCritical(2));
            LT_CHECK(chi < chiSquareCritical(2));
            // a classic handle answers UNSUPPORTED from pdfEmission (FR-016)
            {
                OrLightHandle classic{0, nullptr};
                const Asked probe = ask(svc, makeQuery(*frame, 4, 1));
                classic = OrLightHandle{0, openrender::shading::classicLightTable()};
                OrLightPoint pt;
                std::memset(&pt, 0, sizeof(pt));
                float dir[3] = {0, 0, 1}, pp = 0, pd = 0;
                uint8_t pm = 0, dm = 0, st = 0;
                openrender::shading::OrEmissionPdfs out{&pp, &pd, &pm, &dm, &st};
                svc.pdfEmission(1, &classic, &pt, dir, &out);
                LT_CHECK_INT(st, OR_LIGHT_STATUS_UNSUPPORTED);
                (void)probe;
            }
            // power: each light's conditional estimator is m_e times its power; the total is the sum
            const double expectedTotal = kPi * 10.0 * 4.0 + kPi * 10.0 * 1.0 + 4.0 * kPi * 5.0;
            for (auto &kv : perBatch) {
                const int index = kv.first;
                double expected = 0;
                if (index >= frame->numLights)
                    expected = 4.0 * kPi * 5.0;
                else
                    expected = kPi * 10.0 * ctx.areaLightSampler()->areaLight(ctx, frame->lights[index]).totalArea;
                const std::vector<double> &v = kv.second;
                if (index >= frame->numLights) { // the seam point light: its estimator is the same number for every sample (a delta position, a uniform direction), so mcCheck's sigma is rounding
                    for (double e : v)
                        LT_CHECK_NEAR(e / 3.0, expected, 1e-5 * expected);
                    continue;
                }
                mcCheck(__FILE__, __LINE__, (what + ": the power of light " + std::to_string(index) + " (estimator conditioned on it, divided by m_e = 3)").c_str(), (int)v.size(),
                        [&](int b) { return v[(size_t)b] / 3.0; }, expected);
            }
            mcCheck(__FILE__, __LINE__, (what + ": the total emitted power, the sum over the lights").c_str(), kBatches, [&](int b) { return total[(size_t)b]; }, expectedTotal);
        });
        SessionOptions o;
        o.hider = "reyes";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-select.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
        LT_CHECK(haveSamples);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_bound_emission_selection <rslo|slo>\n");
        return 2;
    }
    run(argv[1]);
    return LT_RESULT((std::string("LightBound_EmissionSelection-") + argv[1]).c_str());
}
