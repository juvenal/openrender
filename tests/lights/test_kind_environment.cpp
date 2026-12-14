/*
 * Spec 041, Phase 4 (T039), LightKind_Environment_* (labels light_service, shading): the `environment` kind (constant radiance from every direction, no map),
 * direct queries, no renderer. One program, one section per process:
 *
 *   Irradiance   the mean of Li cos+ / pdf over a receiver's hemisphere equals pi Le (the integral of the cosine over the hemisphere), N = 16 batches of 16384
 *                samples, the bound within 2% of the value (McCap); the light directions are uniform on the sphere (E[wi_z^2] = 1/3, N = 16 batches of 16384,
 *                cap 2%). Every sample is OK, class INFINITE, measure SOLID_ANGLE, flags 0, contribution Le, opacity 1, a unit wi.
 *   PdfIntegral  pdf = 1 / (4 pi) for every sample, to float rounding, and pdfDirect integrates to 1 over the sphere (a 128 x 256 midpoint quadrature of a
 *                constant: the only error is the float rounding of the density, kFloatTol); pdfDirect agrees with sampleDirect bit for bit.
 *   Distance     distance is +infinity for every sample, at any reference point, with measure SOLID_ANGLE.
 *
 * Closed forms: the cosine integrates to pi over a hemisphere and the uniform sphere density is 1 / (4 pi) (standard). Red on the starting tree: builds, and
 * fails by assertion (the kind is a stub answering UNSUPPORTED).
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    constexpr float kLe[3] = {2.0f, 1.0f, 0.5f};

    // an environment of Le = (2, 1, 0.5): the parameter list only has to live while the instance is created
    struct EnvKind {
            static Kind make() {
                Params p;
                p.f("intensity", 2.0f).color("lightcolor", 1.0f, 0.5f, 0.25f);
                return Kind("environment", p);
            }
            Kind kind = make();
    };

    const V3 kP = {0.3, -0.7, 1.1}, kNs = {0, 0, 1};

    void checkSample(const DirectOut &o, int i) {
        const int e = o.entry(i);
        LT_CHECK(e >= 0);
        if (e < 0)
            return;
        LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
        LT_CHECK_INT(o.lightClass[e], OR_LIGHT_INFINITE);
        LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
        LT_CHECK_INT(o.flags[e], 0);
        for (int k = 0; k < 3; ++k) {
            LT_CHECK_BITS(o.contribution[3 * (size_t)e + k], kLe[k]);
            LT_CHECK_BITS(o.opacity[3 * (size_t)e + k], 1.0f);
        }
        LT_CHECK_NEAR(length(o.wiOf(e)), 1.0, 1e-6);
        LT_CHECK(std::isfinite(o.pdf[e]));
        LT_CHECK_NEAR(o.pdf[e] * 4.0 * kPi, 1.0, kFloatTol);
    }

    void irradiance() {
        EnvKind env;
        LT_CHECK(env.kind.ok());
        if (!env.kind.ok())
            return;
        constexpr int kBatches = 16, kBatchSize = 16384;
        std::vector<std::array<double, 3>> est(kBatches);
        std::vector<double> z2(kBatches);
        for (int b = 0; b < kBatches; ++b) {
            const DirectOut o = sampleDirect(env.kind, repeat3(kP, kBatchSize), repeat3(kNs, kBatchSize), uniforms(0xE01000 + (uint64_t)b, kBatchSize, 2));
            est[(size_t)b] = {0, 0, 0};
            z2[(size_t)b] = 0;
            for (int i = 0; i < kBatchSize; ++i) {
                if (b == 0)
                    checkSample(o, i);
                const int e = o.entry(i);
                if (e < 0 || o.status[e] != OR_LIGHT_STATUS_OK || !(o.pdf[e] > 0.0f))
                    continue;
                const V3 wi = o.wiOf(e);
                z2[(size_t)b] += wi[2] * wi[2] / kBatchSize;
                const double w = std::fmax(0.0, dot(wi, kNs));
                for (int c = 0; c < 3; ++c)
                    est[(size_t)b][(size_t)c] += (double)o.contribution[3 * (size_t)e + c] * w / (double)o.pdf[e] / kBatchSize;
            }
        }
        McCap cap;
        cap.relative = 0.02;
        for (int c = 0; c < 3; ++c) {
            const std::string what = "environment irradiance ch" + std::to_string(c) + " (N=16, batch=16384)";
            mcCheck(__FILE__, __LINE__, what.c_str(), kBatches, [&](int b) { return est[(size_t)b][(size_t)c]; }, kPi * kLe[c], cap);
        }
        mcCheck(__FILE__, __LINE__, "environment E[wi_z^2] (N=16, batch=16384)", kBatches, [&](int b) { return z2[(size_t)b]; }, 1.0 / 3.0, cap);
    }

    void pdfIntegral() {
        EnvKind env;
        LT_CHECK(env.kind.ok());
        if (!env.kind.ok())
            return;
        // the density at every direction of a 128 x 256 midpoint quadrature, summed over the sphere; the light point is of no use at infinity (zero)
        const std::vector<float> P = repeat3(kP, 1), Ns = repeat3(kNs, 1);
        auto integrand = [&](const double *d) {
            OrLightPoint lp;
            std::memset(&lp, 0, sizeof(lp));
            const PdfOut o = pdfDirect(env.kind, P, Ns, {lp}, {(float)d[0], (float)d[1], (float)d[2]});
            LT_CHECK_INT(o.measure[0], OR_LIGHT_MEASURE_SOLID_ANGLE);
            return (double)o.pdf[0];
        };
        const double total = integrateSphere(integrand, 128, 256, 0.0);
        std::printf("  environment: integral of pdfDirect over the sphere = %.9g (128 x 256 strata, a constant integrand)\n", total);
        LT_CHECK_NEAR(total, 1.0, kFloatTol);

        // pdfDirect at a sample's own point and direction returns the sample's pdf and measure bit for bit
        constexpr int n = 1024;
        const DirectOut o = sampleDirect(env.kind, repeat3(kP, n), repeat3(kNs, n), uniforms(0xE02000, n, 2));
        std::vector<float> Pn = repeat3(kP, n), Nn = repeat3(kNs, n), wi;
        std::vector<OrLightPoint> points;
        for (int i = 0; i < n; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0);
            if (e < 0)
                return;
            for (int c = 0; c < 3; ++c)
                wi.push_back(o.wi[3 * (size_t)e + c]);
            points.push_back(o.point[e]);
        }
        const PdfOut p = pdfDirect(env.kind, Pn, Nn, points, wi);
        for (int i = 0; i < n; ++i) {
            LT_CHECK_BITS(p.pdf[(size_t)i], o.pdf[(size_t)o.entry(i)]);
            LT_CHECK_INT(p.measure[(size_t)i], o.measure[(size_t)o.entry(i)]);
        }
    }

    void distance() {
        EnvKind env;
        LT_CHECK(env.kind.ok());
        if (!env.kind.ok())
            return;
        for (const V3 &P : {V3{0, 0, 0}, kP, V3{-1000.0, 250.0, 3.0}}) {
            constexpr int n = 64;
            const DirectOut o = sampleDirect(env.kind, repeat3(P, n), repeat3(kNs, n), uniforms(0xE03000, n, 2));
            for (int i = 0; i < n; ++i) {
                const int e = o.entry(i);
                LT_CHECK(e >= 0);
                if (e < 0)
                    continue;
                LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
                LT_CHECK(std::isinf(o.distance[e]) && o.distance[e] > 0.0f);
                LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
                LT_CHECK_INT(o.lightClass[e], OR_LIGHT_INFINITE);
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "Irradiance")
        irradiance();
    else if (which == "PdfIntegral")
        pdfIntegral();
    else if (which == "Distance")
        distance();
    else {
        std::printf("usage: test_kind_environment <Irradiance|PdfIntegral|Distance>\n");
        return 2;
    }
    return LT_RESULT(("LightKind_Environment_" + which).c_str());
}
