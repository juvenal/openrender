/*
 * Spec 041, Phase 4 (T041), LightKind_{Point,Spot,Distant,Rect,Sphere,Environment}_EmittedPower (labels light_service, shading): emission queries of the six
 * analytic kinds, no renderer, nothing intersected (the host is nullptr). For each kind:
 *
 *   POWER         the estimator of its kind (light-service.md "Emission estimators"): mean over samples of Le w / (pdfPosition pdfDirection), w = |direction . N|
 *                 for the area kinds and 1 for the others, a DELTA density counted as 1 (the light is chosen alone: pdfSelect 1), against the closed form of
 *                 light-abi.md "Emission support" computed here: point 4 pi I; spot I 2 pi int_0^cone cos^beta smoothstep sin (Simpson, 20000 panels); distant
 *                 I pi R_w^2; rect pi I A (2 pi I A two-sided); sphere 4 pi^2 I R^2; environment 4 pi^2 I R_w^2, R_w = half the diagonal of the world bound
 *                 passed to prepare(). The point, distant, rect, sphere and environment estimators are mathematically constant (the density cancels the weight),
 *                 so their mean is held to the float rounding of three stored values (kSumTol); the spot's is a genuine Monte Carlo estimate: N = 16 batches
 *                 of 131072 samples, the bound within 2% of the value (McCap).
 *   DISTRIBUTION  a constant estimator proves nothing about WHERE samples fall, so a second estimator with a non-constant integrand h checks that the samples follow
 *                 the densities they report: E[h / pdf] = integral of h. Directions of the area kinds: h = (d . N)^2, 2 pi / 3 over the emitting hemisphere
 *                 (4 pi / 3 over the sphere for the two-sided rect); of point and environment: h = d_z^2, 4 pi / 3; positions on the world-bound disk (distant and
 *                 environment): h = |q|^2 / R_w^2, pi R_w^2 / 2. N = 16 batches of 16384 (8192 for the disk), cap 2% (1% for the disk), bounds printed.
 *   AGREEMENT     pdfEmission and evalEmission at each sample's own light point and direction return the sample's pdfs and Le bit for bit (light-abi.md rule 2);
 *                 the sample's measures, origin and direction are those of the kind's convention (the checks below).
 *
 * Conventions this test pins (light-abi.md, light-service.md, research R4): a DELTA component has measure DELTA and density exactly 0; point and spot emit from `from`
 * with pdfDirection 1/(4 pi) (uniform sphere) and Le = I c (point), I c falloff(direction) (spot; outside the cone Le is 0 and the status may be OK or NO_SAMPLE); distant
 * has a delta direction (the light travels along normalize(to - from)) and a position uniform on the disk perpendicular to it, of radius R_w, centred R_w against the
 * direction from the centre of the world bound, pdfPosition 1 / (pi R_w^2); rect and sphere sample the position uniformly by area and the direction by cosine about the
 * emitter's normal (one-sided: the hemisphere of its normal), pdfDirection |d . N| / pi, Le = I c; environment draws the direction uniformly on the sphere and the position
 * on the same disk, perpendicular to that direction. One entry per sample; the light point has P = origin.
 *
 * The world bound that is empty (+inf / -inf), holds a NaN or an infinity, is read as solarWorld() reads it (research R4): R_w = 0.5. Distant and environment are checked with
 * three such bounds: finite positive pdfs (pdfPosition = 1 / (pi 0.25)), finite origins, the power at R_w = 0.5.
 *
 * Red on the starting tree: builds, and fails by assertion (the kinds are stubs answering UNSUPPORTED).
 */
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    constexpr float kIntensity = 2.5f;
    constexpr float kColor[3] = {0.9f, 0.5f, 0.2f};
    double Ic(int ch) { return (double)kIntensity * (double)kColor[ch]; }

    const V3 kWorldMin = {-2, -1, 0}, kWorldMax = {4, 5, 6};
    V3 worldCentre() { return 0.5 * (kWorldMin + kWorldMax); }
    double worldRadius() { return 0.5 * length(kWorldMax - kWorldMin); } // R_w: half the diagonal of the world bound

    // ---- shared checks and estimators -------------------------------------------------------------------------------------------

    // a sample's index is i; ok(i) says the sample carries emission
    bool sampleOk(const EmissionOut &o, int i) { return o.status[(size_t)i] == OR_LIGHT_STATUS_OK; }

    // pdfEmission and evalEmission at the samples' own light points and directions return the samples' fields bit for bit
    void checkAgreement(const char *label, Kind &k, const EmissionOut &o) {
        const EmissionPdfOut r = reevaluate(k, o);
        int compared = 0;
        for (int i = 0; i < o.n; ++i) {
            if (!sampleOk(o, i))
                continue;
            ++compared;
            LT_CHECK_INT(r.pdfStatus[(size_t)i], OR_LIGHT_STATUS_OK);
            LT_CHECK_INT(r.evalStatus[(size_t)i], OR_LIGHT_STATUS_OK);
            LT_CHECK_BITS(r.pdfPosition[(size_t)i], o.pdfPosition[(size_t)i]);
            LT_CHECK_BITS(r.pdfDirection[(size_t)i], o.pdfDirection[(size_t)i]);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(r.Le[3 * (size_t)i + (size_t)c], o.Le[3 * (size_t)i + (size_t)c]);
        }
        LT_CHECK(compared > 0);
        std::printf("  %s: pdfEmission and evalEmission equal %d samples bit for bit\n", label, compared);
    }

    // the power estimator of one batch, one channel: the mean of Le w / (pdfPosition pdfDirection) over the batch (a DELTA density counts as 1;
    // a sample that is not OK adds 0)
    double powerBatch(const EmissionOut &o, int ch, const std::function<double(int)> &weight) {
        double sum = 0;
        for (int i = 0; i < o.n; ++i) {
            if (!sampleOk(o, i))
                continue;
            const double pp = o.positionMeasure[(size_t)i] == OR_LIGHT_MEASURE_DELTA ? 1.0 : (double)o.pdfPosition[(size_t)i];
            const double pd = o.directionMeasure[(size_t)i] == OR_LIGHT_MEASURE_DELTA ? 1.0 : (double)o.pdfDirection[(size_t)i];
            sum += (double)o.Le[3 * (size_t)i + (size_t)ch] * weight(i) / (pp * pd);
        }
        return sum / o.n;
    }

    // the mean of N batch means against a closed form that the estimator reproduces to float rounding (the density cancels the weight)
    void constantPower(const char *label, const std::vector<double> &batchMeans, double expected) {
        double mean = 0;
        for (double m : batchMeans)
            mean += m / (double)batchMeans.size();
        std::printf("  power %s: mean %.9g expected %.9g (constant estimator, held to %.2g relative)\n", label, mean, expected, kSumTol);
        LT_CHECK_NEAR(mean / expected, 1.0, kSumTol);
    }

    // direction, light point: the generic well-formedness of every OK sample
    void checkBasics(const EmissionOut &o, int i) {
        LT_CHECK(finite3(&o.origin[3 * (size_t)i]) && finite3(&o.direction[3 * (size_t)i]) && finite3(&o.Le[3 * (size_t)i]));
        LT_CHECK_NEAR(length(vec(&o.direction[3 * (size_t)i])), 1.0, 1e-6);
        LT_CHECK(std::isfinite(o.pdfPosition[(size_t)i]) && std::isfinite(o.pdfDirection[(size_t)i]));
        for (int c = 0; c < 3; ++c)
            LT_CHECK_BITS(o.point[(size_t)i].P[c], o.origin[3 * (size_t)i + (size_t)c]); // the light point is where the sample starts
    }

    // the position on the world-bound disk for a ray travelling along `travel`: q = origin - (centre - R_w travel), perpendicular to travel, |q| <= R_w
    V3 diskOffset(const V3 &origin, const V3 &travel) { return origin - (worldCentre() - worldRadius() * travel); }
    void checkOnDisk(const V3 &origin, const V3 &travel) {
        const V3 q = diskOffset(origin, travel);
        LT_CHECK_NEAR(dot(q, travel) / worldRadius(), 0.0, 1e-5);
        LT_CHECK(length(q) <= worldRadius() * (1.0 + 1e-5));
    }

    // 16 batches of `size` samples: the batch estimates of `value(batch, i)` over OK samples, against `expected`, with the cap
    void distribution(const char *label, Kind &k, uint64_t seedBase, int size, double expected, double capRelative, const std::function<double(const EmissionOut &, int)> &value) {
        std::vector<double> est(16);
        for (int b = 0; b < 16; ++b) {
            const EmissionOut o = sampleEmission(k, uniforms(seedBase + (uint64_t)b, size, 4));
            double sum = 0;
            for (int i = 0; i < o.n; ++i)
                if (sampleOk(o, i))
                    sum += value(o, i);
            est[(size_t)b] = sum / o.n;
        }
        McCap cap;
        cap.relative = capRelative;
        const std::string what = std::string(label) + " (N=16, batch=" + std::to_string(size) + ")";
        mcCheck(__FILE__, __LINE__, what.c_str(), 16, [&](int b) { return est[(size_t)b]; }, expected, cap);
    }

    // The batches of the constant power estimators, 8 x 8192 samples
    std::vector<double> powerBatches(Kind &k, uint64_t seedBase, int ch, const std::function<double(const EmissionOut &, int)> &weight, const char *label, bool check, const std::function<void(const EmissionOut &, int)> &perSample = nullptr) {
        std::vector<double> means;
        for (int b = 0; b < 8; ++b) {
            const EmissionOut o = sampleEmission(k, uniforms(seedBase + (uint64_t)b, 8192, 4));
            if (b == 0 && check) {
                for (int i = 0; i < o.n; ++i) {
                    LT_CHECK_INT(o.status[(size_t)i], OR_LIGHT_STATUS_OK);
                    if (perSample)
                        perSample(o, i);
                }
                checkAgreement(label, k, o);
            }
            means.push_back(powerBatch(o, ch, [&](int i) { return weight(o, i); }));
        }
        return means;
    }

    // ---- point and spot ---------------------------------------------------------------------------------------------------------

    Kind makePoint() {
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 0.5f, -0.25f, 0.1f);
        return Kind("point", p);
    }

    void pointSection() {
        Kind k = makePoint();
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        k.prepare(kWorldMin, kWorldMax);
        auto perSample = [](const EmissionOut &o, int i) {
            checkBasics(o, i);
            LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_DELTA);
            LT_CHECK_BITS(o.pdfPosition[(size_t)i], 0.0f);
            LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_SOLID_ANGLE);
            LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * 4.0 * kPi, 1.0, kFloatTol);
            LT_CHECK_BITS(o.origin[3 * (size_t)i + 0], 0.5f);
            LT_CHECK_BITS(o.origin[3 * (size_t)i + 1], -0.25f);
            LT_CHECK_BITS(o.origin[3 * (size_t)i + 2], 0.1f);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], kIntensity * kColor[c]);
        };
        for (int c = 0; c < 3; ++c) {
            const std::vector<double> means = powerBatches(k, 0xE41000, c, [](const EmissionOut &, int) { return 1.0; }, "point", c == 0, perSample);
            constantPower(("point ch" + std::to_string(c)).c_str(), means, 4.0 * kPi * Ic(c));
        }
        // the directions are uniform on the sphere: E[d_z^2 / pdf] = 4 pi / 3
        distribution("point E[d_z^2/pdf]", k, 0xE41100, 16384, 4.0 * kPi / 3.0, 0.02, [](const EmissionOut &o, int i) {
            const double dz = o.direction[3 * (size_t)i + 2];
            return dz * dz / (double)o.pdfDirection[(size_t)i];
        });
    }

    double spotFalloff(const V3 &axis, double cone, double delta, double beta, const V3 &d) {
        const double c = dot(axis, d);
        if (c < std::cos(cone))
            return 0.0;
        return std::pow(c, beta) * smoothstep(std::cos(cone), std::cos(cone - delta), c);
    }

    void spotSection() {
        const V3 from = {0.5, -0.25, 0.1}, to = {1.5, 0.75, 1.1};
        const double cone = (double)1.0472f, delta = (double)0.2618f, beta = 2.0;
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 0.5f, -0.25f, 0.1f).point("to", 1.5f, 0.75f, 1.1f);
        p.f("coneangle", 1.0472f).f("conedeltaangle", 0.2618f).f("beamdistribution", 2.0f);
        Kind k("spot", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        k.prepare(kWorldMin, kWorldMax);
        const V3 axis = normalize(to - from);

        // per sample (the first batch): the convention, and Le = I c falloff(direction) against the closed form (the intensity law: no 1 / r^2)
        {
            const EmissionOut o = sampleEmission(k, uniforms(0xE42000, 16384, 4));
            int inCone = 0, outCone = 0;
            for (int i = 0; i < o.n; ++i) {
                const V3 d = vec(&o.direction[3 * (size_t)i]);
                const double f = spotFalloff(axis, cone, delta, beta, d);
                if (o.status[(size_t)i] == OR_LIGHT_STATUS_OK) {
                    checkBasics(o, i);
                    LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_DELTA);
                    LT_CHECK_BITS(o.pdfPosition[(size_t)i], 0.0f);
                    LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_SOLID_ANGLE);
                    LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * 4.0 * kPi, 1.0, kFloatTol);
                    LT_CHECK_BITS(o.origin[3 * (size_t)i + 0], 0.5f);
                    for (int c = 0; c < 3; ++c) {
                        const double expected = Ic(c) * f;
                        LT_CHECK_NEAR(o.Le[3 * (size_t)i + (size_t)c], expected, 4.0 * kFloatTol * Ic(c) + 1e-30);
                    }
                    f > 0.0 ? ++inCone : ++outCone;
                }
                else {
                    // a sample outside the cone may be NO_SAMPLE (zero Le, no density); inside the cone it must be OK
                    LT_CHECK_INT(o.status[(size_t)i], OR_LIGHT_STATUS_NO_SAMPLE);
                    LT_CHECK(f <= 0.0);
                    for (int c = 0; c < 3; ++c)
                        LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], 0.0f);
                }
            }
            LT_CHECK(inCone > 1000);
            std::printf("  spot: %d of 16384 samples inside the cone, %d outside with status OK\n", inCone, outCone);
            checkAgreement("spot", k, o);
        }

        // the closed-form power: I c 2 pi int_0^cone cos^beta smoothstep(cos(cone), cos(cone - delta), cos) sin dtheta, Simpson with 20000 panels
        const int panels = 20000;
        double integral = 0;
        for (int j = 0; j <= panels; ++j) {
            const double th = cone * j / panels, f = std::pow(std::cos(th), beta) * smoothstep(std::cos(cone), std::cos(cone - delta), std::cos(th)) * std::sin(th);
            integral += (j == 0 || j == panels ? 1.0 : (j % 2 ? 4.0 : 2.0)) * f;
        }
        integral *= (cone / panels) / 3.0;
        const double power = 2.0 * kPi * integral;
        std::printf("  spot: closed-form power / (I c) = %.9g\n", power);
        std::vector<std::vector<double>> est(3, std::vector<double>(16));
        for (int b = 0; b < 16; ++b) {
            const EmissionOut o = sampleEmission(k, uniforms(0xE42100 + (uint64_t)b, 131072, 4));
            for (int c = 0; c < 3; ++c)
                est[(size_t)c][(size_t)b] = powerBatch(o, c, [](int) { return 1.0; });
        }
        McCap cap;
        cap.relative = 0.02;
        for (int c = 0; c < 3; ++c) {
            const std::string what = "spot power ch" + std::to_string(c) + " (N=16, batch=131072)";
            mcCheck(__FILE__, __LINE__, what.c_str(), 16, [&](int b) { return est[(size_t)c][(size_t)b]; }, power * Ic(c), cap);
        }
    }

    // The world bound that is empty (+infinity / -infinity) or holds a NaN or an infinity reads as solarWorld() reads it (research R4, light-abi.md): a diagonal of 1, so
    // R_w = 0.5; the pdfs are finite and positive and the origins finite. The centre of such a bound is not defined, so the geometry is checked without it.
    struct BadBound {
            const char *name;
            V3 lo, hi;
    };
    const double kInf = std::numeric_limits<double>::infinity(), kNan = std::numeric_limits<double>::quiet_NaN();
    const BadBound kBadBounds[] = {{"empty (+inf / -inf)", {kInf, kInf, kInf}, {-kInf, -kInf, -kInf}}, {"NaN", {kNan, 0, 0}, {1, 1, 1}}, {"infinite max", {0, 0, 0}, {kInf, 1, 1}}};

    // ---- distant ----------------------------------------------------------------------------------------------------------------

    void distantSection() {
        const V3 from = {1, 2, 3}, to = {4, 6, 3};
        const V3 travel = normalize(to - from);
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 1, 2, 3).point("to", 4, 6, 3);
        Kind k("distant", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        k.prepare(kWorldMin, kWorldMax);
        const double Rw = worldRadius();
        auto perSample = [&](const EmissionOut &o, int i) {
            checkBasics(o, i);
            LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_DELTA);
            LT_CHECK_BITS(o.pdfDirection[(size_t)i], 0.0f);
            LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_AREA);
            LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * kPi * Rw * Rw, 1.0, kFloatTol);
            for (int c = 0; c < 3; ++c) {
                LT_CHECK_NEAR(o.direction[3 * (size_t)i + (size_t)c], travel[(size_t)c], kFloatTol);
                LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], kIntensity * kColor[c]);
            }
            checkOnDisk(vec(&o.origin[3 * (size_t)i]), travel);
        };
        for (int c = 0; c < 3; ++c) {
            const std::vector<double> means = powerBatches(k, 0xE43000, c, [](const EmissionOut &, int) { return 1.0; }, "distant", c == 0, perSample);
            constantPower(("distant ch" + std::to_string(c)).c_str(), means, Ic(c) * kPi * Rw * Rw); // irradiance E = I c through the disk of radius R_w
        }
        for (const BadBound &bb : kBadBounds) {
            Kind kb("distant", p);
            LT_CHECK(kb.ok());
            if (!kb.ok())
                continue;
            kb.prepare(bb.lo, bb.hi);
            const double Rb = 0.5; // a diagonal of 1
            std::vector<double> means;
            std::vector<V3> origins;
            for (int b = 0; b < 8; ++b) {
                const EmissionOut o = sampleEmission(kb, uniforms(0xE43800 + (uint64_t)b, 8192, 4));
                for (int i = 0; i < o.n; ++i) {
                    LT_CHECK_INT(o.status[(size_t)i], OR_LIGHT_STATUS_OK);
                    LT_CHECK(finite3(&o.origin[3 * (size_t)i]) && std::isfinite(o.pdfPosition[(size_t)i]) && o.pdfPosition[(size_t)i] > 0.0f);
                    LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * kPi * Rb * Rb, 1.0, kFloatTol);
                    if (b == 0)
                        origins.push_back(vec(&o.origin[3 * (size_t)i]));
                }
                means.push_back(powerBatch(o, 0, [](int) { return 1.0; }));
            }
            constantPower((std::string("distant bound ") + bb.name).c_str(), means, Ic(0) * kPi * Rb * Rb);
            // the origins lie in one plane perpendicular to the direction, inside a disk of radius R_w = 0.5 that they fill
            double minAlong = 1e30, maxAlong = -1e30, maxSpread = 0;
            for (const V3 &q : origins) {
                minAlong = std::fmin(minAlong, dot(q, travel));
                maxAlong = std::fmax(maxAlong, dot(q, travel));
                const V3 d = q - origins[0];
                maxSpread = std::fmax(maxSpread, length(d - dot(d, travel) * travel));
            }
            LT_CHECK(maxAlong - minAlong <= 1e-5 * Rb);
            LT_CHECK(maxSpread <= 2.0 * Rb * (1.0 + 1e-5) && maxSpread >= 0.9 * Rb); // inside a disk of diameter 1, and filling it
        }
        // the positions are uniform on the disk: E[(|q|^2 / R_w^2) / pdfPosition] = pi R_w^2 / 2
        distribution("distant E[|q|^2/R_w^2 / pdf]", k, 0xE43100, 8192, kPi * Rw * Rw / 2.0, 0.01, [&](const EmissionOut &o, int i) {
            const V3 q = diskOffset(vec(&o.origin[3 * (size_t)i]), travel);
            return dot(q, q) / (Rw * Rw) / (double)o.pdfPosition[(size_t)i];
        });
    }

    // ---- rect and sphere --------------------------------------------------------------------------------------------------------

    void rectSection() {
        const V3 P0 = {-1, -1, 2}, e1 = {2, 0, 0}, e2 = {0, 2, 0};
        const V3 n = normalize(cross(e1, e2));
        const double area = length(cross(e1, e2));
        for (int twoSided = 0; twoSided < 2; ++twoSided) {
            Params p;
            p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("P0", -1, -1, 2).vector("edge1", 2, 0, 0).vector("edge2", 0, 2, 0);
            p.f("twosided", (float)twoSided);
            Kind k("rect", p);
            LT_CHECK(k.ok());
            if (!k.ok())
                continue;
            k.prepare(kWorldMin, kWorldMax);
            auto weight = [&](const EmissionOut &o, int i) { return std::fabs(dot(vec(&o.direction[3 * (size_t)i]), n)); };
            auto perSample = [&](const EmissionOut &o, int i) {
                checkBasics(o, i);
                LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_AREA);
                LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * area, 1.0, kFloatTol);
                LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_SOLID_ANGLE);
                const V3 q = vec(&o.origin[3 * (size_t)i]) - P0;
                LT_CHECK(dot(q, e1) >= -1e-5 * 4 && dot(q, e1) <= 4.0 * (1 + 1e-5) && dot(q, e2) >= -1e-5 * 4 && dot(q, e2) <= 4.0 * (1 + 1e-5)); // on the rectangle
                LT_CHECK_NEAR(dot(q, n), 0.0, 1e-5);
                const double side = dot(vec(&o.direction[3 * (size_t)i]), n);
                if (!twoSided) {
                    LT_CHECK(side >= -1e-6);                                                            // one-sided: the hemisphere of the normal
                    LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * kPi, std::fabs(side), 4.0 * FLT_EPSILON); // cosine density |d . N| / pi
                }
                else {
                    LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * 2.0 * kPi, std::fabs(side), 4.0 * FLT_EPSILON); // two-sided: |d . N| / (2 pi), either side with probability 1/2
                }
                for (int c = 0; c < 3; ++c)
                    LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], kIntensity * kColor[c]);
            };
            const std::string label = twoSided ? "rect two-sided" : "rect";
            const double powerPerIc = (twoSided ? 2.0 : 1.0) * kPi * area; // pi I A one-sided, 2 pi I A two-sided
            for (int c = 0; c < 3; ++c) {
                const std::vector<double> means = powerBatches(k, 0xE44000 + (uint64_t)twoSided * 0x100, c, weight, label.c_str(), c == 0, perSample);
                constantPower((label + " ch" + std::to_string(c)).c_str(), means, Ic(c) * powerPerIc);
            }
            // the directions follow the densities they report: E[(d . N)^2 / pdf] = 2 pi / 3 over the hemisphere, 4 pi / 3 over the sphere
            distribution((label + " E[(d.N)^2/pdf]").c_str(), k, 0xE44200 + (uint64_t)twoSided * 0x100, 16384, (twoSided ? 4.0 : 2.0) * kPi / 3.0, 0.02, [&](const EmissionOut &o, int i) {
                const double c = dot(vec(&o.direction[3 * (size_t)i]), n);
                return c * c / (double)o.pdfDirection[(size_t)i];
            });
            // the positions are uniform: E[s / pdf] with s the first parameter of the rectangle is A / 2
            distribution((label + " E[s/pdf]").c_str(), k, 0xE44400 + (uint64_t)twoSided * 0x100, 16384, area / 2.0, 0.02, [&](const EmissionOut &o, int i) {
                const double s = dot(vec(&o.origin[3 * (size_t)i]) - P0, e1) / dot(e1, e1);
                return s / (double)o.pdfPosition[(size_t)i];
            });
        }
    }

    void sphereSection() {
        const V3 C = {0.5, -1.0, 2.0};
        const double R = 1.5, area = 4.0 * kPi * R * R;
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("center", 0.5f, -1.0f, 2.0f).f("radius", (float)R);
        Kind k("sphere", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        k.prepare(kWorldMin, kWorldMax);
        auto normalAt = [&](const EmissionOut &o, int i) { return normalize(vec(&o.origin[3 * (size_t)i]) - C); };
        auto weight = [&](const EmissionOut &o, int i) { return std::fabs(dot(vec(&o.direction[3 * (size_t)i]), normalAt(o, i))); };
        auto perSample = [&](const EmissionOut &o, int i) {
            checkBasics(o, i);
            LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_AREA);
            LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * area, 1.0, kFloatTol);
            LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_SOLID_ANGLE);
            LT_CHECK_NEAR(length(vec(&o.origin[3 * (size_t)i]) - C) / R, 1.0, 1e-5);
            const double side = dot(vec(&o.direction[3 * (size_t)i]), normalAt(o, i));
            LT_CHECK(side >= -1e-6); // outward only
            LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * kPi, side, 4.0 * FLT_EPSILON);
            LT_CHECK_NEAR(length(vec(o.point[(size_t)i].N) - normalAt(o, i)), 0.0, 1e-5);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], kIntensity * kColor[c]);
        };
        for (int c = 0; c < 3; ++c) {
            const std::vector<double> means = powerBatches(k, 0xE45000, c, weight, "sphere", c == 0, perSample);
            constantPower(("sphere ch" + std::to_string(c)).c_str(), means, Ic(c) * 4.0 * kPi * kPi * R * R);
        }
        distribution("sphere E[(d.N)^2/pdf]", k, 0xE45200, 16384, 2.0 * kPi / 3.0, 0.02, [&](const EmissionOut &o, int i) {
            const double c = dot(vec(&o.direction[3 * (size_t)i]), normalAt(o, i));
            return c * c / (double)o.pdfDirection[(size_t)i];
        });
        // the positions are uniform by area: E[((origin - C)_z / R)^2 / pdf] = A / 3
        distribution("sphere E[z^2/pdf]", k, 0xE45400, 16384, area / 3.0, 0.02, [&](const EmissionOut &o, int i) {
            const double z = normalAt(o, i)[2];
            return z * z / (double)o.pdfPosition[(size_t)i];
        });
    }

    // ---- environment ------------------------------------------------------------------------------------------------------------

    void environmentSection() {
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]);
        Kind k("environment", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        k.prepare(kWorldMin, kWorldMax);
        const double Rw = worldRadius();
        auto perSample = [&](const EmissionOut &o, int i) {
            checkBasics(o, i);
            LT_CHECK_INT(o.positionMeasure[(size_t)i], OR_LIGHT_MEASURE_AREA);
            LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * kPi * Rw * Rw, 1.0, kFloatTol);
            LT_CHECK_INT(o.directionMeasure[(size_t)i], OR_LIGHT_MEASURE_SOLID_ANGLE);
            LT_CHECK_NEAR(o.pdfDirection[(size_t)i] * 4.0 * kPi, 1.0, kFloatTol);
            checkOnDisk(vec(&o.origin[3 * (size_t)i]), vec(&o.direction[3 * (size_t)i]));
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(o.Le[3 * (size_t)i + (size_t)c], kIntensity * kColor[c]);
        };
        for (int c = 0; c < 3; ++c) {
            const std::vector<double> means = powerBatches(k, 0xE46000, c, [](const EmissionOut &, int) { return 1.0; }, "environment", c == 0, perSample);
            constantPower(("environment ch" + std::to_string(c)).c_str(), means, Ic(c) * 4.0 * kPi * kPi * Rw * Rw);
        }
        for (const BadBound &bb : kBadBounds) {
            Kind kb("environment", p);
            LT_CHECK(kb.ok());
            if (!kb.ok())
                continue;
            kb.prepare(bb.lo, bb.hi);
            const double Rb = 0.5; // a diagonal of 1
            std::vector<double> means;
            for (int b = 0; b < 8; ++b) {
                const EmissionOut o = sampleEmission(kb, uniforms(0xE46800 + (uint64_t)b, 8192, 4));
                for (int i = 0; i < o.n; ++i) {
                    LT_CHECK_INT(o.status[(size_t)i], OR_LIGHT_STATUS_OK);
                    LT_CHECK(finite3(&o.origin[3 * (size_t)i]) && std::isfinite(o.pdfPosition[(size_t)i]) && o.pdfPosition[(size_t)i] > 0.0f);
                    LT_CHECK(std::isfinite(o.pdfDirection[(size_t)i]) && o.pdfDirection[(size_t)i] > 0.0f);
                    LT_CHECK_NEAR(o.pdfPosition[(size_t)i] * kPi * Rb * Rb, 1.0, kFloatTol);
                }
                means.push_back(powerBatch(o, 0, [](int) { return 1.0; }));
            }
            constantPower((std::string("environment bound ") + bb.name).c_str(), means, Ic(0) * 4.0 * kPi * kPi * Rb * Rb);
        }
        distribution("environment E[d_z^2/pdf]", k, 0xE46100, 16384, 4.0 * kPi / 3.0, 0.02, [](const EmissionOut &o, int i) {
            const double dz = o.direction[3 * (size_t)i + 2];
            return dz * dz / (double)o.pdfDirection[(size_t)i];
        });
        distribution("environment E[|q|^2/R_w^2 / pdf]", k, 0xE46200, 8192, kPi * Rw * Rw / 2.0, 0.01, [&](const EmissionOut &o, int i) {
            const V3 q = diskOffset(vec(&o.origin[3 * (size_t)i]), vec(&o.direction[3 * (size_t)i]));
            return dot(q, q) / (Rw * Rw) / (double)o.pdfPosition[(size_t)i];
        });
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "Point")
        pointSection();
    else if (which == "Spot")
        spotSection();
    else if (which == "Distant")
        distantSection();
    else if (which == "Rect")
        rectSection();
    else if (which == "Sphere")
        sphereSection();
    else if (which == "Environment")
        environmentSection();
    else {
        std::printf("usage: test_kind_emission_power <Point|Spot|Distant|Rect|Sphere|Environment>\n");
        return 2;
    }
    return LT_RESULT(("LightKind_" + which + "_EmittedPower").c_str());
}
