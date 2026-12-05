/**
 * src/libshader/tests/test_shadow_endpoints.cpp
 *
 * libshader::shadowEndpoints and its parts (spec 060, T034, FR-001 to FR-007, FR-005; research R1 and R2): the far end of a traced shadow().
 *
 * Written before the helper existed: the test is an executable of its own and was registered only with OPENRENDER_060_RED_TESTS ("red" was "does not build yet").
 *
 *   decideShadowSide   the side decision table in its order: the executing shader a light -> Light; else a light's illuminance pass running
 *                      (currentLight set) -> Receiver; neither -> None. Including F3: a light run while currentLight still points at the loop's light
 *                      is a Light.
 *   worldDiagonal      the length of the world bound's diagonal, 1 for an empty or absent bound
 *   shadowFarEnds      Ps - L for a light; Ps + L for a receiver; Ps + L * D_w for a receiver whose current light is distant; nothing for None
 *   shadowEndpoints    the whole step over a shading state: the far ends, and the grid derivatives of the far end (not of D - L) through the callbacks
 *
 * The helper computes points and traces nothing: there is no tracer, no hider and no shading context here.
 */
#include <cmath>
#include <cstdio>
#include <cstring>

#include "shadowRay.h"
#include "shading.h"

static int failures = 0;
#define EXPECT(cond)                                                              \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", #cond, __FILE__, __LINE__);     \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool near3(const float *a, float x, float y, float z) {
    return std::fabs(a[0] - x) < 1e-5f && std::fabs(a[1] - y) < 1e-5f && std::fabs(a[2] - z) < 1e-5f;
}

// a stand-in for CShadingContext::duVector: the difference of vertex 1 and vertex 0, written to both (so a test sees which array it read)
static void fakeDerivative(void *context, float *dest, const float *src) {
    ++*static_cast<int *>(context);
    for (int v = 0; v < 2; ++v)
        for (int k = 0; k < 3; ++k)
            dest[v * 3 + k] = src[3 + k] - src[k];
}

int main() {
    using libshader::ShadowSide;
    CShadedLight classic{}, distant{};
    classic.distant = false;
    distant.distant = true;

    // the side, in order
    EXPECT(libshader::decideShadowSide(true, nullptr) == ShadowSide::Light);
    EXPECT(libshader::decideShadowSide(true, &classic) == ShadowSide::Light); // F3: currentLight still set when a light runs
    EXPECT(libshader::decideShadowSide(true, &distant) == ShadowSide::Light);
    EXPECT(libshader::decideShadowSide(false, &classic) == ShadowSide::Receiver);
    EXPECT(libshader::decideShadowSide(false, &distant) == ShadowSide::Receiver);
    EXPECT(libshader::decideShadowSide(false, nullptr) == ShadowSide::None);

    // the diagonal of the world bound
    const float bmin[3] = {0, 0, 0}, bmax[3] = {3, 4, 12};
    EXPECT(std::fabs(libshader::worldDiagonal(bmin, bmax) - 13.0f) < 1e-5f);
    EXPECT(libshader::worldDiagonal(bmin, bmin) == 1.0f); // an empty bound
    EXPECT(libshader::worldDiagonal(nullptr, nullptr) == 1.0f);
    EXPECT(libshader::worldDiagonal(bmin, nullptr) == 1.0f);

    // the far ends of two vertices
    const float Ps[6] = {1, 2, 3, 4, 5, 6};
    const float L[6] = {0, 0, 3, 0, 0, -1};
    float end[6];

    memset(end, 0, sizeof(end));
    libshader::shadowFarEnds(ShadowSide::Light, &classic, 13.0f, 2, Ps, L, end); // Ps - L, the light's own position
    EXPECT(near3(end, 1, 2, 0) && near3(end + 3, 4, 5, 7));

    memset(end, 0, sizeof(end));
    libshader::shadowFarEnds(ShadowSide::Receiver, &classic, 13.0f, 2, Ps, L, end); // Ps + L, the light's position
    EXPECT(near3(end, 1, 2, 6) && near3(end + 3, 4, 5, 5));

    memset(end, 0, sizeof(end));
    libshader::shadowFarEnds(ShadowSide::Receiver, &distant, 13.0f, 2, Ps, L, end); // Ps + L * D_w, past the world bound
    EXPECT(near3(end, 1, 2, 42) && near3(end + 3, 4, 5, -7));

    for (float &e : end)
        e = -77.0f;
    libshader::shadowFarEnds(ShadowSide::None, nullptr, 13.0f, 2, Ps, L, end); // nothing is written
    EXPECT(end[0] == -77.0f && end[5] == -77.0f);

    // the whole step over a shading state: a receiver pass of a classic light, the derivatives of the far end through the callbacks
    float *varying[VARIABLE_L + 1] = {};
    float psVarying[6], lVarying[6];
    memcpy(psVarying, Ps, sizeof(Ps));
    memcpy(lVarying, L, sizeof(L));
    varying[VARIABLE_PS] = psVarying;
    varying[VARIABLE_L] = lVarying;
    CShadingState state{};
    state.numVertices = 2;
    state.varying = varying;
    state.currentLight = &classic;
    state.currentShaderInstance = nullptr; // not a light: the receiver

    float farEnd[6], du[6], dv[6];
    int calls = 0, callsDv = 0;
    const libshader::GridDerivative gdu{fakeDerivative, &calls}, gdv{fakeDerivative, &callsDv};
    EXPECT(libshader::shadowEndpoints(&state, 13.0f, farEnd, du, dv, gdu, gdv) == ShadowSide::Receiver);
    EXPECT(near3(farEnd, 1, 2, 6) && near3(farEnd + 3, 4, 5, 5));
    EXPECT(calls == 1 && callsDv == 1);
    // the derivative is of the far end (Ps + L): vertex 1 minus vertex 0 = (3, 3, -1), not of Ps - L (3, 3, 1) or of Ps (3, 3, 3)
    EXPECT(near3(du, 3, 3, -1) && near3(du + 3, 3, 3, -1));

    // no derivative callbacks: skipped, far ends still written
    float farEnd2[6];
    EXPECT(libshader::shadowEndpoints(&state, 13.0f, farEnd2, nullptr, nullptr, libshader::GridDerivative{nullptr, nullptr}, libshader::GridDerivative{nullptr, nullptr}) == ShadowSide::Receiver);
    EXPECT(near3(farEnd2, 1, 2, 6));

    // outside every light state: None, and nothing written
    state.currentLight = nullptr;
    for (float &e : farEnd)
        e = -77.0f;
    calls = 0;
    EXPECT(libshader::shadowEndpoints(&state, 13.0f, farEnd, du, dv, gdu, gdv) == ShadowSide::None);
    EXPECT(farEnd[0] == -77.0f && calls == 0);

    if (failures == 0)
        printf("test_shadow_endpoints: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
