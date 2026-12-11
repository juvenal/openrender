/*
 * Spec 041, Phase 5 opening (coordinator addition after the Phase 4 review), LightKind_Finite (labels light_service, shading): light-abi.md rule 3 (no NaN, no infinity
 * in any output) at the two places the Phase 4 review found a hole. One program, both cases:
 *
 *   SphereCone  a sphere seen from outside at R / d = 1e-2 .. 1e-12 (R = 1, d = 100 .. 1e12): the pdf of the cone is 1 / (2 pi (1 - cos a)) with sin a = R / d, and
 *               1 - cos a underflows to 0 in double for R / d below about 1e-8, which made the pdf infinite. The closed form here is written without cancellation,
 *               1 - cos a = 2 sin^2(a / 2) with a = asin(R / d), so it does not depend on the code under test. Per ratio: status OK, measure SOLID_ANGLE, a finite
 *               positive pdf within kFloatTol of the closed form, pdfDirect bit for bit the sample's pdf, a finite unit wi, a finite positive distance, and (for ratios
 *               where a float point can still say which side of the axis it is on, R / d >= 1e-3) an angle to the axis no larger than a plus float rounding. When the pdf
 *               itself overflows a float (R / d = 1e-20 gives about 3e39) the sample is NO_SAMPLE (measure NONE, pdf 0, zero contribution) and pdfDirect answers
 *               measure NONE, pdf 0.
 *   SpotCone    a spot with coneangle 2.0 (wider than pi / 2) and a non-integer beamdistribution 2.5: pow(cos, 2.5) of a negative cosine is NaN; a direction inside the
 *               cone with a negative cosine has falloff 0 (status OK, a zero contribution), nothing is non-finite, and the closed form of the RISpec shader holds where
 *               the cosine is positive. The same for the emission side: sampleEmission's Le is finite everywhere, exactly 0 for a direction with a negative cosine inside
 *               the cone, and evalEmission returns it bit for bit.
 *
 * Red on the Phase 4 tree: builds and fails by assertion (a non-finite pdf at R / d <= 1e-8 or so; a NaN contribution and Le for the spot).
 */
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    bool finite3(const float *p) { return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]); }

    // 1 / (2 pi (1 - cos a)) with sin a = ratio, without the cancellation of 1 - cos a
    double coneDensity(double ratio) {
        const double a = std::asin(ratio), h = std::sin(0.5 * a);
        return 1.0 / (2.0 * kPi * 2.0 * h * h);
    }

    void sphereCone() {
        const double ratios[] = {1e-2, 1e-3, 1e-4, 1e-6, 1e-8, 1e-10, 1e-12};
        for (double ratio : ratios) {
            const float dist = (float)(1.0 / ratio); // R = 1
            const double d = (double)dist, r = 1.0 / d;
            Params p;
            p.f("radius", 1.0f).point("center", 0.0f, 0.0f, dist);
            Kind k("sphere", p);
            LT_CHECK(k.ok());
            if (!k.ok())
                continue;
            std::ostringstream name;
            name << "sphere R/d = " << r;
            const std::string label = name.str();
            const std::vector<float> P = {0, 0, 0}, Ns = {0, 0, 1};
            const double expected = coneDensity(r);
            for (int s = 0; s < 4; ++s) {
                const float u[2] = {0.1f + 0.25f * (float)s, 0.37f + 0.2f * (float)s};
                const DirectOut o = sampleDirect(k, P, Ns, {u[0], u[1]});
                const int e = o.entry(0);
                LT_CHECK(e >= 0);
                if (e < 0)
                    continue;
                if (!(o.status[e] == OR_LIGHT_STATUS_OK && o.measure[e] == OR_LIGHT_MEASURE_SOLID_ANGLE)) {
                    lighttest::fail(__FILE__, __LINE__, label + ": status " + std::to_string(o.status[e]) + " measure " + std::to_string(o.measure[e]) + ", expected OK and SOLID_ANGLE");
                    continue;
                }
                const bool fin = std::isfinite(o.pdf[e]) && o.pdf[e] > 0.0f && finite3(&o.wi[3 * (size_t)e]) && std::isfinite(o.distance[e]) && o.distance[e] > 0.0f &&
                                 finite3(&o.contribution[3 * (size_t)e]) && finite3(o.point[e].P) && finite3(o.point[e].N);
                if (!fin) {
                    lighttest::fail(__FILE__, __LINE__, label + ": a non-finite or non-positive output (pdf " + std::to_string(o.pdf[e]) + ")");
                    continue;
                }
                LT_CHECK_NEAR(o.pdf[e] / expected, 1.0, kFloatTol);
                LT_CHECK_NEAR(length(vec(&o.wi[3 * (size_t)e])), 1.0, 1e-6);
                // pdfDirect agrees with the sample bit for bit
                const PdfOut q = pdfDirect(k, P, Ns, {o.point[e]}, {o.wi[3 * (size_t)e], o.wi[3 * (size_t)e + 1], o.wi[3 * (size_t)e + 2]});
                LT_CHECK_BITS(q.pdf[0], o.pdf[e]);
                LT_CHECK_INT(q.measure[0], OR_LIGHT_MEASURE_SOLID_ANGLE);
                if (r >= 1e-3) { // the sample lies inside the cone, to float rounding of a point 1/r away
                    const V3 w = vec(&o.wi[3 * (size_t)e]);
                    const double angle = std::acos(std::fmin(1.0, w[2]));
                    LT_CHECK(angle <= std::asin(r) + 1e-6);
                }
            }
        }
        // the pdf overflows a float: NO_SAMPLE, and pdfDirect says the same
        {
            Params p;
            p.f("radius", 1.0f).point("center", 0.0f, 0.0f, 1e20f);
            Kind k("sphere", p);
            LT_CHECK(k.ok());
            if (k.ok()) {
                const std::vector<float> P = {0, 0, 0}, Ns = {0, 0, 1};
                const DirectOut o = sampleDirect(k, P, Ns, {0.3f, 0.6f});
                const int e = o.entry(0);
                LT_CHECK(e >= 0);
                if (e >= 0) {
                    LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
                    LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_NONE);
                    LT_CHECK_BITS(o.pdf[e], 0.0f);
                    for (int c = 0; c < 3; ++c)
                        LT_CHECK_BITS(o.contribution[3 * (size_t)e + c], 0.0f);
                }
                OrLightPoint lp;
                std::memset(&lp, 0, sizeof(lp));
                lp.P[2] = 1e20f;
                const PdfOut q = pdfDirect(k, P, Ns, {lp}, {0.0f, 0.0f, 1.0f});
                LT_CHECK_INT(q.measure[0], OR_LIGHT_MEASURE_NONE);
                LT_CHECK_BITS(q.pdf[0], 0.0f);
            }
        }
    }

    void spotCone() {
        constexpr double kCone = 2.0, kBeta = 2.5;
        const float kColor[3] = {0.9f, 0.5f, 0.2f};
        const float kIntensity = 2.5f;
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]);
        p.point("from", 0.0f, 0.0f, 0.0f).point("to", 0.0f, 0.0f, 1.0f).f("coneangle", (float)kCone).f("beamdistribution", (float)kBeta);
        Kind k("spot", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        const double delta = (double)(float)(5.0 * kPi / 180.0); // the default conedeltaangle
        const V3 from = {0, 0, 0}, axis = {0, 0, 1};
        // points at an angle from the axis: 0.4 and 1.2 (positive cosine), 1.7 and 1.9 (negative cosine, inside the cone), 2.2 (outside)
        const double angles[] = {0.0, 0.4, 1.2, 1.5, 1.7, 1.9, 1.99, 2.2};
        int negative = 0;
        for (double a : angles) {
            const V3 exact = 2.0 * V3{std::sin(a), 0.0, std::cos(a)};
            const float Pf[3] = {(float)exact[0], (float)exact[1], (float)exact[2]};
            const DirectOut o = sampleDirect(k, std::vector<float>(Pf, Pf + 3), {0, 0, 1}, {0.5f, 0.5f});
            const int e = o.entry(0);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            const V3 P = vec(Pf);
            const double cosangle = dot(P - from, axis) / length(P - from);
            if (!finite3(&o.contribution[3 * (size_t)e])) {
                lighttest::fail(__FILE__, __LINE__, "spot cone 2.0 beta 2.5, angle " + std::to_string(a) + ": a non-finite contribution");
                continue;
            }
            if (cosangle < std::cos(kCone)) {
                LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
                continue;
            }
            LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
            if (cosangle < 0.0) {
                ++negative;
                for (int c = 0; c < 3; ++c)
                    LT_CHECK_BITS(o.contribution[3 * (size_t)e + c], 0.0f); // falloff 0 where pow(negative, 2.5) is undefined
            }
            else {
                bool in;
                const double att = spotAttenuation(from, axis, kCone, delta, kBeta, P, &in);
                for (int c = 0; c < 3; ++c) {
                    const double want = (double)kIntensity * (double)kColor[c] * att;
                    LT_CHECK_NEAR(o.contribution[3 * (size_t)e + c], want, 4.0 * kFloatTol * std::fabs(want) + 1e-30);
                }
            }
        }
        LT_CHECK(negative >= 3);
        // emission: Le is finite for every direction and 0 inside the cone where the cosine is negative; evalEmission returns it bit for bit
        constexpr int kN = 4096;
        const EmissionOut em = sampleEmission(k, uniforms(0xF1A17E, kN, 4));
        int zeroed = 0;
        for (int i = 0; i < em.n; ++i) {
            const float *Le = &em.Le[3 * (size_t)i];
            if (!finite3(Le)) {
                lighttest::fail(__FILE__, __LINE__, "spot emission " + std::to_string(i) + ": a non-finite Le");
                continue;
            }
            const double c = vec(&em.direction[3 * (size_t)i])[2];
            if (c < 0.0 && c >= std::cos(kCone)) {
                ++zeroed;
                for (int ch = 0; ch < 3; ++ch)
                    LT_CHECK_BITS(Le[ch], 0.0f);
            }
        }
        LT_CHECK(zeroed > 100);
        const EmissionPdfOut re = reevaluate(k, em);
        for (int i = 0; i < em.n; ++i)
            for (int ch = 0; ch < 3; ++ch)
                LT_CHECK_BITS(re.Le[3 * (size_t)i + ch], em.Le[3 * (size_t)i + ch]);
    }

} // namespace

int main() {
    sphereCone();
    spotCone();
    return LT_RESULT("LightKind_Finite");
}
