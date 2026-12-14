/*
 * Spec 041, Phase 10, LightBound_EmissionDensity-{rslo,slo} (labels light_service, shading): the densities a bound light's emission REPORTS against what it DRAWS. The emission of
 * the quad probe (tests/lights/scenes/lt-bound-quad.rib: x = 3, y in [-1, 1], z in [1, 3], normal -x, area 4) is asked of the service from a consumer hook, N = 64 batches of 4096
 * samples with a distinct subpath key and four fixed-seed draws each (so the test holds whichever of the two the kind takes its randomness from).
 *
 *   DRAWN      what the samples are, without reading a density: the position is uniform by area (ten equal bins of y and of z, chi-square at p = 0.001, 9 degrees of freedom) and
 *              the direction is uniform on the hemisphere about the emitter's normal (ten equal bins of cos theta = d . N, uniform in [0, 1] for a uniform direction; the azimuth about
 *              the normal in ten bins of the angle);
 *   CONVENTION the reported densities are the contract's: pdfPosition = 1 / totalArea and pdfDirection = 1 / (2 pi), to 4 FLT_EPSILON, and pdfEmission returns the same at the sample's own point;
 *   DENSITY    E[h / pdf] = integral of h for integrands that are not constant, so a density that does not match the draws shows even when the weight Le / pdf happens to cancel (the
 *              power of LightBound_EmittedPower is such a constant): h = y^2 over the quad (4/3, pdfPosition), h = (z - 2)^2 (4/3), h = (d . N)^2 over the hemisphere (2 pi / 3, pdfDirection),
 *              h = d_y^2 (2 pi / 3), and the product y^2 (d . N)^2 against pdfPosition pdfDirection (4/3 x 2 pi / 3); each passes mcCheck (5 sigma / sqrt(N), at most 2%), printed.
 *
 * The mutation of validation.md that breaks the density only reports the cosine density |d . N| / pi for the hemisphere's uniform draws: the power's weight Le / (pdfPosition pdfDirection)
 * is still the constant pi intensity totalArea, so LightBound_EmittedPower passes and this program fails (DENSITY and CONVENTION).
 *
 * Red on the Phase 9 tree: sampleEmission answers UNSUPPORTED for a bound light.
 */
