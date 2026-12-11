/*
 * Spec 041, Phase 9 follow-up (T101a), LightBound_TwoConstructs-{rslo,slo} (labels light_service, shading): a bound classic light with TWO illuminate constructs. iterateBoundAreaLight
 * scales and keeps every entry the light pushes, so the receiver's illuminance sums them; the service's one sample per point must carry the same energy: the SUM of the Cl of the entries
 * whose tag is 0 at the point (a point is a sample when ANY entry is; its Ol is the FIRST EXECUTED such entry's: illuminance walks the entries newest first, so a surface sees that one's Ol after the loop; the category and the direction stay the
 * emitter point's). contracts/classic-adapter.md "Phase 9 decisions".
 *
 * The test light, tests/lights/shaders/lt_bound_two.sl, on spec 057's quad probe (tests/lights/scenes/lt-bound-two.rib, intensity 10), has two constructs that together equal the
 * shipped arealight: the first, inside a cone of 0.6 radians about the emitter's normal, gives all of arealight's Cl (Ol 0.25), the second, over the whole hemisphere, gives all of it
 * outside that cone and 0 inside (Ol 0.5). Inside the cone both entries keep the point, outside only the second does.
 *
 * In one shading call (a consumer hook, the first batch with at least 16 points) the hook calls `sampleLight` 1024 times with the draws of a fixed-seed generator and checks
 *   exact        every sample is OK with measure AREA; its contribution is arealight's own value at the sample's emitter point, intensity c / |L|^2 with c = N_emitter . normalize(L),
 *                to 1e-4 relative, in all three channels (a first-entry-only sample has half of the points at 0 and the others unchanged: it fails here at every point outside the cone);
 *                its opacity is the first executed construct's among those that keep the point: 0.25 inside the cone (both keep it), 0.5 outside (only the second does); samples inside and outside the cone both occur, and so do points the narrow cone culls (the test would prove nothing otherwise);
 *   energy       the mean over the points of the estimate  Cl . max(0, n_r . wi) / pdf  passes mcCheck against the sum of the closed forms of the probe (bound 5 sigma / sqrt(N) and
 *                at most 2%), every point is within 5 of its own standard errors of its closed form, and within 5 combined standard errors of the mean of the entries the public
 *                iterateLights leaves for the same batch (the reference: the receiver asks for 1024 samples, two entries each; the reference's own standard error is taken as the service's).
 *
 * Red on the tree of Phase 9: serviceSampleBoundLight keeps the first entry only.
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

#include "boundTestSupport.h"
#include "mcStats.h"

using namespace lighttest;
using namespace lighttest::bound;

namespace {

    constexpr int kCalls = 1024;
    constexpr double kIntensity = 10.0;
    constexpr double kNarrow = 0.6;

    void run(const std::string &format) {
        std::mutex lock;
        bool done = false, haveLight = false, haveSamples = false;
        const std::string what = "two constructs " + format;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "lt_bound_two");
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
            haveLight = true;
            const int n = ref->n, np = batch.numPoints;
            std::vector<V3> nr((size_t)n);
            std::vector<double> expected((size_t)n);
            double expectedSum = 0;
            for (int i = 0; i < n; ++i) {
                nr[(size_t)i] = unitOf(ref->Ns + 3 * i);
                const V3 P{ref->P[3 * i], ref->P[3 * i + 1], ref->P[3 * i + 2]};
                expected[(size_t)i] = quadIrradiance(P, nr[(size_t)i], kIntensity);
                if (i < np)
                    expectedSum += expected[(size_t)i];
            }
            const EligibleLights el = svc->eligibleLights(*ref);
            const int idx = eligibleIndex(el, light);
            LT_CHECK(idx >= 0);
            if (idx < 0)
                return;

            std::vector<std::vector<double>> x((size_t)kCalls, std::vector<double>((size_t)np, 0.0));
            Pcg rng(0x7B0C0u);
            std::vector<float> u(2 * (size_t)n);
            long samples = 0, inside = 0, outside = 0, badCl = 0, badOl = 0, notOk = 0;
            double worstRel = 0.0;
            for (int c = 0; c < kCalls; ++c) {
                for (float &v : u)
                    v = rng.next();
                const OrDirectAnswer a = svc->sampleLight(*ref, el, el.lights[(size_t)idx].handle, u.data());
                for (int i = 0; i < np && i < a.numPoints; ++i) {
                    if (a.count[(size_t)i] != 1)
                        continue;
                    const size_t e = (size_t)a.first[(size_t)i];
                    if (a.status[e] != OR_LIGHT_STATUS_OK || !(a.pdf[e] > 0.0f)) {
                        ++notOk;
                        continue;
                    }
                    haveSamples = true;
                    ++samples;
                    // the shader's own value at the emitter point the sample names
                    const OrLightPoint &pt = a.point[e];
                    double L[3], l2 = 0;
                    for (int k = 0; k < 3; ++k) {
                        L[k] = (double)ref->P[3 * i + k] - (double)pt.P[k];
                        l2 += L[k] * L[k];
                    }
                    const double len = std::sqrt(l2);
                    const double ce = (pt.N[0] * L[0] + pt.N[1] * L[1] + pt.N[2] * L[2]) / (std::sqrt((double)pt.N[0] * pt.N[0] + (double)pt.N[1] * pt.N[1] + (double)pt.N[2] * pt.N[2]) * len);
                    const double want = kIntensity * ce / l2;
                    (ce > std::cos(kNarrow) ? inside : outside)++;
                    for (int k = 0; k < 3; ++k) {
                        const double got = a.contribution[3 * e + (size_t)k];
                        const double rel = std::fabs(got - want) / (1e-6 + std::fabs(want));
                        worstRel = std::max(worstRel, rel);
                        if (rel > 1e-4)
                            ++badCl;
                        if (std::fabs((double)a.opacity[3 * e + (size_t)k] - (ce > std::cos(kNarrow) ? 0.25 : 0.5)) > 1e-6)
                            ++badOl;
                    }
                    const double cr = std::max(0.0, nr[(size_t)i][0] * a.wi[3 * e] + nr[(size_t)i][1] * a.wi[3 * e + 1] + nr[(size_t)i][2] * a.wi[3 * e + 2]);
                    x[(size_t)c][(size_t)i] = (double)a.contribution[3 * e] * cr / (double)a.pdf[e];
                }
            }
            std::printf("  %s: %ld samples (%ld inside the cone of %.1f radians, %ld outside), %ld points without a sample, worst relative error of Cl %.2e, %ld wrong Cl channels, %ld wrong Ol channels\n",
                        what.c_str(), samples, inside, kNarrow, outside, notOk, worstRel, badCl, badOl);
            LT_CHECK(samples > 0);
            LT_CHECK_INT(notOk, 0); // every emitter point faces the receivers: the second construct keeps the point wherever the first one's cone culls it
            LT_CHECK(inside > samples / 20);  // both entries keep the point inside the cone
            LT_CHECK(outside > samples / 20); // only the second one outside it: a first-entry-only sample has none here
            LT_CHECK_INT(badCl, 0);
            LT_CHECK_INT(badOl, 0);
            if (!haveSamples)
                return;

            // energy: against the closed form of the probe, and against the entries of the public iterateLights
            mcCheck(__FILE__, __LINE__, (what + ": the service's mean irradiance over the points").c_str(), kCalls, [&](int c) {
                double s = 0;
                for (int i = 0; i < np; ++i)
                    s += x[(size_t)c][(size_t)i];
                return s;
            }, expectedSum);
            const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, nullptr);
            LT_CHECK(entries.size() >= 2 * 256);
            int svcBad = 0, agreeBad = 0;
            for (int i = 0; i < np; ++i) {
                double sum = 0, sum2 = 0;
                for (int c = 0; c < kCalls; ++c) {
                    sum += x[(size_t)c][(size_t)i];
                    sum2 += x[(size_t)c][(size_t)i] * x[(size_t)c][(size_t)i];
                }
                const double mean = sum / kCalls;
                const double var = std::max(0.0, sum2 / kCalls - mean * mean) * kCalls / (kCalls - 1.0);
                const double se = std::sqrt(var / kCalls);
                if (std::fabs(mean - expected[(size_t)i]) > 5.0 * se + 1e-6 * (1.0 + expected[(size_t)i]))
                    ++svcBad;
                double ref0 = 0;
                for (const CShadedLight *e : entries) {
                    if (e->lightTags[i] != 0)
                        continue;
                    const float *Lv = e->savedState[0] + 3 * i;
                    const double len = std::sqrt((double)Lv[0] * Lv[0] + (double)Lv[1] * Lv[1] + (double)Lv[2] * Lv[2]);
                    const double cr = len > 0 ? std::max(0.0, (nr[(size_t)i][0] * Lv[0] + nr[(size_t)i][1] * Lv[1] + nr[(size_t)i][2] * Lv[2]) / len) : 0.0;
                    ref0 += (double)e->savedState[1][3 * i] * cr;
                }
                if (std::fabs(mean - ref0) > 5.0 * std::sqrt(2.0) * se + 1e-6 * (1.0 + expected[(size_t)i]))
                    ++agreeBad;
            }
            std::printf("  %s: %d points outside 5 standard errors of the closed form, %d outside 5 combined standard errors of iterateLights' entries\n", what.c_str(), svcBad, agreeBad);
            LT_CHECK_INT(svcBad, 0);
            LT_CHECK_INT(agreeBad, 0);
        });
        SessionOptions o;
        o.hider = "reyes";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-two.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(haveLight);
        LT_CHECK(haveSamples);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_bound_two <rslo|slo>\n");
        return 2;
    }
    run(argv[1]);
    return LT_RESULT((std::string("LightBound_TwoConstructs-") + argv[1]).c_str());
}
