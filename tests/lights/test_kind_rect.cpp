/*
 * Spec 041, Phase 4 (T037), LightKind_Rect_* (labels light_service, shading): the `rect` kind of contracts/light-abi.md, direct queries only, no renderer.
 * One program, one section per process:
 *
 *   Irradiance     Monte Carlo irradiance (the mean of Li cos / pdf, a receiver cosine applied by the test) equals the closed form of Lambert / Arvo
 *                  (kindTestSupport.h), for a point in front on the axis (the corner formula, the polygon formula as a cross-check) and for a point beside
 *                  with a tilted receiver. N = 16 batches of 4096 samples; the bound 5 sigma / sqrt(N) must also be within 1% of the value (McCap).
 *   PdfIntegral    the density integrates to 1 over the directions that hit the rectangle: a jittered stratified quadrature of 256 x 512 cells, N = 16
 *                  seeds, cap 1%, the light point of each direction found by the test's own ray-rectangle intersection; the density is also 1/Omega with
 *                  Omega the solid angle from Van Oosterom and Strakosh, to float rounding.
 *   PdfAgreement   pdfDirect at the sample's own point and direction returns the sample's pdf and measure bit for bit (light-abi.md rule 2), for the
 *                  rectangle and for the parallelogram.
 *   Behind         from behind a one-sided rect: NO_SAMPLE, measure NONE, pdf 0, zero contribution, nothing non-finite; pdfDirect answers 0 / NONE; a
 *                  two-sided rect lights the same point (irradiance against the closed form).
 *   Degenerate     zero area (a zero edge, two parallel edges): the light is created and every sample is NO_SAMPLE with zero contribution.
 *   Parallelogram  a skewed parallelogram uses the documented area-sampling fallback, pdf = r^2 / (A |cos thetaL|), recomputed here from the sample's own point;
 *                  its irradiance and density integral are checked as the rectangle's are.
 *
 * Conventions this test pins (light-abi.md, light-service.md): the host is nullptr (an analytic kind needs none); an analytic kind writes one entry per point
 * (count 1) and an entry for a NO_SAMPLE has measure NONE, pdf 0 and a zero contribution; a sample has class AREA, measure SOLID_ANGLE, no flags, opacity (1, 1, 1),
 * contribution = intensity x lightcolor, and a light point with P on the rectangle and N its normal; Le is (2, 1, 0.5).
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

    constexpr float kLe[3] = {2.0f, 1.0f, 0.5f}; // intensity 2, lightcolor (1, 0.5, 0.25): exact in float

    struct Rect {
            V3 P0, e1, e2, n;
            double area;
            std::vector<V3> verts;
    };

    Rect makeRect(const V3 &P0, const V3 &e1, const V3 &e2) {
        Rect r;
        r.P0 = P0;
        r.e1 = e1;
        r.e2 = e2;
        const V3 c = cross(e1, e2);
        r.area = length(c);
        r.n = r.area > 0 ? normalize(c) : V3{0, 0, 0};
        r.verts = {P0, P0 + e1, P0 + e1 + e2, P0 + e2};
        return r;
    }

    std::unique_ptr<Kind> makeKind(const Rect &r, float twosided = 0.0f) {
        Params p;
        p.f("intensity", 2.0f).color("lightcolor", 1.0f, 0.5f, 0.25f);
        p.point("P0", (float)r.P0[0], (float)r.P0[1], (float)r.P0[2]).vector("edge1", (float)r.e1[0], (float)r.e1[1], (float)r.e1[2]);
        p.vector("edge2", (float)r.e2[0], (float)r.e2[1], (float)r.e2[2]).f("twosided", twosided);
        return std::make_unique<Kind>("rect", p);
    }

    // the rectangle of the scenes: 2 x 2, centred on the axis at z = 2, emitting toward +z
    const Rect kRect = makeRect({-1, -1, 2}, {2, 0, 0}, {0, 2, 0});
    // a skewed parallelogram in the same plane
    const Rect kPara = makeRect({-1, -1, 2}, {2, 0, 0}, {1, 2, 0});

    struct Scene {
            const char *name;
            V3 P, Ns;
    };
    // in front on the axis, receiver parallel; beside and well off the axis, receiver facing the centre (the polygon stays above its horizon)
    Scene frontScene() { return {"front", {0, 0, 4}, {0, 0, -1}}; }
    Scene besideScene() { return {"beside", {3, 0, 3}, normalize(V3{0, 0, 2} - V3{3, 0, 3})}; }
    Scene paraScene() { return {"parallelogram", {0.5, 0.3, 4}, {0, 0, -1}}; }

    // The closed form E / Le of a scene, from the polygon formula (and, on the axis, from the corner formula as a check of the test's own formulas)
    double closedForm(const Rect &r, const Scene &s) {
        const double polygon = lambertPolygonIrradiance(r.verts, s.P, s.Ns);
        if (std::strcmp(s.name, "front") == 0) {
            const double corners = 4.0 * cornerRectIrradiance(1.0, 1.0, 2.0);
            LT_CHECK_NEAR(polygon, corners, 1e-12);
        }
        return polygon;
    }

    // what every sample of an in-front point must look like, whatever its position: one entry, OK, AREA / SOLID_ANGLE, Le, a light point on the rectangle
    void checkSample(const Rect &r, const Scene &s, const DirectOut &o, int i) {
        const int e = o.entry(i);
        LT_CHECK(e >= 0);
        if (e < 0)
            return;
        LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
        LT_CHECK_INT(o.lightClass[e], OR_LIGHT_AREA);
        LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_SOLID_ANGLE);
        LT_CHECK_INT(o.flags[e], 0);
        for (int k = 0; k < 3; ++k) {
            LT_CHECK_BITS(o.contribution[3 * (size_t)e + k], kLe[k]);
            LT_CHECK_BITS(o.opacity[3 * (size_t)e + k], 1.0f);
        }
        LT_CHECK(std::isfinite(o.pdf[e]) && o.pdf[e] > 0.0f);
        const V3 q = vec(o.point[e]);
        const V3 X = q - r.P0;
        const double sCoord = dot(cross(X, r.e2), cross(r.e1, r.e2)) / dot(cross(r.e1, r.e2), cross(r.e1, r.e2));
        const double tCoord = dot(cross(r.e1, X), cross(r.e1, r.e2)) / dot(cross(r.e1, r.e2), cross(r.e1, r.e2));
        LT_CHECK(sCoord >= -1e-5 && sCoord <= 1.0 + 1e-5 && tCoord >= -1e-5 && tCoord <= 1.0 + 1e-5); // the light point is on the rectangle
        LT_CHECK_NEAR(dot(q - r.P0, r.n), 0.0, 1e-5);
        const V3 toLight = q - s.P;
        LT_CHECK_NEAR(length(o.wiOf(e) - normalize(toLight)), 0.0, 1e-5);
        LT_CHECK_NEAR(o.distance[e] / length(toLight), 1.0, 1e-5);
        LT_CHECK_NEAR(length(vec(o.point[e].N) - r.n), 0.0, 1e-6);
    }

    // The mean of Li cos / pdf of a batch of n samples at the scene's point, per channel; samples that are not OK add 0 (and the first batch checks they are)
    void irradianceBatch(Kind &k, const Rect &r, const Scene &s, uint64_t seed, int n, bool check, double out[3]) {
        const DirectOut o = sampleDirect(k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(seed, n, 2));
        out[0] = out[1] = out[2] = 0;
        for (int i = 0; i < n; ++i) {
            if (check)
                checkSample(r, s, o, i);
            const int e = o.entry(i);
            if (e < 0 || o.status[e] != OR_LIGHT_STATUS_OK || !(o.pdf[e] > 0.0f))
                continue;
            const double w = std::fmax(0.0, dot(o.wiOf(e), s.Ns));
            for (int c = 0; c < 3; ++c)
                out[c] += (double)o.contribution[3 * (size_t)e + c] * w / (double)o.pdf[e];
        }
        for (int c = 0; c < 3; ++c)
            out[c] /= n;
    }

    // N = 16 batches of 4096 samples, each channel against Le * closedForm, the bound within 1% of the value
    void irradianceCheck(const char *label, Kind &k, const Rect &r, const Scene &s, uint64_t seedBase) {
        constexpr int kBatches = 16, kBatchSize = 4096;
        const double expectedPerLe = closedForm(r, s);
        std::vector<std::array<double, 3>> est(kBatches);
        for (int b = 0; b < kBatches; ++b)
            irradianceBatch(k, r, s, seedBase + (uint64_t)b, kBatchSize, b == 0, est[(size_t)b].data());
        McCap cap;
        cap.relative = 0.01;
        for (int c = 0; c < 3; ++c) {
            const std::string what = std::string(label) + " ch" + std::to_string(c) + " (N=16, batch=4096)";
            mcCheck(__FILE__, __LINE__, what.c_str(), kBatches, [&](int b) { return est[(size_t)b][(size_t)c]; }, expectedPerLe * kLe[c], cap);
        }
    }

    // The point where the ray P + t d meets the parallelogram, or false
    bool rayHit(const Rect &r, const V3 &P, const V3 &d, V3 *hit) {
        const double denom = dot(r.n, d);
        if (std::fabs(denom) < 1e-12)
            return false;
        const double t = dot(r.n, r.P0 - P) / denom;
        if (t <= 0)
            return false;
        const V3 X = P + t * d;
        const V3 c = cross(r.e1, r.e2);
        const double nn = dot(c, c);
        const V3 rel = X - r.P0;
        const double s = dot(cross(rel, r.e2), c) / nn, u = dot(cross(r.e1, rel), c) / nn;
        if (s < 0 || s > 1 || u < 0 || u > 1)
            return false;
        *hit = X;
        return true;
    }

    // The integral over the sphere of directions of the density, 16 jittered quadratures of 256 x 512 strata, against 1 with the bound within 1%
    void densityIntegral(const char *label, Kind &k, const Rect &r, const Scene &s, uint64_t seedBase) {
        const std::vector<float> P = repeat3(s.P, 1), Ns = repeat3(s.Ns, 1);
        auto integrand = [&](const double *d) {
            V3 hit;
            const V3 dir = {d[0], d[1], d[2]};
            if (!rayHit(r, s.P, dir, &hit))
                return 0.0;
            OrLightPoint lp;
            std::memset(&lp, 0, sizeof(lp));
            for (int c = 0; c < 3; ++c) {
                lp.P[c] = (float)hit[c];
                lp.N[c] = (float)r.n[c];
            }
            const std::vector<float> wi = {(float)d[0], (float)d[1], (float)d[2]};
            const PdfOut o = pdfDirect(k, P, Ns, {lp}, wi);
            return o.measure[0] == OR_LIGHT_MEASURE_SOLID_ANGLE ? (double)o.pdf[0] : 0.0;
        };
        McCap cap;
        cap.relative = 0.01;
        const std::string what = std::string(label) + " integral of pdf (N=16 seeds, 256x512 strata)";
        mcCheck(__FILE__, __LINE__, what.c_str(), 16, [&](int b) { return integrateSphere(integrand, 256, 512, 1.0, (uint32_t)(seedBase + (uint64_t)b)); }, 1.0, cap);
    }

    // pdfDirect at the sample's own point and direction equals the sample's density and measure, bit for bit (light-abi.md rule 2)
    size_t agreement(const char *label, Kind &k, const Scene &s, uint64_t seed, int n) {
        const DirectOut o = sampleDirect(k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(seed, n, 2));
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
        LT_CHECK_INT(entries.size(), n); // every sample of an in-front point is OK
        const PdfOut p = pdfDirect(k, P, Ns, points, wi);
        size_t compared = 0;
        for (size_t j = 0; j < entries.size(); ++j) {
            LT_CHECK_BITS(p.pdf[j], o.pdf[entries[j]]);
            LT_CHECK_INT(p.measure[j], o.measure[entries[j]]);
            ++compared;
        }
        std::printf("  %s: %zu samples, pdfDirect == sampleDirect bit for bit\n", label, compared);
        return compared;
    }

    void irradiance() {
        auto k = makeKind(kRect);
        LT_CHECK(k->ok());
        if (!k->ok())
            return;
        irradianceCheck("rect front", *k, kRect, frontScene(), 0x4C1000);
        irradianceCheck("rect beside", *k, kRect, besideScene(), 0x4C1100);
    }

    void pdfIntegral() {
        auto k = makeKind(kRect);
        LT_CHECK(k->ok());
        if (!k->ok())
            return;
        for (const Scene &s : {frontScene(), besideScene()}) {
            densityIntegral((std::string("rect ") + s.name).c_str(), *k, kRect, s, 0x4C2000 + (s.name[0] == 'f' ? 0 : 100));
            // the density is 1 / Omega, Omega from the Van Oosterom and Strakosh triangle formula
            const double omega = parallelogramSolidAngle(s.P, kRect.P0, kRect.e1, kRect.e2);
            const DirectOut o = sampleDirect(*k, repeat3(s.P, 64), repeat3(s.Ns, 64), uniforms(0x4C2900, 64, 2));
            for (int i = 0; i < 64; ++i) {
                const int e = o.entry(i);
                LT_CHECK(e >= 0 && o.pdf[e] > 0.0f);
                if (e >= 0)
                    LT_CHECK_NEAR(o.pdf[e] * omega, 1.0, kFloatTol);
            }
            std::printf("  rect %s: Omega = %.9g sr, pdf = 1/Omega to %.2g\n", s.name, omega, kFloatTol);
        }
    }

    void pdfAgreement() {
        auto k = makeKind(kRect);
        auto kp = makeKind(kPara);
        LT_CHECK(k->ok() && kp->ok());
        if (!k->ok() || !kp->ok())
            return;
        LT_CHECK(agreement("rect front", *k, frontScene(), 0x4C3000, 2048) == 2048);
        LT_CHECK(agreement("rect beside", *k, besideScene(), 0x4C3100, 2048) == 2048);
        LT_CHECK(agreement("parallelogram", *kp, paraScene(), 0x4C3200, 2048) == 2048);
    }

    void behind() {
        auto k = makeKind(kRect);
        LT_CHECK(k->ok());
        if (!k->ok())
            return;
        const V3 P = {0.3, -0.2, 0.5}, Ns = {0, 0, 1}; // behind a rectangle that emits toward +z
        constexpr int n = 256;
        const DirectOut o = sampleDirect(*k, repeat3(P, n), repeat3(Ns, n), uniforms(0x4C4000, n, 2));
        for (int i = 0; i < n; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
            LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_NONE);
            LT_CHECK_BITS(o.pdf[e], 0.0f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(o.contribution[3 * (size_t)e + c], 0.0f); // a NO_SAMPLE has a zero contribution
            LT_CHECK(finite3(&o.wi[3 * (size_t)e]) && std::isfinite(o.distance[e]) && std::isfinite(o.pdf[e]));
        }
        // the density behind is 0 / NONE too, for a point of the rectangle
        OrLightPoint lp;
        std::memset(&lp, 0, sizeof(lp));
        lp.P[2] = 2.0f;
        lp.N[2] = 1.0f;
        const V3 wi = normalize(V3{0, 0, 2} - P);
        const PdfOut p = pdfDirect(*k, repeat3(P, 1), repeat3(Ns, 1), {lp}, {(float)wi[0], (float)wi[1], (float)wi[2]});
        LT_CHECK_BITS(p.pdf[0], 0.0f);
        LT_CHECK_INT(p.measure[0], OR_LIGHT_MEASURE_NONE);

        // a two-sided rectangle lights the same point: irradiance against the closed form (receiver facing the rectangle)
        auto two = makeKind(kRect, 1.0f);
        LT_CHECK(two->ok());
        if (!two->ok())
            return;
        const Scene s = {"behind two-sided", {0, 0, 0}, {0, 0, 1}};
        const double expectedPerLe = lambertPolygonIrradiance(kRect.verts, s.P, s.Ns);
        std::vector<std::array<double, 3>> est(16);
        for (int b = 0; b < 16; ++b)
            irradianceBatch(*two, kRect, s, 0x4C4100 + (uint64_t)b, 4096, false, est[(size_t)b].data());
        McCap cap;
        cap.relative = 0.01;
        mcCheck(__FILE__, __LINE__, "rect two-sided from behind ch0 (N=16, batch=4096)", 16, [&](int b) { return est[(size_t)b][0]; }, expectedPerLe * kLe[0], cap);
        const DirectOut ot = sampleDirect(*two, repeat3(s.P, 16), repeat3(s.Ns, 16), uniforms(0x4C4200, 16, 2));
        for (int i = 0; i < 16; ++i) {
            const int e = ot.entry(i);
            LT_CHECK(e >= 0 && ot.status[e] == OR_LIGHT_STATUS_OK && ot.pdf[e] > 0.0f);
        }
    }

    void degenerate() {
        const Rect zeroEdge = makeRect({-1, -1, 2}, {2, 0, 0}, {0, 0, 0});
        const Rect parallel = makeRect({-1, -1, 2}, {2, 0, 0}, {1, 0, 0});
        const Rect noEdge = makeRect({-1, -1, 2}, {0, 0, 0}, {0, 2, 0});
        const Scene s = frontScene();
        for (const Rect *r : {&zeroEdge, &parallel, &noEdge}) {
            auto k = makeKind(*r);
            LT_CHECK(k->ok()); // a zero-area light is created: it answers NO_SAMPLE, it does not refuse
            if (!k->ok())
                continue;
            constexpr int n = 64;
            const DirectOut o = sampleDirect(*k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(0x4C5000, n, 2));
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
    }

    void parallelogram() {
        auto k = makeKind(kPara);
        LT_CHECK(k->ok());
        if (!k->ok())
            return;
        const Scene s = paraScene();
        irradianceCheck("parallelogram", *k, kPara, s, 0x4C6000);
        // the documented fallback: pdf = r^2 / (A |cos thetaL|), from the sample's own point (kSumTol: a distance, a cosine and a division, from stored floats)
        constexpr int n = 512;
        const DirectOut o = sampleDirect(*k, repeat3(s.P, n), repeat3(s.Ns, n), uniforms(0x4C6100, n, 2));
        for (int i = 0; i < n; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0 && o.status[e] == OR_LIGHT_STATUS_OK);
            if (e < 0)
                continue;
            const V3 toLight = vec(o.point[e]) - s.P;
            const double r2 = dot(toLight, toLight), cosL = std::fabs(dot(normalize(toLight), kPara.n));
            const double expected = r2 / (kPara.area * cosL);
            LT_CHECK_NEAR(o.pdf[e] / expected, 1.0, kSumTol);
        }
        densityIntegral("parallelogram", *k, kPara, s, 0x4C6200);
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "Irradiance")
        irradiance();
    else if (which == "PdfIntegral")
        pdfIntegral();
    else if (which == "PdfAgreement")
        pdfAgreement();
    else if (which == "Behind")
        behind();
    else if (which == "Degenerate")
        degenerate();
    else if (which == "Parallelogram")
        parallelogram();
    else {
        std::printf("usage: test_kind_rect <Irradiance|PdfIntegral|PdfAgreement|Behind|Degenerate|Parallelogram>\n");
        return 2;
    }
    return LT_RESULT(("LightKind_Rect_" + which).c_str());
}
