/**
 * src/libshader/tests/test_solar_pow2.cpp
 *
 * Solar_PowerOfTwoBitIdentity (spec 060, T054, FR-008, research R3): the length rule of `solar(axis, 0)`.
 *
 * Inside the block L is axis * (dot(R, R) * 2^k), k >= 0 the smallest power that makes |L| >= D_w. The claim the rule rests on is that scaling L by a power
 * of two changes nothing the receiver sees: the vector each backend saves for it, normalize(-L), is bit for bit the one the old `axis * dot(R, R)` gives.
 * This test checks that on both save paths over oblique axes (random directions, short and long) and world bounds from 1e-3 to 1e4, for every k the rule
 * produces, and checks that where k = 0 the vector itself is the old one.
 *
 * The code under test is the real code: libshader::solarWorld, solarAxisVector and the two save expressions solarSaveInterpreter (SOLAREND_PRE's
 * normalizev) and solarSaveJit (jitSolarEnd's 1/sqrtf loop) of solarCone.h, which the save sites call (maintainer decision D9). The "old" side is the
 * pre-spec expression, written out here: it is the reference, not the code under test.
 *
 * Written before solarCone.h existed: the test is an executable of its own and was registered only with OPENRENDER_060_RED_TESTS ("red" was "does not build yet").
 */
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "solarCone.h"

static int failures = 0;
#define EXPECT(cond)                                                          \
    do {                                                                      \
        if (!(cond)) {                                                        \
            if (failures < 20)                                                \
                fprintf(stderr, "FAIL: %s  (%s:%d)\n", #cond, __FILE__, __LINE__); \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

static uint32_t rngState = 12345u;
static float uniform01() {
    rngState = rngState * 1664525u + 1013904223u;
    return (float)(rngState >> 8) / 16777216.0f;
}

static bool sameBits(const float *a, const float *b) {
    return memcmp(a, b, 3 * sizeof(float)) == 0;
}

int main() {
    int checked = 0, shifted = 0, kMax = 0;
    float bounds[] = {1e-3f, 3e-3f, 0.1f, 0.35f, 1.0f, 7.0f, 100.0f, 1e3f, 1e4f};

    for (float extent : bounds) {
        for (int trial = 0; trial < 400; ++trial) {
            // an oblique, non-axis-aligned box of the given extent
            float bmin[3], bmax[3];
            for (int j = 0; j < 3; ++j) {
                bmin[j] = (uniform01() - 0.5f) * extent;
                bmax[j] = bmin[j] + (0.1f + uniform01()) * extent;
            }
            // an axis of random direction, length 1e-3 .. 1e3
            float axis[3];
            const float scale = std::pow(10.0f, -3.0f + 6.0f * uniform01());
            for (int j = 0; j < 3; ++j)
                axis[j] = (uniform01() - 0.5f) * 2.0f * scale;
            if (axis[0] == 0 && axis[1] == 0 && axis[2] == 0)
                continue;

            const libshader::SolarWorld w = libshader::solarWorld(bmin, bmax);

            // the old vector: axis * dot(R, R), as the interpreter (subvv, dotvv, mulvf) and the JIT (an explicit sum) wrote it
            float R[3] = {bmax[0] - bmin[0], bmax[1] - bmin[1], bmax[2] - bmin[2]};
            const float oldD2Interp = (float)(R[0] * R[0] + R[1] * R[1] + R[2] * R[2]);
            EXPECT(memcmp(&w.d2, &oldD2Interp, sizeof(float)) == 0);
            float oldL[3] = {axis[0] * oldD2Interp, axis[1] * oldD2Interp, axis[2] * oldD2Interp};

            float newL[3];
            const int k = libshader::solarAxisVector(axis, w, newL);
            EXPECT(k >= 0);
            if (k > kMax)
                kMax = k;

            // L is the old vector times 2^k, exactly
            const float scaleK = std::ldexp(1.0f, k);
            const float scaled[3] = {oldL[0] * scaleK, oldL[1] * scaleK, oldL[2] * scaleK};
            EXPECT(sameBits(newL, scaled));
            if (k == 0)
                EXPECT(sameBits(newL, oldL)); // bit-identical to today wherever today's vector already reached
            else
                ++shifted;

            // k is the smallest power that reaches D_w
            const double lenNew = std::sqrt((double)newL[0] * newL[0] + (double)newL[1] * newL[1] + (double)newL[2] * newL[2]);
            EXPECT(lenNew >= (double)w.diagonal * (1.0 - 1e-6));
            if (k > 0)
                EXPECT(lenNew * 0.5 < (double)w.diagonal * (1.0 + 1e-6));

            // what the receiver sees: normalize(-L), by both save paths, is the old vector's
            float savedOld[3], savedNew[3];
            libshader::solarSaveInterpreter(oldL, savedOld);
            libshader::solarSaveInterpreter(newL, savedNew);
            EXPECT(sameBits(savedOld, savedNew));
            libshader::solarSaveJit(oldL, savedOld);
            libshader::solarSaveJit(newL, savedNew);
            EXPECT(sameBits(savedOld, savedNew));
            ++checked;
        }
    }

    // an empty bound (no extent): the rule has no d2 to scale and uses D_w = 1 for both, so L reaches 1 and stays along the axis
    {
        const float b[3] = {2, 2, 2};
        const libshader::SolarWorld w = libshader::solarWorld(b, b);
        EXPECT(w.diagonal == 1.0f && w.d2 == 1.0f);
        const float axis[3] = {0.0f, 0.25f, 0.0f};
        float L[3];
        const int k = libshader::solarAxisVector(axis, w, L);
        EXPECT(k == 2 && L[0] == 0.0f && L[1] == 1.0f && L[2] == 0.0f);
    }
    // an absent bound is an empty one
    {
        const libshader::SolarWorld w = libshader::solarWorld(nullptr, nullptr);
        EXPECT(w.diagonal == 1.0f && w.d2 == 1.0f);
    }
    // a non-finite length cannot loop: the doubling stops at k = 0
    {
        libshader::SolarWorld w{1.0f, 1.0f};
        const float axis[3] = {INFINITY, 0.0f, 0.0f};
        float L[3];
        EXPECT(libshader::solarAxisVector(axis, w, L) == 0);
        const float nan3[3] = {NAN, 0.0f, 0.0f};
        EXPECT(libshader::solarAxisVector(nan3, w, L) == 0);
    }

    printf("test_solar_pow2: %d axes checked, %d needed k > 0 (largest k %d)\n", checked, shifted, kMax);
    EXPECT(shifted > 0); // the sample does exercise the doubling
    if (failures == 0)
        printf("test_solar_pow2: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
