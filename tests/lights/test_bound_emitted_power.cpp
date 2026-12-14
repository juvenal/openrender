/*
 * Spec 041, Phase 10 (T114), LightBound_EmittedPower-{rslo,slo} (labels light_service, shading): SC-005, decision 3, FR-002. The emission of a bound classic light, asked of the service
 * from a consumer hook (inside a shading call) on spec 057's quad probe (the shipped arealight, intensity 10, one quad at x = 3 facing -x, 2 x 2, area 4).
 *
 * A bound light emits from its emitters (contracts/classic-adapter.md "Emission"): the position is drawn uniformly by area, the direction uniformly on the hemisphere about the emitter's
 * normal, and Le is the shader's Cl with the receiver at unit distance in that direction, Ps = P + direction (the photon pass's convention), so Le already carries the emitter cosine and
 * the estimator of its kind is Le / (pdfPosition pdfDirection pdfSelect) (light-service.md "Emission estimators": no second w, the closed form is pi intensity totalArea).
 *
 * N = 32 batches of 2048 samples (each sample its own subpath key and four draws from a fixed-seed generator). Checks, with the printed N, sigma and bound of mcStats.h:
 *   POWER      the batch means of the estimator pass mcCheck against pi * 10 * 4 (bound 5 sigma / sqrt(N), at most 2%); the estimator is a genuine Monte Carlo one (Le follows the cosine);
 *   SAMPLES    every sample is OK with the position measure AREA and the direction measure SOLID_ANGLE, the flag GEOMETRY_IN_CONTRIBUTION, pdfSelect 1 (the one emitting light) and the
 *              light handle of the bound light; its origin lies on the quad, its direction is a unit vector in the emitter's hemisphere (the normal of the sample's point is -x), and
 *              Le is the shader's value at unit distance: 10 (direction . N), in every channel, to 1e-4 relative plus 2e-5 absolute (the float rounding of Ps - P);
 *   AGREEMENT  pdfEmission and evalEmission at each sample's own point and direction return the sample's pdfs and measures and its Le, bit for bit (light-abi.md rule 2).
 * The values of the densities themselves (1 / totalArea, 1 / (2 pi)) are pinned by LightBound_EmissionDensity against what is drawn, not here: a power that is right for the wrong
 * reason (a density wrong in the way the weight cancels) is that test's business.
 *
 * With the argument `two` the light is lt_bound_two (two illuminate constructs that together equal arealight, one inside a narrower cone): Le is the sum over the constructs, as for the direct
 * sample, so every check above holds unchanged and the power is arealight's.
 *
 * Red on the Phase 9 tree: sampleEmission answers UNSUPPORTED for a bound light (the kind's entry points are stubs and the bound light is not in the emission set).
 */
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

#include "emissionTestSupport.h"
#include "mcStats.h"

using namespace lighttest;
using namespace lighttest::emission;

namespace {

    constexpr int kBatches = 32, kPer = 2048;
    constexpr double kIntensity = 10.0;