#include <cfloat>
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

    constexpr int kBatches = 64, kPer = 4096, kBins = 10;
    constexpr double kPi = 3.14159265358979323846;

    // chi-square of the counts of equal-probability bins
    double chiSquare(const std::vector<long> &counts, long total) {
        const double expected = (double)total / (double)counts.size();
        double s = 0;
        for (long c : counts)
            s += ((double)c - expected) * ((double)c - expected) / expected;
        return s;
    }

    void binCheck(const char *what, const std::vector<long> &counts, long total) {
        const double stat = chiSquare(counts, total), crit = chiSquareCritical((int)counts.size() - 1);
        std::printf("  %s: chi-square %.2f (critical %.2f at p = 0.001, %zu bins, %ld samples)\n", what, stat, crit, counts.size(), total);
        LT_CHECK(stat < crit);
    }

    void run(const std::string &format) {
        std::mutex lock;
        bool done = false, haveSamples = false;
        const std::string what = "bound emission density " + format;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 1)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            done = true;
            CLightService &svc = *ctx.lightService();
            std::vector<long> binY(kBins, 0), binZ(kBins, 0), binCos(kBins, 0), binAz(kBins, 0);
            std::vector<double> ePosY2((size_t)kBatches), ePosZ2((size_t)kBatches), eDirC2((size_t)kBatches), eDirY2((size_t)kBatches), eJoint((size_t)kBatches);
            long samples = 0, notOk = 0, badPosPdf = 0, badDirPdf = 0, badPdfEmission = 0;
            for (int b = 0; b < kBatches; ++b) {
                const Query q = makeQuery(*ctx.lightFrame(), kPer, 0xDE510000ull + (uint64_t)b, (uint32_t)(b * kPer));
                const Asked r = ask(svc, q);
                if (!r.allOk) {
                    for (int i = 0; i < kPer; ++i)
                        notOk += r.a.status[(size_t)i] != OR_LIGHT_STATUS_OK;
                    continue;
                }
                double sy = 0, sz = 0, sc = 0, sdy = 0, sj = 0;
                for (int i = 0; i < kPer; ++i) {
                    const size_t s = (size_t)i;
                    ++samples;
                    const double y = r.a.origin[3 * s + 1], z = r.a.origin[3 * s + 2];
                    const double dx = r.a.direction[3 * s], dy = r.a.direction[3 * s + 1], dz = r.a.direction[3 * s + 2];
                    const double c = -dx; // d . N, N = (-1, 0, 0)
                    const double pp = r.a.pdfPosition[s], pd = r.a.pdfDirection[s];
                    binY[(size_t)std::min(kBins - 1, std::max(0, (int)std::floor((y + 1.0) / 2.0 * kBins)))]++;
                    binZ[(size_t)std::min(kBins - 1, std::max(0, (int)std::floor((z - 1.0) / 2.0 * kBins)))]++;
                    binCos[(size_t)std::min(kBins - 1, std::max(0, (int)std::floor(c * kBins)))]++;
                    // the azimuth about the normal: the angle of (d_y, d_z) in [0, 2 pi)
                    const double az = std::atan2(dz, dy) + kPi;
                    binAz[(size_t)std::min(kBins - 1, std::max(0, (int)std::floor(az / (2.0 * kPi) * kBins)))]++;
                    badPosPdf += std::fabs(pp - 0.25) > 4.0 * FLT_EPSILON * 0.25;
                    badDirPdf += std::fabs(pd - 1.0 / (2.0 * kPi)) > 4.0 * FLT_EPSILON / (2.0 * kPi);
                    badPdfEmission += bitsOf(r.pdfPosition[s]) != bitsOf(r.a.pdfPosition[s]) || bitsOf(r.pdfDirection[s]) != bitsOf(r.a.pdfDirection[s]);
                    // E[h / pdf]
                    sy += y * y / pp;
                    sz += (z - 2.0) * (z - 2.0) / pp;
                    sc += c * c / pd;
                    sdy += dy * dy / pd;
                    sj += y * y * c * c / (pp * pd);
                }
                ePosY2[(size_t)b] = sy / kPer;
                ePosZ2[(size_t)b] = sz / kPer;
                eDirC2[(size_t)b] = sc / kPer;
                eDirY2[(size_t)b] = sdy / kPer;
                eJoint[(size_t)b] = sj / kPer;
            }
            haveSamples = samples > 0;
            std::printf("  %s: %ld samples, %ld not OK, %ld pdfPosition != 1 / totalArea, %ld pdfDirection != 1 / (2 pi), %ld pdfEmission disagreements\n", what.c_str(), samples, notOk, badPosPdf,
                        badDirPdf, badPdfEmission);
            LT_CHECK_INT(samples, (long)kBatches * kPer);
            LT_CHECK_INT(notOk, 0);
            if (samples == 0)
                return;
            binCheck("DRAWN position, y in ten equal bins", binY, samples);
            binCheck("DRAWN position, z in ten equal bins", binZ, samples);
            binCheck("DRAWN direction, cos theta in ten equal bins (uniform on the hemisphere)", binCos, samples);
            binCheck("DRAWN direction, the azimuth about the normal in ten equal bins", binAz, samples);
            LT_CHECK_INT(badPosPdf, 0);
            LT_CHECK_INT(badDirPdf, 0);
            LT_CHECK_INT(badPdfEmission, 0);
            mcCheck(__FILE__, __LINE__, (what + ": E[y^2 / pdfPosition] = 4/3").c_str(), kBatches, [&](int b) { return ePosY2[(size_t)b]; }, 4.0 / 3.0);
            mcCheck(__FILE__, __LINE__, (what + ": E[(z - 2)^2 / pdfPosition] = 4/3").c_str(), kBatches, [&](int b) { return ePosZ2[(size_t)b]; }, 4.0 / 3.0);
            mcCheck(__FILE__, __LINE__, (what + ": E[(d . N)^2 / pdfDirection] = 2 pi / 3").c_str(), kBatches, [&](int b) { return eDirC2[(size_t)b]; }, 2.0 * kPi / 3.0);
            mcCheck(__FILE__, __LINE__, (what + ": E[d_y^2 / pdfDirection] = 2 pi / 3").c_str(), kBatches, [&](int b) { return eDirY2[(size_t)b]; }, 2.0 * kPi / 3.0);
            mcCheck(__FILE__, __LINE__, (what + ": E[y^2 (d . N)^2 / (pdfPosition pdfDirection)] = 4/3 x 2 pi / 3").c_str(), kBatches, [&](int b) { return eJoint[(size_t)b]; },
                    4.0 / 3.0 * 2.0 * kPi / 3.0);
        });
        SessionOptions o;
        o.hider = "reyes";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-quad.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
        LT_CHECK(haveSamples);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_bound_emission_density <rslo|slo>\n");
        return 2;
    }
    run(argv[1]);
    return LT_RESULT((std::string("LightBound_EmissionDensity-") + argv[1]).c_str());
}
