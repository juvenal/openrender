/*
 * Spec 041, Phase 9 (T102), LightBound_Irradiance_{quad,disk}-{rslo,slo}-{reyes,zbuffer,raytrace} (labels light_service, shading, shading_parity): SC-003, US3-1, FR-019. The service's
 * estimate of the irradiance of a bound classic light, on spec 057's quad and disk probes (the shipped arealight, intensity 10; tests/lights/scenes/lt-bound-{quad,disk}.rib), converges
 * to the closed form and to iterateBoundAreaLight's, and its error falls with the number of samples.
 *
 * In one shading call (a consumer hook, the first batch with at least 16 points) the hook
 *   - finds the bound light, asks `eligibleLights` for it and calls `sampleLight` 1024 times with the draws of a fixed-seed generator (the draws are the CALLER's: one pair per point
 *     per call). The estimate of point i from a sample is  Cl . max(0, n_r . wi) / pdf  (the service applies no V / (n pdfA), no cosine and no 1 / r^2: the shader's Cl holds the
 *     emitter cosine and the 1 / r^2, FR-020), 0 for a NO_SAMPLE;
 *   - calls the public iterateLights once (the receiver asks for 1024 samples with `Attribute "arealight" "int samples" [1024]`) and forms the same sum from its entries
 *     (savedState[0] is the vector toward the emitter point, [1] is the scaled Cl).
 * Checks, with the printed N, sigma and bound of mcStats.h:
 *   closed form   the reference estimate of every point is within 5 standard errors of the closed form (the scene and the quadrature agree: this part passes before the service exists);
 *   convergence   the mean over the points of the service's estimate, in batches of one call, passes mcCheck against the sum of the closed forms (bound 5 sigma / sqrt(N) and at most 2%),
 *                 and every point is within 5 of its own standard errors of its closed form;
 *   agreement     every point's service mean is within 5 combined standard errors of the reference's mean;
 *   falling error the root-mean-square relative error over the points of the running mean falls with 16, 64 and 256 calls, by at least a fifth at each step of four times the samples
 *                 (the expectation is a half).
 * `quad` and `disk` x `rslo` and `slo` (the format of the light shader) x the three camera hiders (one ctest each).
 *
 * Red on the Phase 8 tree: the service has no bound-light sample (the light is listed as not wired and its samples are UNAVAILABLE).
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

    void run(const std::string &shape, const std::string &format, const std::string &hider) {
        std::mutex lock;
        bool done = false, haveLight = false, haveSamples = false;
        std::string what = shape + " " + format + " " + hider;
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
            haveLight = true;
            const int n = ref->n, np = batch.numPoints;
            std::vector<V3> nr((size_t)n);
            std::vector<double> expected((size_t)n);
            double expectedSum = 0;
            for (int i = 0; i < n; ++i) {
                nr[(size_t)i] = unitOf(ref->Ns + 3 * i);
                const V3 P{ref->P[3 * i], ref->P[3 * i + 1], ref->P[3 * i + 2]};
                expected[(size_t)i] = shape == "quad" ? quadIrradiance(P, nr[(size_t)i], kIntensity) : diskIrradiance(P, nr[(size_t)i], kIntensity);
                if (i < np)
                    expectedSum += expected[(size_t)i];
            }
            int positive = 0;
            for (int i = 0; i < np; ++i)
                positive += expected[(size_t)i] > 1e-6 ? 1 : 0;
            std::printf("  %s: %d points, closed form sum %.6f, %d points with a positive irradiance\n", what.c_str(), np, expectedSum, positive);
            LT_CHECK(positive >= np / 2); // the scene lights most of the receiver: a test that expects zero everywhere proves nothing

            // the service: kCalls calls, one draw pair per point per call
            const EligibleLights el = svc->eligibleLights(*ref);
            const int idx = eligibleIndex(el, light);
            LT_CHECK(idx >= 0); // a bound light with emitters is eligible
            std::vector<std::vector<double>> x((size_t)kCalls, std::vector<double>((size_t)np, 0.0));
            if (idx >= 0) {
                Pcg rng(0xB0A5D1u + (uint64_t)(shape == "disk"));
                std::vector<float> u(2 * (size_t)n);
                for (int c = 0; c < kCalls; ++c) {
                    for (float &v : u)
                        v = rng.next();
                    const OrDirectAnswer a = svc->sampleLight(*ref, el, el.lights[(size_t)idx].handle, u.data());
                    for (int i = 0; i < np && i < a.numPoints; ++i) {
                        if (a.count[(size_t)i] != 1)
                            continue;
                        const size_t e = (size_t)a.first[(size_t)i];
                        if (a.status[e] == OR_LIGHT_STATUS_OK && a.pdf[e] > 0.0f) {
                            haveSamples = true;
                            const double cr = std::max(0.0, nr[(size_t)i][0] * a.wi[3 * e] + nr[(size_t)i][1] * a.wi[3 * e + 1] + nr[(size_t)i][2] * a.wi[3 * e + 2]);
                            x[(size_t)c][(size_t)i] = (double)a.contribution[3 * e] * cr / (double)a.pdf[e];
                        }
                    }
                }
            }

            // the reference: the public iterateLights over the same batch (the receiver's 1024 samples)
            const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, nullptr);
            std::vector<double> refMean((size_t)np, 0.0), refSe((size_t)np, 0.0);
            for (int i = 0; i < np; ++i) {
                double sum = 0, sum2 = 0;
                for (const CShadedLight *e : entries) {
                    double v = 0.0;
                    if (e->lightTags[i] == 0) {
                        const float *L = e->savedState[0] + 3 * i;
                        const double len = std::sqrt((double)L[0] * L[0] + (double)L[1] * L[1] + (double)L[2] * L[2]);
                        const double cr = len > 0 ? std::max(0.0, (nr[(size_t)i][0] * L[0] + nr[(size_t)i][1] * L[1] + nr[(size_t)i][2] * L[2]) / len) : 0.0;
                        v = (double)e->savedState[1][3 * i] * cr;
                    }
                    sum += v;
                    sum2 += v * v;
                }
                refMean[(size_t)i] = sum;
                const double ne = (double)entries.size();
                refSe[(size_t)i] = ne > 1 ? std::sqrt(std::max(0.0, sum2 - sum * sum / ne) * ne / (ne - 1.0)) : 0.0; // the standard error of the sum of ne independent entries
            }
            std::printf("  %s: iterateBoundAreaLight left %zu entries per point\n", what.c_str(), entries.size());
            LT_CHECK(entries.size() >= 256);

            // 1. the reference against the closed form (this part is green before the service exists)
            int refBad = 0;
            for (int i = 0; i < np; ++i)
                if (std::fabs(refMean[(size_t)i] - expected[(size_t)i]) > 5.0 * refSe[(size_t)i] + 1e-6 * (1.0 + expected[(size_t)i]))
                    ++refBad;
            std::printf("  %s: the reference is outside 5 standard errors of the closed form at %d of %d points\n", what.c_str(), refBad, np);
            LT_CHECK_INT(refBad, 0);

            if (!haveSamples)
                return;
            // 2. convergence: the mean over the points, one call per batch
            mcCheck(__FILE__, __LINE__, (what + ": the service's mean irradiance over the points").c_str(), kCalls, [&](int c) {
                double s = 0;
                for (int i = 0; i < np; ++i)
                    s += x[(size_t)c][(size_t)i];
                return s;
            }, expectedSum);
            std::vector<double> svcMean((size_t)np, 0.0), svcSe((size_t)np, 0.0);
            int svcBad = 0, agreeBad = 0;
            for (int i = 0; i < np; ++i) {
                double sum = 0, sum2 = 0;
                for (int c = 0; c < kCalls; ++c) {
                    sum += x[(size_t)c][(size_t)i];
                    sum2 += x[(size_t)c][(size_t)i] * x[(size_t)c][(size_t)i];
                }
                svcMean[(size_t)i] = sum / kCalls;
                const double var = std::max(0.0, sum2 / kCalls - svcMean[(size_t)i] * svcMean[(size_t)i]) * kCalls / (kCalls - 1.0);
                svcSe[(size_t)i] = std::sqrt(var / kCalls);
                if (std::fabs(svcMean[(size_t)i] - expected[(size_t)i]) > 5.0 * svcSe[(size_t)i] + 1e-6 * (1.0 + expected[(size_t)i]))
                    ++svcBad;
                // 3. agreement with iterateBoundAreaLight
                if (std::fabs(svcMean[(size_t)i] - refMean[(size_t)i]) > 5.0 * std::sqrt(svcSe[(size_t)i] * svcSe[(size_t)i] + refSe[(size_t)i] * refSe[(size_t)i]) + 1e-6 * (1.0 + expected[(size_t)i]))
                    ++agreeBad;
            }
            std::printf("  %s: %d points outside 5 standard errors of the closed form, %d outside 5 combined standard errors of iterateBoundAreaLight\n", what.c_str(), svcBad, agreeBad);
            LT_CHECK_INT(svcBad, 0);
            LT_CHECK_INT(agreeBad, 0);
            // 4. the error falls with the samples
            double rms[3] = {0, 0, 0};
            const int counts[3] = {16, 64, 256};
            for (int k = 0; k < 3; ++k) {
                double acc = 0;
                int used = 0;
                for (int i = 0; i < np; ++i) {
                    if (!(expected[(size_t)i] > 1e-6))
                        continue;
                    double s = 0;
                    for (int c = 0; c < counts[k]; ++c)
                        s += x[(size_t)c][(size_t)i];
                    const double rel = (s / counts[k] - expected[(size_t)i]) / expected[(size_t)i];
                    acc += rel * rel;
                    ++used;
                }
                rms[k] = used > 0 ? std::sqrt(acc / used) : 0.0;
            }
            std::printf("  %s: rms relative error %.5f (16 samples), %.5f (64), %.5f (256); ratios %.3f and %.3f (a half is expected)\n", what.c_str(), rms[0], rms[1], rms[2], rms[1] / rms[0],
                        rms[2] / rms[1]);
            LT_CHECK(rms[0] > 0.0);
            LT_CHECK(rms[1] < 0.8 * rms[0]);
            LT_CHECK(rms[2] < 0.8 * rms[1]);
        });
        SessionOptions o;
        o.hider = hider;
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-" + shape + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(haveLight);
        LT_CHECK(haveSamples); // the service returned samples (the red form of this test stops here)
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: test_bound_irradiance <quad|disk> <rslo|slo> <reyes|zbuffer|raytrace>\n");
        return 2;
    }
    run(argv[1], argv[2], argv[3]);
    return LT_RESULT((std::string("LightBound_Irradiance_") + argv[1] + "-" + argv[2] + "-" + argv[3]).c_str());
}