    void run(const std::string &format, const std::string &lightName, const std::string &scene) {
        std::mutex lock;
        bool done = false, haveSamples = false;
        const std::string what = "bound emission " + lightName + " " + format;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, lightName);
            if (light == nullptr || ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 1)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            done = true;
            CLightService &svc = *ctx.lightService();
            const openrender::shading::AreaLightInfo info = ctx.areaLightSampler()->areaLight(ctx, light);
            LT_CHECK(info.bound);
            LT_CHECK_NEAR(info.totalArea, 4.0, 1e-9);
            std::vector<double> estimates((size_t)kBatches, 0.0);
            long samples = 0, notOk = 0, badMeasure = 0, badFlag = 0, badSelect = 0, badHandle = 0, offQuad = 0, badDir = 0, wrongSide = 0, badLe = 0, badAgree = 0;
            double worstLe = 0.0;
            OrLightHandle first{};
            bool haveFirst = false;
            for (int b = 0; b < kBatches; ++b) {
                const Query q = makeQuery(*ctx.lightFrame(), kPer, 0xE1115510ull + (uint64_t)b, (uint32_t)(b * kPer));
                const Asked r = ask(svc, q);
                if (!r.allOk) {
                    for (int i = 0; i < kPer; ++i)
                        notOk += r.a.status[(size_t)i] != OR_LIGHT_STATUS_OK;
                    continue;
                }
                double sum = 0;
                for (int i = 0; i < kPer; ++i) {
                    const size_t s = (size_t)i;
                    ++samples;
                    badMeasure += r.a.positionMeasure[s] != OR_LIGHT_MEASURE_AREA || r.a.directionMeasure[s] != OR_LIGHT_MEASURE_SOLID_ANGLE;
                    badFlag += (r.a.flags[s] & OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION) == 0;
                    badSelect += r.a.pdfSelect[s] != 1.0f;
                    if (!haveFirst) {
                        first = r.a.light[s];
                        haveFirst = true;
                    }
                    badHandle += r.a.light[s].index != first.index || r.a.light[s].kind != first.kind;
                    const float *o = &r.a.origin[3 * s], *d = &r.a.direction[3 * s];
                    offQuad += std::fabs(o[0] - 3.0f) > 1e-4f || o[1] < -1.0001f || o[1] > 1.0001f || o[2] < 0.9999f || o[2] > 3.0001f;
                    const double dl = std::sqrt((double)d[0] * d[0] + (double)d[1] * d[1] + (double)d[2] * d[2]);
                    badDir += std::fabs(dl - 1.0) > 1e-5;
                    // the emitter's normal: the sampler's N is not unit length (it carries the polygon's area scale), the shader normalizes it
                    const OrLightPoint &pt = r.a.point[s];
                    const double nl = std::sqrt((double)pt.N[0] * pt.N[0] + (double)pt.N[1] * pt.N[1] + (double)pt.N[2] * pt.N[2]);
                    const double nx = pt.N[0] / nl, ny = pt.N[1] / nl, nz = pt.N[2] / nl;
                    const double c = (double)d[0] * nx + (double)d[1] * ny + (double)d[2] * nz;
                    wrongSide += std::fabs(nx + 1.0) > 1e-5 || std::fabs(ny) > 1e-5 || std::fabs(nz) > 1e-5 || c < -1e-6;
                    for (int k = 0; k < 3; ++k) {
                        // the shader's L is Ps - P with Ps = P + d in float at a distance of about 3: a few 1e-7 of absolute error in L, so in c (grazing directions have a large relative one)
                        const double diff = std::fabs((double)r.a.Le[3 * s + (size_t)k] - kIntensity * c);
                        worstLe = std::max(worstLe, diff / (1e-6 + std::fabs(kIntensity * c)));
                        badLe += diff > 1e-4 * std::fabs(kIntensity * c) + 2e-5;
                    }
                    // the estimator of its kind: Le / (pdfPosition pdfDirection pdfSelect)
                    const double denom = (double)r.a.pdfPosition[s] * (double)r.a.pdfDirection[s] * (double)r.a.pdfSelect[s];
                    sum += denom > 0.0 ? (double)r.a.Le[3 * s] / denom : 0.0;
                    // pdfEmission and evalEmission at the sample's own light point and direction
                    bool agree = r.pdfStatus[s] == OR_LIGHT_STATUS_OK && r.evalStatus[s] == OR_LIGHT_STATUS_OK;
                    agree = agree && bitsOf(r.pdfPosition[s]) == bitsOf(r.a.pdfPosition[s]) && bitsOf(r.pdfDirection[s]) == bitsOf(r.a.pdfDirection[s]);
                    agree = agree && r.pdfPm[s] == r.a.positionMeasure[s] && r.pdfDm[s] == r.a.directionMeasure[s];
                    for (int k = 0; k < 3; ++k)
                        agree = agree && bitsOf(r.evalLe[3 * s + (size_t)k]) == bitsOf(r.a.Le[3 * s + (size_t)k]);
                    badAgree += !agree;
                }
                estimates[(size_t)b] = sum / kPer;
            }
            haveSamples = samples > 0;
            std::printf("  %s: %ld samples; %ld not OK, %ld wrong measures, %ld without the flag, %ld with pdfSelect != 1, %ld with another light, %ld origins off the quad, %ld directions not unit, %ld on the wrong side, "
                        "%ld Le off the shader's value (worst relative error %.2e), %ld pdfEmission/evalEmission disagreements\n",
                        what.c_str(), samples, notOk, badMeasure, badFlag, badSelect, badHandle, offQuad, badDir, wrongSide, badLe, worstLe, badAgree);
            LT_CHECK_INT(samples, (long)kBatches * kPer);
            LT_CHECK_INT(notOk, 0);
            LT_CHECK_INT(badMeasure, 0);
            LT_CHECK_INT(badFlag, 0);
            LT_CHECK_INT(badSelect, 0);
            LT_CHECK_INT(badHandle, 0);
            LT_CHECK_INT(offQuad, 0);
            LT_CHECK_INT(badDir, 0);
            LT_CHECK_INT(wrongSide, 0);
            LT_CHECK_INT(badLe, 0);
            LT_CHECK_INT(badAgree, 0);
            if (samples > 0)
                mcCheck(__FILE__, __LINE__, (what + ": the emitted power, mean of Le / (pdfPosition pdfDirection pdfSelect), against pi intensity totalArea").c_str(), kBatches,
                        [&](int b) { return estimates[(size_t)b]; }, 3.14159265358979323846 * kIntensity * info.totalArea);
        });
        SessionOptions o;
        o.hider = "reyes";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/" + scene + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
        LT_CHECK(haveSamples); // the service answered with samples (the red form of this test stops here)
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_bound_emitted_power <rslo|slo> [two]\n");
        return 2;
    }
    const bool two = argc > 2 && std::string(argv[2]) == "two";
    // `two`: lt_bound_two, whose constructs together equal arealight: the emission's Le is the SUM over the constructs, so the power is arealight's
    run(argv[1], two ? "lt_bound_two" : "arealight", two ? "lt-bound-two" : "lt-bound-quad");
    return LT_RESULT((std::string(two ? "LightBound_EmittedPower_TwoConstructs-" : "LightBound_EmittedPower-") + argv[1]).c_str());
}
