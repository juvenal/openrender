/*
 * Spec 041, Phase 4 (T040), LightKind_{Point,Spot,Distant}_ClosedForm (labels light_service, shading): the three delta kinds against the RISpec 3.2 standard light
 * shaders (Appendix A: pointlight, spotlight, distantlight; the shipped pointlight, spotlight and distantlight shaders are the same text), written here in double (kindTestSupport.h). No Monte
 * Carlo: a delta light has no random draw, so every comparison is a closed form to float rounding (kFloatTol: 4 FLT_EPSILON for point and distant, a few float
 * operations; kSpotTol: 16 FLT_EPSILON for the spot, which also takes a power, a cosine and a smoothstep). One program, one section per process:
 *
 *   Point    Li = I c / r^2, wi toward the light, distance r, at four reference points (the receiver's normal is not used: the cosine is the receiver's);
 *            the defaults (I 1, c (1, 1, 1), from the origin) hold with no parameter.
 *   Spot     Li = I c cos^beta smoothstep(cos(cone), cos(cone - delta), cos) / r^2 inside the cone, for default parameters (30 and 5 degrees in radians, beta 2) and
 *            for others, on and off the axis; outside the cone the sample is NO_SAMPLE with a zero contribution, measure NONE, pdf 0, nothing non-finite.
 *   Distant  Li = I c, wi = normalize(from - to), distance +infinity, class DELTA_DIRECTION, the same at every reference point.
 *
 * Every delta sample has status OK (inside), measure DELTA, flags exactly OR_LIGHT_FLAG_DELTA, pdf exactly 0, opacity (1, 1, 1) and class DELTA_POSITION (point, spot)
 * or DELTA_DIRECTION (distant); a spot's and a point's light point has P = from. Angles are in radians, as in the shipped shader.
 *
 * Red on the starting tree: builds, and fails by assertion (the kinds are stubs answering UNSUPPORTED).
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    constexpr double kSpotTol = 4.0 * kFloatTol; // 16 FLT_EPSILON

    const float kColor[3] = {0.9f, 0.5f, 0.2f};
    constexpr float kIntensity = 2.5f;

    // a float result against a double closed form, relative to the closed form
    void checkRel(const char *what, double got, double expected, double tol) {
        if (std::fabs(got - expected) <= tol * std::fabs(expected) + 1e-30)
            return;
        char numbers[160];
        std::snprintf(numbers, sizeof(numbers), "%.9g != %.9g (relative tolerance %.3g)", got, expected, tol);
        lighttest::fail(__FILE__, __LINE__, std::string(what) + ": " + numbers);
    }

    // the checks every delta sample passes
    void checkDeltaFields(const DirectOut &o, int e, int expectedClass) {
        LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_OK);
        LT_CHECK_INT(o.lightClass[e], expectedClass);
        LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_DELTA);
        LT_CHECK_INT(o.flags[e], OR_LIGHT_FLAG_DELTA);
        LT_CHECK_BITS(o.pdf[e], 0.0f); // a delta light has no density: exactly 0, never divided by
        for (int k = 0; k < 3; ++k)
            LT_CHECK_BITS(o.opacity[3 * (size_t)e + k], 1.0f);
    }

    // a NO_SAMPLE: zero contribution, measure NONE, pdf 0, nothing non-finite
    void checkNoSample(const DirectOut &o, int e) {
        LT_CHECK_INT(o.status[e], OR_LIGHT_STATUS_NO_SAMPLE);
        LT_CHECK_INT(o.measure[e], OR_LIGHT_MEASURE_NONE);
        LT_CHECK_BITS(o.pdf[e], 0.0f);
        for (int k = 0; k < 3; ++k)
            LT_CHECK_BITS(o.contribution[3 * (size_t)e + k], 0.0f);
        LT_CHECK(finite3(&o.wi[3 * (size_t)e]) && std::isfinite(o.distance[e]));
    }

    void point() {
        const V3 from = {1, 2, 3};
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 1, 2, 3);
        Kind k("point", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        // four reference points: far, near, on the +z side, and with a normal that faces away from the light (the cosine is the receiver's, not the light's)
        const V3 pts[4] = {{0, 0, 0}, {1, 2, 5}, {-3, 0.5, 2}, {4, -4, 3}};
        const V3 normals[4] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}};
        std::vector<float> P, Ns;
        for (int i = 0; i < 4; ++i)
            for (int c = 0; c < 3; ++c) {
                P.push_back((float)pts[i][c]);
                Ns.push_back((float)normals[i][c]);
            }
        const DirectOut o = sampleDirect(k, P, Ns, std::vector<float>(8, 0.5f));
        for (int i = 0; i < 4; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            checkDeltaFields(o, e, OR_LIGHT_DELTA_POSITION);
            const V3 L = from - pts[i];
            const double r2 = dot(L, L);
            for (int c = 0; c < 3; ++c)
                checkRel("point contribution", o.contribution[3 * (size_t)e + c], (double)kIntensity * (double)kColor[c] / r2, kFloatTol);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_NEAR(o.wi[3 * (size_t)e + c], normalize(L)[(size_t)c], kFloatTol);
            checkRel("point distance", o.distance[e], std::sqrt(r2), kFloatTol);
            LT_CHECK_BITS(o.point[e].P[0], 1.0f);
            LT_CHECK_BITS(o.point[e].P[1], 2.0f);
            LT_CHECK_BITS(o.point[e].P[2], 3.0f);
        }
        // the defaults: intensity 1, lightcolor (1, 1, 1), from the origin
        Kind d("point");
        LT_CHECK(d.ok());
        if (d.ok()) {
            const DirectOut od = sampleDirect(d, {0, 0, 2}, {0, 0, 1}, {0.5f, 0.5f});
            const int e = od.entry(0);
            LT_CHECK(e >= 0);
            if (e >= 0)
                for (int c = 0; c < 3; ++c)
                    checkRel("point default contribution", od.contribution[(size_t)c], 0.25, kFloatTol);
        }
    }

    // a point at `angle` from the axis, `dist` from the light, on the side of u
    V3 spotPoint(const V3 &from, const V3 &axis, double angle, double dist) {
        const V3 u = normalize(cross(axis, V3{0, 0, 1}));
        return from + dist * (std::cos(angle) * axis + std::sin(angle) * u);
    }

    void spotCase(const char *label, const V3 &from, const V3 &to, double cone, double delta, double beta, bool defaults) {
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]);
        p.point("from", (float)from[0], (float)from[1], (float)from[2]).point("to", (float)to[0], (float)to[1], (float)to[2]);
        if (!defaults)
            p.f("coneangle", (float)cone).f("conedeltaangle", (float)delta).f("beamdistribution", (float)beta);
        Kind k("spot", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        // the float values of the parameters, as the kind reads them
        const V3 F = {(double)(float)from[0], (double)(float)from[1], (double)(float)from[2]};
        const V3 axis = normalize(V3{(double)(float)to[0], (double)(float)to[1], (double)(float)to[2]} - F);
        const double angles[] = {0.0, 0.1, 0.45, 0.5, 0.6, 0.62, 0.85, 0.9}, dists[] = {2.0, 3.5};
        int inside = 0, outside = 0, partial = 0;
        for (double a : angles)
            for (double d : dists) {
                // the point as the kind receives it (float): the closed form is evaluated at the same coordinates
                const V3 exact = spotPoint(F, axis, a, d);
                const float Pf[3] = {(float)exact[0], (float)exact[1], (float)exact[2]};
                bool in;
                const double att = spotAttenuation(F, axis, cone, delta, beta, vec(Pf), &in);
                const DirectOut o = sampleDirect(k, std::vector<float>(Pf, Pf + 3), {0, 0, 1}, {0.5f, 0.5f});
                const int e = o.entry(0);
                LT_CHECK(e >= 0);
                if (e < 0)
                    continue;
                char angles[64];
                std::snprintf(angles, sizeof(angles), " angle %.2f dist %.1f", a, d);
                const std::string what = std::string("spot ") + label + angles;
                if (!in) {
                    ++outside;
                    checkNoSample(o, e);
                    continue;
                }
                ++inside;
                if (a > cone - delta) // inside the cone, in the falloff region: a smaller, positive attenuation
                    ++partial;
                LT_CHECK(att > 0.0); // every angle of the grid is away from the zero of the smoothstep at the cone edge
                checkDeltaFields(o, e, OR_LIGHT_DELTA_POSITION);
                for (int c = 0; c < 3; ++c)
                    checkRel(what.c_str(), o.contribution[3 * (size_t)e + c], (double)kIntensity * (double)kColor[c] * att, kSpotTol);
                LT_CHECK_NEAR(length(o.wiOf(e) - normalize(F - vec(Pf))), 0.0, kFloatTol);
                checkRel("spot distance", o.distance[e], length(F - vec(Pf)), kFloatTol);
            }
        LT_CHECK(inside >= 6 && outside >= 2 && partial >= 2); // the grid has inner-cone, falloff and outside points
        std::printf("  spot %s: %d inside (%d in the falloff region), %d outside the cone\n", label, inside, partial, outside);
    }

    void spot() {
        const V3 from = {0.5, -0.25, 0.1}, to = {1.5, 0.75, 1.1}; // the axis is (1, 1, 1) / sqrt(3): not axis aligned
        const double radians30 = 30.0 * kPi / 180.0, radians5 = 5.0 * kPi / 180.0;
        spotCase("defaults (30 and 5 degrees, beta 2)", from, to, (double)(float)radians30, (double)(float)radians5, 2.0, true);
        spotCase("cone 0.8, delta 0.3, beta 5", from, to, (double)0.8f, (double)0.3f, 5.0, false);
    }

    void distant() {
        const V3 from = {1, 2, 3}, to = {4, 6, 3}; // the light travels along (3, 4, 0) / 5: the direction to the light is (-0.6, -0.8, 0)
        Params p;
        p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 1, 2, 3).point("to", 4, 6, 3);
        Kind k("distant", p);
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        const V3 pts[4] = {{0, 0, 0}, {1, 2, 5}, {-300, 40.5, 2}, {4, -4, 3}};
        std::vector<float> P, Ns;
        for (int i = 0; i < 4; ++i)
            for (int c = 0; c < 3; ++c) {
                P.push_back((float)pts[i][c]);
                Ns.push_back(c == 2 ? 1.0f : 0.0f);
            }
        const DirectOut o = sampleDirect(k, P, Ns, std::vector<float>(8, 0.5f));
        for (int i = 0; i < 4; ++i) {
            const int e = o.entry(i);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            checkDeltaFields(o, e, OR_LIGHT_DELTA_DIRECTION);
            LT_CHECK(std::isinf(o.distance[e]) && o.distance[e] > 0.0f);
            for (int c = 0; c < 3; ++c) {
                checkRel("distant contribution", o.contribution[3 * (size_t)e + c], (double)kIntensity * (double)kColor[c], kFloatTol);
                LT_CHECK_NEAR(o.wi[3 * (size_t)e + c], normalize(from - to)[(size_t)c], kFloatTol);
            }
        }
        // the defaults: from (0, 0, 0) to (0, 0, 1), intensity 1, lightcolor (1, 1, 1): the direction to the light is -z
        Kind d("distant");
        LT_CHECK(d.ok());
        if (d.ok()) {
            const DirectOut od = sampleDirect(d, {7, 8, 9}, {0, 0, 1}, {0.5f, 0.5f});
            const int e = od.entry(0);
            LT_CHECK(e >= 0);
            if (e >= 0) {
                LT_CHECK_NEAR(od.wi[(size_t)e * 3 + 0], 0.0, kFloatTol);
                LT_CHECK_NEAR(od.wi[(size_t)e * 3 + 1], 0.0, kFloatTol);
                LT_CHECK_NEAR(od.wi[(size_t)e * 3 + 2], -1.0, kFloatTol);
                for (int c = 0; c < 3; ++c)
                    LT_CHECK_BITS(od.contribution[(size_t)e * 3 + (size_t)c], 1.0f);
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "Point")
        point();
    else if (which == "Spot")
        spot();
    else if (which == "Distant")
        distant();
    else {
        std::printf("usage: test_kind_delta <Point|Spot|Distant>\n");
        return 2;
    }
    return LT_RESULT(("LightKind_" + which + "_ClosedForm").c_str());
}
