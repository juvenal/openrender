/*
 * Spec 041, Phase 4 (T038), LightKind_Sphere_* (labels light_service, shading): the `sphere` kind (an emitter that radiates outward only), direct queries, no
 * renderer. One program, one section per process:
 *
 *   OutsideIrradiance  Monte Carlo irradiance (mean of Li cos / pdf) equals pi Le (R/d)^2 for a receiver facing the centre (the integral of the cosine over the
 *                      cone of half angle asin(R/d)), at two points; N = 16 batches of 4096, the bound within 1% of the value. Each sample is on the visible cap
 *                      and its density is 1 / (2 pi (1 - cos alpha)), cos alpha = sqrt(1 - R^2/d^2), to float rounding.
 *   Inside             from inside (d = R/2) and on the sphere: the whole sphere is sampled uniformly by area (the octants are all covered, E[z^2] = 1/3 over
 *                      N = 16 batches of 8192, cap 2%), the density is finite and positive and equals r^2 / (A |cos thetaL|), the contribution is zero (outward
 *                      emission only) with status OK; the density integrates to 1 over the directions (N = 32 jittered quadratures of 256 x 512, cap 1%: N = 16 gave a bound of 1.02% on the narrow cone).
 *   PdfIntegral        outside: the density integrates to 1 over the directions that hit the sphere (same quadrature).
 *   PdfAgreement       pdfDirect at a sample's own point and direction returns the sample's pdf and measure bit for bit: outside, inside, on the sphere.
 *   ZeroRadius         radius 0: created, and every sample is NO_SAMPLE with a zero contribution, nothing non-finite.
 *
 * Conventions pinned: see test_kind_rect.cpp (one entry per point, host nullptr, class AREA, measure SOLID_ANGLE, flags 0, opacity 1, Le = (2, 1, 0.5),
 * a light point with P on the sphere and N the outward normal). A sample from inside or on the sphere has status OK and contribution 0 (light-service.md
 * "Conventions that need a sentence"). Closed forms: the cone integral of the cosine (standard), and the area-to-solid-angle conversion.
 *
 * Red on the starting tree: builds, and fails by assertion (the kind is a stub answering UNSUPPORTED).
 */
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    constexpr float kLe[3] = {2.0f, 1.0f, 0.5f};

    struct Sphere {
            V3 C;
            double R;
    };

    std::unique_ptr<Kind> makeKind(const Sphere &s) {
        Params p;
        p.f("intensity", 2.0f).color("lightcolor", 1.0f, 0.5f, 0.25f).point("center", (float)s.C[0], (float)s.C[1], (float)s.C[2]).f("radius", (float)s.R);
        return std::make_unique<Kind>("sphere", p);
    }

    struct Scene {
            const char *name;
            Sphere sphere;
            V3 P, Ns;
    };

    Scene outsideA() { return {"outside on axis", {{0, 0, 5}, 1.0}, {0, 0, 0}, {0, 0, 1}}; }
    Scene outsideB() {
        const V3 P = {1.0, 0.0, 0.5}, C = {0, 0, 5};
        return {"outside off axis", {C, 1.0}, P, normalize(C - P)};
    }
    Scene insideScene() { return {"inside", {{0, 0, 0}, 2.0}, {0, 0, 1}, {0, 0, 1}}; } // d = R / 2
    Scene onScene() { return {"on the sphere", {{0, 0, 0}, 2.0}, {0, 0, 2}, {0, 0, -1}}; }

    // the forward intersection of the ray P + t d with the sphere: the nearer root from outside, the farther one from inside or on it
    bool rayHit(const Sphere &s, const V3 &P, const V3 &d, V3 *hit) {
        const V3 oc = P - s.C;
        const double b = dot(oc, d), c = dot(oc, oc) - s.R * s.R, disc = b * b - c;
        if (disc < 0)
            return false;
        const double root = std::sqrt(disc);
        double t = c > 1e-12 ? -b - root : -b + root;
        if (c > 1e-12 && t <= 0)
            return false;
        if (t <= 1e-9)
            return false;
        *hit = P + t * d;
        return true;
    }

    // The checks every OK sample of a point passes: class, measure, flags, opacity, a light point on the sphere with the outward normal, wi and distance
    void checkSample(const Scene &s, const DirectOut &o, int i, bool insideOrOn) {
        const int e = o.entry(i);
        LT_CHECK(e >= 0);
        if (e < 0)
            return;
        LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
        LT_CHECK_INT(o.lightClass[e], OR_LIGHT_AREA);
        LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
        LT_CHECK_INT(o.flags[e], 0);
        for (int k = 0; k < 3; ++k) {
            LT_CHECK_BITS(o.contribution[3 * (size_t)e + k], insideOrOn ? 0.0f : kLe[k]); // outward emission only: zero from inside
            LT_CHECK_BITS(o.opacity[3 * (size_t)e + k], 1.0f);
        }
        LT_CHECK(std::isfinite(o.pdf[e]) && o.pdf[e] > 0.0f);
        const V3 q = vec(o.point[e]);
        LT_CHECK_NEAR(length(q - s.sphere.C) / s.sphere.R, 1.0, 1e-5);
        LT_CHECK_NEAR(length(vec(o.point[e].N) - normalize(q - s.sphere.C)), 0.0, 1e-5);
        LT_CHECK_NEAR(length(o.wiOf(e) - normalize(q - s.P)), 0.0, 1e-5);
        LT_CHECK_NEAR(o.distance[e] / length(q - s.P), 1.0, 1e-5);
    }

    // the cone sampling density from outside
    double coneDensity(const Scene &s) {
        const double d = length(s.sphere.C - s.P), cosAlpha = std::sqrt(1.0 - s.sphere.R * s.sphere.R / (d * d));
        return 1.0 / (2.0 * kPi * (1.0 - cosAlpha));
    }

    void outsideIrradiance() {
        for (const Scene &s : {outsideA(), outsideB()}) {
            auto k = makeKind(s.sphere);
            LT_CHECK(k->ok());
            if (!k->ok())
                continue;
            const double d = length(s.sphere.C - s.P);
            const double expectedPerLe = kPi * (s.sphere.R / d) * (s.sphere.R / d); // the integral of cos over the cone: pi sin^2 alpha
            constexpr int kBatches = 16, kBatchSize = 4096;
            std::vector<std::array<double, 3>> est(kBatches);
            for (int b = 0; b < kBatches; ++b) {
                const DirectOut o = sampleDirect(*k, repeat3(s.P, kBatchSize), repeat3(s.Ns, kBatchSize), uniforms(0x5C1000 + (uint64_t)b + (s.P[0] > 0 ? 100 : 0), kBatchSize, 2));
                est[(size_t)b] = {0, 0, 0};
                for (int i = 0; i < kBatchSize; ++i) {
                    const int e = o.entry(i);
                    if (b == 0) {
                        checkSample(s, o, i, false);
                        if (e >= 0)
                            LT_CHECK_NEAR(o.pdf[e] / coneDensity(s), 1.0, kFloatTol);
                        if (e >= 0) // on the visible cap: (q - C) . (P - C) >= R^2
                            LT_CHECK(dot(vec(o.point[e]) - s.sphere.C, s.P - s.sphere.C) >= s.sphere.R * s.sphere.R * (1.0 - 1e-5));
                    }
                    if (e < 0 || o.status[e] != OR_LIGHT_STATUS_OK || !(o.pdf[e] > 0.0f))
                        continue;
                    const double w = std::fmax(0.0, dot(o.wiOf(e), s.Ns));
                    for (int c = 0; c < 3; ++c)
                        est[(size_t)b][(size_t)c] += (double)o.contribution[3 * (size_t)e + c] * w / (double)o.pdf[e] / kBatchSize;
                }
            }
            McCap cap;
            cap.relative = 0.01;
            for (int c = 0; c < 3; ++c) {
                const std::string what = std::string("sphere ") + s.name + " ch" + std::to_string(c) + " (N=16, batch=4096)";
                mcCheck(__FILE__, __LINE__, what.c_str(), kBatches, [&](int b) { return est[(size_t)b][(size_t)c]; }, expectedPerLe * kLe[c], cap);
            }
        }
    }

    // The integral over the sphere of directions of pdfDirect at the ray's own hit, 32 jittered quadratures of 256 x 512 strata, against 1 within 1%
    void densityIntegral(const Scene &s, Kind &k, uint64_t seedBase) {
        const std::vector<float> P = repeat3(s.P, 1), Ns = repeat3(s.Ns, 1);
        auto integrand = [&](const double *d) {
            V3 hit;
            const V3 dir = {d[0], d[1], d[2]};
            if (!rayHit(s.sphere, s.P, dir, &hit))
                return 0.0;
            OrLightPoint lp;
            std::memset(&lp, 0, sizeof(lp));
            const V3 n = normalize(hit - s.sphere.C);
            for (int c = 0; c < 3; ++c) {
                lp.P[c] = (float)hit[c];
                lp.N[c] = (float)n[c];
            }
            const PdfOut o = pdfDirect(k, P, Ns, {lp}, {(float)d[0], (float)d[1], (float)d[2]});
            return o.measure[0] == OR_LIGHT_MEASURE_SOLID_ANGLE ? (double)o.pdf[0] : 0.0;
        };
        McCap cap;
        cap.relative = 0.01;
        const std::string what = std::string("sphere ") + s.name + " integral of pdf (N=32 seeds, 256x512 strata)";
        mcCheck(__FILE__, __LINE__, what.c_str(), 32, [&](int b) { return integrateSphere(integrand, 256, 512, 1.0, (uint32_t)(seedBase + (uint64_t)b)); }, 1.0, cap);
    }

    void inside() {
        for (const Scene &s : {insideScene(), onScene()}) {
            auto k = makeKind(s.sphere);
            LT_CHECK(k->ok());
            if (!k->ok())
                continue;
            constexpr int kBatches = 16, kBatchSize = 8192;
            const double area = 4.0 * kPi * s.sphere.R * s.sphere.R;
            std::vector<double> z2(kBatches);
            int octants[8] = {0};
            for (int b = 0; b < kBatches; ++b) {
                const DirectOut o = sampleDirect(*k, repeat3(s.P, kBatchSize), repeat3(s.Ns, kBatchSize), uniforms(0x5C2000 + (uint64_t)b + (s.P[2] == 2.0 ? 100 : 0), kBatchSize, 2));
                double sum = 0;
                for (int i = 0; i < kBatchSize; ++i) {
                    const int e = o.entry(i);
                    if (b == 0)
                        checkSample(s, o, i, true);
                    if (e < 0 || o.status[e] != OR_LIGHT_STATUS_OK)
                        continue;
                    const V3 q = vec(o.point[e]), n = normalize(q - s.sphere.C);
                    sum += n[2] * n[2];
                    if (b == 0) {
                        ++octants[(n[0] > 0 ? 1 : 0) + (n[1] > 0 ? 2 : 0) + (n[2] > 0 ? 4 : 0)];
                        // r^2 / (A |cos thetaL|) from the sample's own point (kSumTol: a distance, a cosine and a division from stored floats)
                        const V3 toLight = q - s.P;
                        const double expected = dot(toLight, toLight) / (area * std::fabs(dot(n, normalize(toLight))));
                        LT_CHECK_NEAR(o.pdf[e] / expected, 1.0, kSumTol);
                    }
                }
                z2[(size_t)b] = sum / kBatchSize;
            }
            for (int q = 0; q < 8; ++q)
                LT_CHECK(octants[q] >= 0.08 * kBatchSize); // the whole sphere is covered (each octant holds 12.5% of a uniform sample)
            McCap cap;
            cap.relative = 0.02;
            const std::string what = std::string("sphere ") + s.name + " E[z^2] of the light point (N=16, batch=8192)";
            mcCheck(__FILE__, __LINE__, what.c_str(), kBatches, [&](int b) { return z2[(size_t)b]; }, 1.0 / 3.0, cap);
            densityIntegral(s, *k, 0x5C2800 + (s.P[2] == 2.0 ? 100 : 0));
        }
    }

    void pdfIntegral() {
        for (const Scene &s : {outsideA(), outsideB()}) {
            auto k = makeKind(s.sphere);
            LT_CHECK(k->ok());
            if (k->ok())
                densityIntegral(s, *k, 0x5C3000 + (s.P[0] > 0 ? 100 : 0));
        }
    }

    void pdfAgreement() {
        for (const Scene &s : {outsideA(), outsideB(), insideScene(), onScene()}) {
            auto k = makeKind(s.sphere);
            LT_CHECK(k->ok());
            if (!k->ok())
                continue;
            constexpr int n = 2048;
            const DirectOut o = sampleDirect(*k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(0x5C4000, n, 2));
            std::vector<float> P, Ns, wi;
            std::vector<OrLightPoint> points;
            std::vector<int> entries;
            for (int i = 0; i < n; ++i) {
                const int e = o.entry(i);
                if (e < 0 || o.status[e] != OR_LIGHT_STATUS_OK)
                    continue;
                entries.push_back(e);
                for (int c = 0; c < 3; ++c) {
                    P.push_back((float)s.P[c]);
                    Ns.push_back((float)s.Ns[c]);
                    wi.push_back(o.wi[3 * (size_t)e + c]);
                }
                points.push_back(o.point[e]);
            }
            LT_CHECK_INT(entries.size(), n);
            const PdfOut p = pdfDirect(*k, P, Ns, points, wi);
            for (size_t j = 0; j < entries.size(); ++j) {
                LT_CHECK_BITS(p.pdf[j], o.pdf[entries[j]]);
                LT_CHECK_INT(p.measure[j], o.measure[entries[j]]);
            }
            std::printf("  sphere %s: %zu samples, pdfDirect == sampleDirect bit for bit\n", s.name, entries.size());
        }
    }

    void zeroRadius() {
        const Scene s = {"zero radius", {{0, 0, 5}, 0.0}, {0, 0, 0}, {0, 0, 1}};
        auto k = makeKind(s.sphere);
        LT_CHECK(k->ok()); // created: it answers NO_SAMPLE, it does not refuse
        if (!k->ok())
            return;
        constexpr int n = 64;
        const DirectOut o = sampleDirect(*k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(0x5C5000, n, 2));
        for (int i = 0; i < n; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
            LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_NONE);
            LT_CHECK_BITS(o.pdf[e], 0.0f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(o.contribution[3 * (size_t)e + c], 0.0f);
            LT_CHECK(finite3(&o.wi[3 * (size_t)e]) && std::isfinite(o.distance[e]));
        }
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "OutsideIrradiance")
        outsideIrradiance();
    else if (which == "Inside")
        inside();
    else if (which == "PdfIntegral")
        pdfIntegral();
    else if (which == "PdfAgreement")
        pdfAgreement();
    else if (which == "ZeroRadius")
        zeroRadius();
    else {
        std::printf("usage: test_kind_sphere <OutsideIrradiance|Inside|PdfIntegral|PdfAgreement|ZeroRadius>\n");
        return 2;
    }
    return LT_RESULT(("LightKind_Sphere_" + which).c_str());
}
