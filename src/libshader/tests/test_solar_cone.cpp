/**
 * src/libshader/tests/test_solar_cone.cpp
 *
 * Solar_ConePrecedence (spec 060, T054's companion, FR-009 to FR-011, research R4, contracts/solar.md): the direction L takes inside `solar(axis, angle)`,
 * by libshader::solarVector, in the order of the five rules:
 *   1. angle <= 0: the axis      2. Ns exactly zero: the axis      3. a whole-sphere receiver and angle < PI: the axis
 *   4. angle >= PI (solar() included): -normalize(Ns)      5. otherwise the cone direction closest to -normalize(Ns)
 * and a zero-length axis is solar(). L is u * D_w for a cone and axis * (d2 * 2^k) for angle 0. Written before solarCone.h existed (see test_solar_pow2.cpp).
 */
#include <cmath>
#include <cstdio>

#include "solarCone.h"

static int failures = 0;
#define EXPECT(cond)                                                          \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", #cond, __FILE__, __LINE__); \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

static const float kPi = 3.14159265358979f;

static bool near3(const float *v, float x, float y, float z, float tol = 1e-5f) {
    return std::fabs(v[0] - x) <= tol && std::fabs(v[1] - y) <= tol && std::fabs(v[2] - z) <= tol;
}

int main() {
    const libshader::SolarWorld w{100.0f, 10.0f}; // d2 = 100, D_w = 10
    float L[3];
    const float Nhead[3] = {0, 0, -1}; // a receiver facing -z: its head-on direction t = -normalize(Ns) = +z
    const float zero[3] = {0, 0, 0};
    const float xAxis[3] = {1, 0, 0};
    const float zAxis[3] = {0, 0, 1};
    const float cosHemisphere = cosf(kPi / 2);

    // rule 1: angle <= 0 is the axis, with the length rule (|axis| * d2 = 100 >= D_w: unchanged)
    libshader::solarVector(xAxis, 0.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 100, 0, 0));
    libshader::solarVector(xAxis, -1.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 100, 0, 0));
    // a short axis is doubled until it reaches D_w: 0.05 * 100 = 5 -> 10
    const float shortAxis[3] = {0.05f, 0, 0};
    libshader::solarVector(shortAxis, 0.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 10, 0, 0));

    // rule 2: Ns exactly zero (a volume step) is the axis, for every angle, and |L| = D_w
    libshader::solarVector(xAxis, kPi / 3, zero, cosHemisphere, w, L);
    EXPECT(near3(L, 10, 0, 0));
    libshader::solarVector(xAxis, kPi, zero, cosHemisphere, w, L);
    EXPECT(near3(L, 10, 0, 0));

    // rule 3: a whole-sphere receiver (costheta -1, or the JIT's cosf of the float PI, within 1e-6) and angle < PI is the axis
    const float Nplace[3] = {0, 0, 1}; // the axis-less illuminance(P) passes N = (0, 0, 1)
    libshader::solarVector(xAxis, kPi / 3, Nplace, -1.0f, w, L);
    EXPECT(near3(L, 10, 0, 0));
    libshader::solarVector(xAxis, kPi / 3, Nplace, cosf(kPi), w, L);
    EXPECT(near3(L, 10, 0, 0));
    libshader::solarVector(xAxis, kPi / 3, Nplace, -1.0f + 5e-7f, w, L);
    EXPECT(near3(L, 10, 0, 0));

    // rule 4: angle >= PI (the float PI the compiler emits included) is -normalize(Ns): head-on for a receiver, (0, 0, -1) for the axis-less form
    libshader::solarVector(xAxis, kPi, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10));
    libshader::solarVector(xAxis, kPi, Nplace, -1.0f, w, L);
    EXPECT(near3(L, 0, 0, -10));
    libshader::solarVector(xAxis, 4.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10));
    // Ns need not be a unit vector
    const float Nlong[3] = {0, 0, -7};
    libshader::solarVector(xAxis, kPi, Nlong, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10));

    // rule 5: t inside the cone is t; outside, the axis turned toward t by angle on their great circle
    const float tilted[3] = {0.5f, 0, 0.8660254f}; // 30 degrees from t = +z
    libshader::solarVector(tilted, kPi / 3, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10)); // t is within 60 degrees of the axis
    libshader::solarVector(xAxis, kPi / 3, Nhead, cosHemisphere, w, L); // 90 degrees from t, cone 60: 60 degrees off the axis, 30 from t
    EXPECT(near3(L, 10 * 0.5f, 0, 10 * 0.8660254f, 1e-4f));
    libshader::solarVector(xAxis, kPi / 6, Nhead, cosHemisphere, w, L); // cone 30: 30 degrees off the axis, 60 from t
    EXPECT(near3(L, 10 * 0.8660254f, 0, 10 * 0.5f, 1e-4f));
    // t = -a has no great circle: the axis
    const float behind[3] = {0, 0, -1};
    libshader::solarVector(behind, kPi / 2, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, -10));

    // a zero-length axis is solar(): a cone of PI with the placeholder axis (0, 0, 1)
    libshader::solarVector(zero, 0.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10));
    libshader::solarVector(zero, 0.0f, zero, cosHemisphere, w, L); // and with Ns zero, rule 2: the placeholder axis
    EXPECT(near3(L, 0, 0, 10));
    libshader::solarVector(zero, 0.0f, Nplace, -1.0f, w, L);
    EXPECT(near3(L, 0, 0, -10));
    // solar() (no axis at all) is the same
    libshader::solarVector(nullptr, 0.0f, Nhead, cosHemisphere, w, L);
    EXPECT(near3(L, 0, 0, 10));
    libshader::solarVector(nullptr, 0.0f, Nplace, -1.0f, w, L);
    EXPECT(near3(L, 0, 0, -10));

    // never a NaN: a NaN angle takes the axis, a NaN axis the placeholder
    libshader::solarVector(xAxis, NAN, Nhead, cosHemisphere, w, L);
    EXPECT(std::isfinite(L[0]) && std::isfinite(L[1]) && std::isfinite(L[2]));
    const float nanAxis[3] = {NAN, 0, 0};
    libshader::solarVector(nanAxis, 1.0f, Nhead, cosHemisphere, w, L);
    EXPECT(std::isfinite(L[0]) && std::isfinite(L[1]) && std::isfinite(L[2]));
    (void)zAxis;

    if (failures == 0)
        printf("test_solar_cone: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
