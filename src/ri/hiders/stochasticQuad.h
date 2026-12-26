/**
 * Project: openRender
 *
 * File: stochasticQuad.h
 *
 * Description:
 *   This file defines the interface for stochasticQuad.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

// This is the portion of Pixie that draws a quad into the stochastic

///////////////////////////////////////////////////////////////////////////////////////////
//
//   Here're some macros that make the rasterization job easier for us
//
///////////////////////////////////////////////////////////////////////////////////////////

// Shade _very_ early if we know we are guaranteed to have to anyway
// This also solves issues with grids viewed exactly side-on never
// being shaded when baking
// Note: we retain the pre-rasterization method for the case where RASTER_SHADE_HIDDEN
// is not set, and for the cases where 1 sidedness must be respected

#ifdef STOCHASTIC_UNSHADED
#ifdef STOCHASTIC_UNDERCULL
const int _flags = grid->flags;
if ((_flags & RASTER_SHADE_HIDDEN) &&
    (_flags & (RASTER_DRAW_FRONT | RASTER_SHADE_BACKFACE)) &&
    (_flags & (RASTER_DRAW_BACK | RASTER_SHADE_BACKFACE))) {

    shadeGrid(grid, FALSE);
    rasterDrawPrimitives(grid);
    return;
}
#endif
#endif

// ShadingInterpolation "constant" (GitHub #204): every pixel of a quad takes the colour, opacity and extra
// samples of the quad's v0 corner (grid vertex (i, j)). The grid's flags are read once here; the depth and the
// coverage keep the true u and v. With "smooth" cu and cv are u and v, bit for bit.
[[maybe_unused]] const bool constantShading = (grid->flags & RASTER_CONSTANT_SHADING) != 0;

// The u and v the colour, opacity and extra samples are interpolated at
#define flatUV()                                 \
    const float cu = constantShading ? 0.0f : u; \
    const float cv = constantShading ? 0.0f : v; \
    (void)cu;                                    \
    (void)cv;

// Spec 042 (D20): in a direct bucket every fragment store writes the fragment's material reference: non-null for a grid whose colour is lit at the bucket's end, null for any other, so
// a reused or recycled fragment never keeps the reference of an earlier one. v0 of the quad is the vertex the loop is on.
[[maybe_unused]] const bool deferredGrid = (grid->flags & RASTER_DEFERRED_LIGHTING) != 0 && (grid->flags & RASTER_MATTE) == 0; // a matte grid is never lit
[[maybe_unused]] const bool deferredMoving = (grid->flags & RASTER_MOVING) != 0;
#define deferStore()                                                                                                                                     \
    if (directBucket) {                                                                                                                                  \
        nSample->deferred = deferredGrid ? newDeferredRef(grid, (int)((vertices - grid->vertices) / numVertexSamples), cu, cv, deferredMoving ? pixel->jt : 0.0f) : nullptr; \
    }

#ifdef STOCHASTIC_EXTRA_SAMPLES
const int displacement = 10 + hiderFrameValue().numExtraSamples;
(void)displacement; // Suppress unused variable warning
#else
#define displacement 10
#endif

// Phase 5 (spec 054): the inner time strata of a REYES grid in a frame that shades over the shutter. A moving pixel blends the strata k and k + 1 that bound
// its time, k = min(floor(16 jt), 15), by f = 16 jt - k, in the same lerp shape as before; a grid without strata (hasStrata false) keeps the two stages and blends
// by jt, byte for byte. The vertex record holds, after the two stages, 15 slots of Ci, Oi and the extra samples (reyes.h, CReyes::shadeStrata): slot k - 1 holds
// stratum k, stratum 0 is stage 0 and stratum 16 is stage 1. sBaseC and sBaseE are the offsets of stratum k's Ci and extra samples from stage 0's, sDeltaC and
// sDeltaE the steps to stratum k + 1's.
#ifdef STOCHASTIC_MOVING
#ifdef STOCHASTIC_EXTRA_SAMPLES
[[maybe_unused]] const int strataSlot = 6 + hiderFrameValue().numExtraSamples;
#else
[[maybe_unused]] const int strataSlot = 6;
#endif
[[maybe_unused]] const bool strataGrid = grid->hasStrata;

#define strataColorBase(j) ((j) == 0 ? 0 : ((j) == 16 ? displacement : 2 * displacement + ((j) - 1) * strataSlot - 3))
#define strataExtraBase(j) ((j) == 0 ? 0 : ((j) == 16 ? displacement : 2 * displacement + ((j) - 1) * strataSlot - 4))

#define strataSetup()                                                                  \
    int sBaseC = 0, sDeltaC = displacement, sBaseE = 0, sDeltaE = displacement;       \
    (void)sBaseC;                                                                      \
    (void)sDeltaC;                                                                     \
    (void)sBaseE;                                                                      \
    (void)sDeltaE;                                                                     \
    if (strataGrid) {                                                                  \
        const float tk = jt * (float)openrender::kFrameTimeStrata;                     \
        const int sk = tk < (float)(openrender::kFrameTimeStrata - 1) ? (int)tk : openrender::kFrameTimeStrata - 1; \
        sBaseC = strataColorBase(sk);                                                  \
        sDeltaC = strataColorBase(sk + 1) - sBaseC;                                    \
        sBaseE = strataExtraBase(sk);                                                  \
        sDeltaE = strataExtraBase(sk + 1) - sBaseE;                                    \
        jt = tk - (float)sk;                                                           \
    }
#endif

///////////////////////////////////////////////////////////////////////////////////////////
//  This macro checks the pixel LOD against the object LOD level
#ifdef STOCHASTIC_LOD
const float importance = grid->object->attributes->lodImportance;

#define lodCheck()                              \
    if (importance >= 0) {                      \
        if (pixel->jimp > importance) {         \
            continue;                           \
        }                                       \
    }                                           \
    else {                                      \
        if ((1 - pixel->jimp) >= -importance) { \
            continue;                           \
        }                                       \
    }

#else
#define lodCheck()
#endif

//////////////////////////////////////////////////////////////////////////////////////////
// The following macro is used to draw extra samples for each pixels if any
#ifdef STOCHASTIC_EXTRA_SAMPLES
#ifdef STOCHASTIC_MOVING

// We have motion blur, interpolate in time as well as space
#define drawExtraSamples()                                                                                                                           \
    {                                                                                                                                                \
        int currentSample;                                                                                                                           \
        const float *s0 = v0 + 10 + sBaseE;                                                                                                                   \
        const float *s1 = v1 + 10 + sBaseE;                                                                                                                   \
        const float *s2 = v2 + 10 + sBaseE;                                                                                                                   \
        const float *s3 = v3 + 10 + sBaseE;                                                                                                                   \
        float *dest;                                                                                                                                 \
                                                                                                                                                     \
        for (dest = nSample->extraSamples, currentSample = hiderFrameValue().numExtraSamples; currentSample > 0; currentSample--, s0++, s1++, s2++, s3++) { \
            *dest++ = ((s0[0] * (1 - jt) + s0[sDeltaE] * jt) * (1 - cu) + (s1[0] * (1 - jt) + s1[sDeltaE] * jt) * cu) * (1 - cv) +         \
                      ((s2[0] * (1 - jt) + s2[sDeltaE] * jt) * (1 - cu) + (s3[0] * (1 - jt) + s3[sDeltaE] * jt) * cu) * cv;                \
        }                                                                                                                                            \
    }

#else

// No motion blur, interpolate in space only
#define drawExtraSamples()                                                                                                   \
    {                                                                                                                        \
        int currentSample;                                                                                                   \
        const float *s0 = v0 + 10;                                                                                           \
        const float *s1 = v1 + 10;                                                                                           \
        const float *s2 = v2 + 10;                                                                                           \
        const float *s3 = v3 + 10;                                                                                           \
        float *dest;                                                                                                         \
                                                                                                                             \
        for (dest = nSample->extraSamples, currentSample = hiderFrameValue().numExtraSamples; currentSample > 0; currentSample--) { \
            *dest++ = ((*s0++) * (1 - cu) + (*s1++) * cu) * (1 - cv) + ((*s2++) * (1 - cu) + (*s3++) * cu) * cv;             \
        }                                                                                                                    \
    }

#endif

#else
#define drawExtraSamples()
#endif

//////////////////////////////////////////////////////////////////////////////////////////
// This big ass macro is for computing the final color/opacity of a pixel
#ifdef STOCHASTIC_MOVING
#ifdef STOCHASTIC_TRANSPARENT

// M T
#ifndef STOCHASTIC_MATTE

#define colorOpacityUpdate()                                                                                                                                                                                                                                                             \
    const float *v0c = v0 + 3 + sBaseC;                                                                                                                                                                                                                                                           \
    const float *v1c = v1 + 3 + sBaseC;                                                                                                                                                                                                                                                           \
    const float *v2c = v2 + 3 + sBaseC;                                                                                                                                                                                                                                                           \
    const float *v3c = v3 + 3 + sBaseC;                                                                                                                                                                                                                                                           \
    nSample->color[0] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv;   \
    v0c++;                                                                                                                                                                                                                                                                               \
    v1c++;                                                                                                                                                                                                                                                                               \
    v2c++;                                                                                                                                                                                                                                                                               \
    v3c++;                                                                                                                                                                                                                                                                               \
    nSample->color[1] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv;   \
    v0c++;                                                                                                                                                                                                                                                                               \
    v1c++;                                                                                                                                                                                                                                                                               \
    v2c++;                                                                                                                                                                                                                                                                               \
    v3c++;                                                                                                                                                                                                                                                                               \
    nSample->color[2] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv;   \
    v0c++;                                                                                                                                                                                                                                                                               \
    v1c++;                                                                                                                                                                                                                                                                               \
    v2c++;                                                                                                                                                                                                                                                                               \
    v3c++;                                                                                                                                                                                                                                                                               \
    nSample->opacity[0] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv; \
    v0c++;                                                                                                                                                                                                                                                                               \
    v1c++;                                                                                                                                                                                                                                                                               \
    v2c++;                                                                                                                                                                                                                                                                               \
    v3c++;                                                                                                                                                                                                                                                                               \
    nSample->opacity[1] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv; \
    v0c++;                                                                                                                                                                                                                                                                               \
    v1c++;                                                                                                                                                                                                                                                                               \
    v2c++;                                                                                                                                                                                                                                                                               \
    v3c++;                                                                                                                                                                                                                                                                               \
    nSample->opacity[2] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv;

#else

#define colorOpacityUpdate()                                                                                                                                                                                                                                                                \
    initv(nSample->color, 0);                                                                                                                                                                                                                                                               \
    const float *v0c = v0 + 6 + sBaseC;                                                                                                                                                                                                                                                              \
    const float *v1c = v1 + 6 + sBaseC;                                                                                                                                                                                                                                                              \
    const float *v2c = v2 + 6 + sBaseC;                                                                                                                                                                                                                                                              \
    const float *v3c = v3 + 6 + sBaseC;                                                                                                                                                                                                                                                              \
    nSample->opacity[0] = -(((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv); \
    v0c++;                                                                                                                                                                                                                                                                                  \
    v1c++;                                                                                                                                                                                                                                                                                  \
    v2c++;                                                                                                                                                                                                                                                                                  \
    v3c++;                                                                                                                                                                                                                                                                                  \
    nSample->opacity[1] = -(((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv); \
    v0c++;                                                                                                                                                                                                                                                                                  \
    v1c++;                                                                                                                                                                                                                                                                                  \
    v2c++;                                                                                                                                                                                                                                                                                  \
    v3c++;                                                                                                                                                                                                                                                                                  \
    nSample->opacity[2] = -(((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv); \
    movvv(pixel->first.opacity, nSample->opacity);

#endif

#define drawPixel()                                        \
    if (z < pixel->z) {                                    \
        float jt = pixel->jt;                              \
        (void)jt; /* Suppress unused variable warning */   \
        strataSetup();                                     \
        findSample(nSample, z);                            \
        nSample->z = z;                                    \
        flatUV();                                          \
        deferStore();                                      \
        colorOpacityUpdate();                              \
        drawExtraSamples();                                \
        updateTransparent(depthFilterIf, depthFilterElse); \
    }

#else

// M, nT
#ifndef STOCHASTIC_MATTE

#define colorOpacityUpdate()                                                                                                                                                                                                                                                           \
    const float *v0c = v0 + 3 + sBaseC;                                                                                                                                                                                                                                                         \
    const float *v1c = v1 + 3 + sBaseC;                                                                                                                                                                                                                                                         \
    const float *v2c = v2 + 3 + sBaseC;                                                                                                                                                                                                                                                         \
    const float *v3c = v3 + 3 + sBaseC;                                                                                                                                                                                                                                                         \
    nSample->color[0] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv; \
    v0c++;                                                                                                                                                                                                                                                                             \
    v1c++;                                                                                                                                                                                                                                                                             \
    v2c++;                                                                                                                                                                                                                                                                             \
    v3c++;                                                                                                                                                                                                                                                                             \
    nSample->color[1] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv; \
    v0c++;                                                                                                                                                                                                                                                                             \
    v1c++;                                                                                                                                                                                                                                                                             \
    v2c++;                                                                                                                                                                                                                                                                             \
    v3c++;                                                                                                                                                                                                                                                                             \
    nSample->color[2] = ((v0c[0] * (1 - jt) + v0c[sDeltaC + 0] * jt) * (1 - cu) + (v1c[0] * (1 - jt) + v1c[sDeltaC + 0] * jt) * cu) * (1 - cv) + ((v2c[0] * (1 - jt) + v2c[sDeltaC + 0] * jt) * (1 - cu) + (v3c[0] * (1 - jt) + v3c[sDeltaC + 0] * jt) * cu) * cv; \
    nSample->opacity[0] = 1;                                                                                                                                                                                                                                                           \
    nSample->opacity[1] = 1;                                                                                                                                                                                                                                                           \
    nSample->opacity[2] = 1;

#else

#define colorOpacityUpdate()     \
    initv(nSample->color, 0);    \
    initv(nSample->opacity, -1); \
    movvv(pixel->first.opacity, nSample->opacity);

#endif

#define drawPixel()                                                                            \
    if (z < pixel->z || (z == pixel->z && tieKeyLess(RASTER_TIE_KEY(vertices), pixel->tie))) { \
        float jt = pixel->jt;                                                                  \
        (void)jt; /* Suppress unused variable warning */                                       \
        strataSetup();                                                                         \
        updateOpaque();                                                                        \
        nSample = &pixel->last;                                                                \
        nSample->z = z;                                                                        \
        flatUV();                                                                              \
        deferStore();                                                                          \
        colorOpacityUpdate();                                                                  \
        drawExtraSamples();                                                                    \
        depthFilterIf();                                                                       \
        pixel->z = z;                                                                          \
        pixel->tie = RASTER_TIE_KEY(vertices);                                                 \
        depthFilterTouchNode();                                                                \
    }                                                                                          \
    depthFilterElse();

#endif

#else

#ifdef STOCHASTIC_TRANSPARENT

// nM, T
#ifndef STOCHASTIC_MATTE

#define colorOpacityUpdate()                                                                                     \
    const float *v0c = v0 + 3;                                                                                   \
    const float *v1c = v1 + 3;                                                                                   \
    const float *v2c = v2 + 3;                                                                                   \
    const float *v3c = v3 + 3;                                                                                   \
    nSample->color[0] = (v0c[0] * (1 - cu) + v1c[0] * cu) * (1 - cv) + (v2c[0] * (1 - cu) + v3c[0] * cu) * cv;   \
    nSample->color[1] = (v0c[1] * (1 - cu) + v1c[1] * cu) * (1 - cv) + (v2c[1] * (1 - cu) + v3c[1] * cu) * cv;   \
    nSample->color[2] = (v0c[2] * (1 - cu) + v1c[2] * cu) * (1 - cv) + (v2c[2] * (1 - cu) + v3c[2] * cu) * cv;   \
    nSample->opacity[0] = (v0c[3] * (1 - cu) + v1c[3] * cu) * (1 - cv) + (v2c[3] * (1 - cu) + v3c[3] * cu) * cv; \
    nSample->opacity[1] = (v0c[4] * (1 - cu) + v1c[4] * cu) * (1 - cv) + (v2c[4] * (1 - cu) + v3c[4] * cu) * cv; \
    nSample->opacity[2] = (v0c[5] * (1 - cu) + v1c[5] * cu) * (1 - cv) + (v2c[5] * (1 - cu) + v3c[5] * cu) * cv;

#else

#define colorOpacityUpdate()                                                                                        \
    initv(nSample->color, 0);                                                                                       \
    const float *v0c = v0 + 6;                                                                                      \
    const float *v1c = v1 + 6;                                                                                      \
    const float *v2c = v2 + 6;                                                                                      \
    const float *v3c = v3 + 6;                                                                                      \
    nSample->opacity[0] = -((v0c[0] * (1 - cu) + v1c[0] * cu) * (1 - cv) + (v2c[0] * (1 - cu) + v3c[0] * cu) * cv); \
    nSample->opacity[1] = -((v0c[1] * (1 - cu) + v1c[1] * cu) * (1 - cv) + (v2c[1] * (1 - cu) + v3c[1] * cu) * cv); \
    nSample->opacity[2] = -((v0c[2] * (1 - cu) + v1c[2] * cu) * (1 - cv) + (v2c[2] * (1 - cu) + v3c[2] * cu) * cv); \
    movvv(pixel->first.opacity, nSample->opacity);

#endif

#define drawPixel()                                        \
    if (z < pixel->z) {                                    \
        findSample(nSample, z);                            \
        nSample->z = z;                                    \
        flatUV();                                          \
        deferStore();                                      \
        colorOpacityUpdate();                              \
        drawExtraSamples();                                \
        updateTransparent(depthFilterIf, depthFilterElse); \
    }

#else

// nM, nT
#ifndef STOCHASTIC_MATTE

#define colorOpacityUpdate()                                                                                   \
    const float *v0c = v0 + 3;                                                                                 \
    const float *v1c = v1 + 3;                                                                                 \
    const float *v2c = v2 + 3;                                                                                 \
    const float *v3c = v3 + 3;                                                                                 \
    nSample->color[0] = (v0c[0] * (1 - cu) + v1c[0] * cu) * (1 - cv) + (v2c[0] * (1 - cu) + v3c[0] * cu) * cv; \
    nSample->color[1] = (v0c[1] * (1 - cu) + v1c[1] * cu) * (1 - cv) + (v2c[1] * (1 - cu) + v3c[1] * cu) * cv; \
    nSample->color[2] = (v0c[2] * (1 - cu) + v1c[2] * cu) * (1 - cv) + (v2c[2] * (1 - cu) + v3c[2] * cu) * cv; \
    nSample->opacity[0] = 1;                                                                                   \
    nSample->opacity[1] = 1;                                                                                   \
    nSample->opacity[2] = 1;

#else

#define colorOpacityUpdate()     \
    initv(nSample->color, 0);    \
    initv(nSample->opacity, -1); \
    movvv(pixel->first.opacity, nSample->opacity);

#endif

#define drawPixel()                                                                            \
    if (z < pixel->z || (z == pixel->z && tieKeyLess(RASTER_TIE_KEY(vertices), pixel->tie))) { \
        updateOpaque();                                                                        \
        nSample = &pixel->last;                                                                \
        nSample->z = z;                                                                        \
        flatUV();                                                                              \
        deferStore();                                                                          \
        colorOpacityUpdate();                                                                  \
        drawExtraSamples();                                                                    \
        depthFilterIf();                                                                       \
        pixel->z = z;                                                                          \
        pixel->tie = RASTER_TIE_KEY(vertices);                                                 \
        depthFilterTouchNode();                                                                \
    }                                                                                          \
    depthFilterElse();

#endif
#endif

//////////////////////////////////////////////////////////////////////////////////////////
// These macros decide whether we should draw a quad or not
#ifdef STOCHASTIC_UNDERCULL
#define shouldDrawFront() (flags & (RASTER_DRAW_FRONT | RASTER_SHADE_BACKFACE))
#define shouldDrawBack() (flags & (RASTER_DRAW_BACK | RASTER_SHADE_BACKFACE))
#else
#define shouldDrawFront() (flags & RASTER_DRAW_FRONT)
#define shouldDrawBack() (flags & RASTER_DRAW_BACK)
#endif

//////////////////////////////////////////////////////////////////////////////////////////
// This macro is the entry point that checks if the pixel passes a depth test and if we need
//  to shade the grid or not
#ifdef STOCHASTIC_UNSHADED
// We're not shaded yet, so if we pass the depth test, we need to back and shade the grid
#ifdef STOCHASTIC_UNDERCULL
#define drawPixelCheck()                                                                                                        \
    if (z < pixel->z || (z == pixel->z && tieKeyLess(RASTER_TIE_KEY(vertices), pixel->tie)) || (flags & RASTER_SHADE_HIDDEN)) { \
        shadeGrid(grid, FALSE);                                                                                                 \
        rasterDrawPrimitives(grid);                                                                                             \
        return;                                                                                                                 \
    }                                                                                                                           \
    depthFilterElse();
#else
#define drawPixelCheck()                                                                       \
    if (z < pixel->z || (z == pixel->z && tieKeyLess(RASTER_TIE_KEY(vertices), pixel->tie))) { \
        shadeGrid(grid, FALSE);                                                                \
        rasterDrawPrimitives(grid);                                                            \
        return;                                                                                \
    }                                                                                          \
    depthFilterElse();

#endif // undercull
#else
#define drawPixelCheck() \
    CFragment *nSample;  \
    drawPixel();
#endif

//////////////////////////////////////////////////////////////////////////////////////////
// This macro is used to check whether the sample is inside the quad or not; rasterEdge() keeps
// it watertight, so a sample on an edge shared by two quads lands in exactly one
// (GitHub #50). Same test as the zbuffer hider's checkPixel.
#if defined(STOCHASTIC_MOVING) && !defined(STOCHASTIC_FOCAL_BLUR)

// Camera pure-rotation fast path: the quad stays at its static t=0 position and
// the sample center is the pre-rotated one from rasterBegin; the interpolated
// static depth is scaled to the sample's time by zScale
#define checkPixel(__op)                                                                                  \
    const int camRotFast = fp.camera.rotationOnly;                                                        \
    const float xcent = camRotFast ? pixel->xcentRot : pixel->xcent;                                      \
    const float ycent = camRotFast ? pixel->ycentRot : pixel->ycent;                                      \
    float aleft, atop, aright, abottom;                                                                   \
                                                                                                          \
    if (!rasterQuadCover(xcent, ycent, v0, v1, v2, v3, (0 __op 1), waived, aleft, atop, aright, abottom)) \
        continue;                                                                                         \
                                                                                                          \
    const float u = aleft / (aleft + aright);                                                             \
    const float v = atop / (atop + abottom);                                                              \
    float z = rasterQuadDepth(v0[COMP_Z], v1[COMP_Z], v2[COMP_Z], v3[COMP_Z], u, v);                      \
    if (camRotFast) {                                                                                     \
        z *= pixel->zScale;                                                                               \
    }                                                                                                     \
    if (z < hiderFrameValue().clipMin) {                                                                  \
        continue;                                                                                         \
    }

#else

#define checkPixel(__op)                                                                                  \
    const float xcent = pixel->xcent;                                                                     \
    const float ycent = pixel->ycent;                                                                     \
    float aleft, atop, aright, abottom;                                                                   \
                                                                                                          \
    if (!rasterQuadCover(xcent, ycent, v0, v1, v2, v3, (0 __op 1), waived, aleft, atop, aright, abottom)) \
        continue;                                                                                         \
                                                                                                          \
    const float u = aleft / (aleft + aright);                                                             \
    const float v = atop / (atop + abottom);                                                              \
    const float z = rasterQuadDepth(v0[COMP_Z], v1[COMP_Z], v2[COMP_Z], v3[COMP_Z], u, v);                \
    if (z < hiderFrameValue().clipMin) {                                                                  \
        continue;                                                                                         \
    }

#endif

///////////////////////////////////////////////////////////////////////////////////////////
//
//   Here's the code that actually iterates over the quads and draws them
//
///////////////////////////////////////////////////////////////////////////////////////////

#ifdef STOCHASTIC_MOVING
// The frame's camera motion, read once per grid (never per sample)
[[maybe_unused]] const openrender::FrameParams &fp = openrender::frameParams();
#endif

#ifdef STOCHASTIC_XTREME

// Iterate over pixels, discarding quads
// --- Extreme motion blur/depth of field case

const int xres = sampleWidth - 1;
const int yres = sampleHeight - 1;

int xmin = grid->xbound[0] - left;
int xmax = grid->xbound[1] - left;
int ymin = grid->ybound[0] - top;
int ymax = grid->ybound[1] - top;

// Clamp the bound in the current bucket
if (0 > xmin) {
    xmin = 0;
}
if (0 > ymin) {
    ymin = 0;
}
if (xres < xmax) {
    xmax = xres;
}
if (yres < ymax) {
    ymax = yres;
}

int x, y;
// The collapsed edges of every quad, once per grid rather than once per pixel and quad
std::vector<unsigned char> tinyEdgeMasks((size_t)grid->udiv * grid->vdiv);
{
    const float *p = grid->vertices;
    for (int qj = 0; qj < grid->vdiv; qj++) {
        for (int qi = 0; qi < grid->udiv; qi++, p += numVertexSamples) {
            const float *q1 = p + numVertexSamples;
            const float *q2 = q1 + grid->udiv * numVertexSamples;
            tinyEdgeMasks[(size_t)qj * grid->udiv + qi] = (unsigned char)rasterQuadTinyEdges(p, q1, q2, q2 + numVertexSamples);
        }
        p += numVertexSamples;
    }
}

for (y = ymin; y <= ymax; y++) {
    for (x = xmin; x <= xmax; x++) {
        CPixel *pixel = fb[y] + x;
        int i, j;

#ifdef STOCHASTIC_MOVING
        // Reject the whole grid for this sample unless the sample lies inside
        // the grid's bound during the sample's own time stratum — the vast
        // majority of samples inside a full-shutter sweep fail this
        const int *gsb = grid->stratumBounds[pixel->jtStratum];
        if ((x + left < gsb[0]) || (x + left > gsb[1]) || (y + top < gsb[2]) || (y + top > gsb[3])) {
            continue;
        }
        const int qsbStep = grid->timeStrata << 2;
        const int *qsb = grid->quadStratumBounds + (pixel->jtStratum << 2);
#else
        const int *bounds = grid->bounds;
#endif

        const float *vertices = grid->vertices;
        const int udiv = grid->udiv;

        const int vdiv = grid->vdiv;
        const int flags = grid->flags;

        // Hoist SLERP+qtoR out of the inner quad loop: the rotation matrix depends
        // only on pixel->jt, which is the same for all quads tested against this pixel.
        // Computing it once per pixel instead of once per (pixel × quad) is ~udiv*vdiv× faster.
#ifdef STOCHASTIC_MOVING
        matrix Mjt_pix = {};
        float tx_pix = 0.0f, ty_pix = 0.0f, tz_pix = 0.0f;
        if (fp.camera.hasRotation
#ifndef STOCHASTIC_FOCAL_BLUR
            // The pure-rotation fast path tests static quads against the
            // pre-rotated sample from rasterBegin — no forward matrix needed
            && !fp.camera.rotationOnly
#endif
        ) {
            openrender::motion::cameraRotationAt(Mjt_pix, fp.camera.relRotQ, pixel->jt);
            tx_pix = pixel->jt * fp.camera.relTrans[0];
            ty_pix = pixel->jt * fp.camera.relTrans[1];
            tz_pix = pixel->jt * fp.camera.relTrans[2];
        }
#endif

        for (j = 0; j < vdiv; j++) {
#ifdef STOCHASTIC_MOVING
            for (i = 0; i < udiv; i++, qsb += qsbStep, vertices += numVertexSamples) {

                // Cull against the quad's bound during this sample's own time
                // stratum (computed in insertGrid) — far tighter than the
                // full-shutter bound
                if (x + left < qsb[0]) {
                    continue;
                }
                if (x + left > qsb[1]) {
                    continue;
                }
                if (y + top < qsb[2]) {
                    continue;
                }
                if (y + top > qsb[3]) {
                    continue;
                }
#else
            for (i = 0; i < udiv; i++, bounds += 4, vertices += numVertexSamples) {

                if (x + left < bounds[0]) {
                    continue;
                }
                if (x + left > bounds[1]) {
                    continue;
                }
                if (y + top < bounds[2]) {
                    continue;
                }
                if (y + top > bounds[3]) {
                    continue;
                }
#endif
                lodCheck();

                const float *v0 = vertices;
                const float *v1 = vertices + numVertexSamples;
                const float *v2 = v1 + udiv * numVertexSamples;
                const float *v3 = v2 + numVertexSamples;
                (void)v0;
                (void)v3; // Suppress unused variable warnings in some compilation paths
                const int tinyEdges = tinyEdgeMasks[(size_t)j * udiv + i];
                const int waived = rasterQuadWaived(tinyEdges);

#ifdef STOCHASTIC_FOCAL_BLUR
                const float v0d = v0[9];
                const float v1d = v1[9];
                const float v2d = v2[9];
                const float v3d = v3[9];
#endif

#ifdef STOCHASTIC_MOVING
                vector v0movTmp;
                vector v1movTmp;
                vector v2movTmp;
                vector v3movTmp;
#ifndef STOCHASTIC_FOCAL_BLUR
                // Pure-rotation fast path: leave the quad at its static t=0
                // position — checkPixel tests it against the pre-rotated sample
                if (!fp.camera.rotationOnly)
#endif
                {
                    if (fp.camera.hasRotation) {
                        // Camera rotation: LERP of raster-space positions traces a
                        // chord instead of the correct arc. Unproject each vertex to
                        // camera-space, apply slerp(I, relRotQ, jt) rotation (+ lerped
                        // translation), then re-project (rasterCameraMotionTransform,
                        // shared with insertGrid's bound computation).
                        // Vertex layout: [rasterX, rasterY, camZ,  Ci(3), Oi(3), CoC]
                        //                    0         1      2   3..5  6..8    9
                        // Rotation matrix pre-computed per-pixel as Mjt_pix above
                        // (hoisted out of the quad loop — same jt for all quads at this pixel).
                        if (!rasterCameraMotionTransform(v0movTmp + COMP_X, v0movTmp + COMP_Y, v0movTmp + COMP_Z, v0, Mjt_pix, tx_pix, ty_pix, tz_pix, fp) ||
                            !rasterCameraMotionTransform(v1movTmp + COMP_X, v1movTmp + COMP_Y, v1movTmp + COMP_Z, v1, Mjt_pix, tx_pix, ty_pix, tz_pix, fp) ||
                            !rasterCameraMotionTransform(v2movTmp + COMP_X, v2movTmp + COMP_Y, v2movTmp + COMP_Z, v2, Mjt_pix, tx_pix, ty_pix, tz_pix, fp) ||
                            !rasterCameraMotionTransform(v3movTmp + COMP_X, v3movTmp + COMP_Y, v3movTmp + COMP_Z, v3, Mjt_pix, tx_pix, ty_pix, tz_pix, fp)) {
                            // A vertex landed at/behind the eye plane at this time
                            continue;
                        }
                    }
                    else {
                        interpolatev(v0movTmp, v0, v0 + displacement, pixel->jt);
                        interpolatev(v1movTmp, v1, v1 + displacement, pixel->jt);
                        interpolatev(v2movTmp, v2, v2 + displacement, pixel->jt);
                        interpolatev(v3movTmp, v3, v3 + displacement, pixel->jt);
                    }
                    v0 = v0movTmp;
                    v1 = v1movTmp;
                    v2 = v2movTmp;
                    v3 = v3movTmp;
                }
#endif

#ifdef STOCHASTIC_FOCAL_BLUR
                vector v0focTmp;
                vector v1focTmp;
                vector v2focTmp;
                vector v3focTmp;
                v0focTmp[COMP_X] = v0[COMP_X] + pixel->jdx * v0d;
                v1focTmp[COMP_X] = v1[COMP_X] + pixel->jdx * v1d;
                v2focTmp[COMP_X] = v2[COMP_X] + pixel->jdx * v2d;
                v3focTmp[COMP_X] = v3[COMP_X] + pixel->jdx * v3d;

                v0focTmp[COMP_Y] = v0[COMP_Y] + pixel->jdy * v0d;
                v1focTmp[COMP_Y] = v1[COMP_Y] + pixel->jdy * v1d;
                v2focTmp[COMP_Y] = v2[COMP_Y] + pixel->jdy * v2d;
                v3focTmp[COMP_Y] = v3[COMP_Y] + pixel->jdy * v3d;

                v0focTmp[COMP_Z] = v0[COMP_Z];
                v1focTmp[COMP_Z] = v1[COMP_Z];
                v2focTmp[COMP_Z] = v2[COMP_Z];
                v3focTmp[COMP_Z] = v3[COMP_Z];

                v0 = v0focTmp;
                v1 = v1focTmp;
                v2 = v2focTmp;
                v3 = v3focTmp;
#endif

                // Check the orientation of the quad
                float a = rasterQuadOrientation(v0, v1, v2, v3, tinyEdges);
                if (a > 0) {
                    // Back face culling
                    if (!shouldDrawBack()) {
                        continue;
                    }

                    checkPixel(<);

                    v0 = vertices;
                    v1 = v0 + numVertexSamples;
                    v2 = v1 + udiv * numVertexSamples;
                    v3 = v2 + numVertexSamples;

                    drawPixelCheck();
                }
                else {
                    // Back face culling
                    if (!shouldDrawFront()) {
                        continue;
                    }

                    checkPixel(>);

                    v0 = vertices;
                    v1 = v0 + numVertexSamples;
                    v2 = v1 + udiv * numVertexSamples;
                    v3 = v2 + numVertexSamples;

                    drawPixelCheck();
                }
            }
            vertices += numVertexSamples;
        }
    }
}

#else

// Iterate over quads, discarding pixels
// --- No (significant) motion blur/depth of field

int i, j;
const int *bounds = grid->bounds;
const float *vertices = grid->vertices;
const int xres = sampleWidth - 1;
const int yres = sampleHeight - 1;
const int udiv = grid->udiv;
const int vdiv = grid->vdiv;
const int flags = grid->flags;

#ifdef STOCHASTIC_MOVING
const int qsbStep = grid->timeStrata << 2;
const int *qsbBase = grid->quadStratumBounds;
#endif

for (j = 0; j < vdiv; j++) {
#ifdef STOCHASTIC_MOVING
    for (i = 0; i < udiv; i++, bounds += 4, qsbBase += qsbStep, vertices += numVertexSamples) {
#else
    for (i = 0; i < udiv; i++, bounds += 4, vertices += numVertexSamples) {
#endif

        // Trivial rejects
        if (bounds[1] < left) {
            continue;
        }
        if (bounds[3] < top) {
            continue;
        }
        if (bounds[0] >= right) {
            continue;
        }
        if (bounds[2] >= bottom) {
            continue;
        }
        // Extract the quad corners
        const float *v0 = vertices;
        const float *v1 = vertices + numVertexSamples;
        const float *v2 = v1 + udiv * numVertexSamples;
        const float *v3 = v2 + numVertexSamples;
        (void)v0;
        (void)v3; // Suppress unused variable warnings in some compilation paths

        int xmin = bounds[0] - left; // Convert the bound into the current bucket
        int ymin = bounds[2] - top;
        int xmax = bounds[1] - left;
        int ymax = bounds[3] - top;

        // Clamp the bound in the current bucket
        if (0 > xmin) {
            xmin = 0;
        }
        if (0 > ymin) {
            ymin = 0;
        }
        if (xres < xmax) {
            xmax = xres;
        }
        if (yres < ymax) {
            ymax = yres;
        }

        // Per-quad bounds are now arc-expanded in insertGrid() for camera rotation,
        // so no full-bucket fallback is needed here.

        // The quad's collapsed edges, before any per-sample deformation
        const int tinyEdges = rasterQuadTinyEdges(v0, v1, v2, v3);
        const int waived = rasterQuadWaived(tinyEdges);

// Figure our if we have to do the slow rasterization
#ifdef STOCHASTIC_FOCAL_BLUR
#define SLOW_RASTER
#endif

#ifdef STOCHASTIC_MOVING
#ifndef SLOW_RASTER
#define SLOW_RASTER
#endif
#endif

// SLOW_RASTER means the quad has motion blur or depth of field
// In such a case, we need to deform the quad individually for each
// sample which makes the rasterization slower
#ifndef SLOW_RASTER

        // Do the fast rasterization

        // Check the orientation of the quad
        float a = rasterQuadOrientation(v0, v1, v2, v3, tinyEdges);
        if (a > 0) {

            // Back face culling
            if (!shouldDrawBack()) {
                continue;
            }

            // For each sample
            int x, y;
            for (y = ymin; y <= ymax; y++) {
                CPixel *pixel;

                for (pixel = fb[y] + xmin, x = xmin; x <= xmax; x++, pixel++) {

                    lodCheck();

                    checkPixel(<);

                    drawPixelCheck();
                }
            }
        }
        else {

            // Back face culling
            if (!shouldDrawFront()) {
                continue;
            }

            int x, y;
            for (y = ymin; y <= ymax; y++) {
                CPixel *pixel;

                for (pixel = fb[y] + xmin, x = xmin; x <= xmax; x++, pixel++) {

                    lodCheck();

                    checkPixel(>);

                    drawPixelCheck();
                }
            }
        }

#else

        // Do the slow rasterization

        int x, y;
        for (y = ymin; y <= ymax; y++) {
            CPixel *pixel;

            for (pixel = fb[y] + xmin, x = xmin; x <= xmax; x++, pixel++) {

                lodCheck();

#ifdef STOCHASTIC_MOVING
                // Cull against the quad's bound during this sample's own time
                // stratum (computed in insertGrid) before doing any per-sample
                // vertex deformation
                {
                    const int *qsb = qsbBase + (pixel->jtStratum << 2);
                    if ((x + left < qsb[0]) || (x + left > qsb[1]) || (y + top < qsb[2]) || (y + top > qsb[3])) {
                        continue;
                    }
                }
#endif

                const float *v0 = vertices;
                const float *v1 = vertices + numVertexSamples;
                const float *v2 = v1 + udiv * numVertexSamples;
                const float *v3 = v2 + numVertexSamples;
                (void)v0;
                (void)v3; // Suppress unused variable warnings in some compilation paths

#ifdef STOCHASTIC_FOCAL_BLUR
                const float v0d = v0[9];
                const float v1d = v1[9];
                const float v2d = v2[9];
                const float v3d = v3[9];
#endif

#ifdef STOCHASTIC_MOVING
                vector v0movTmp;
                vector v1movTmp;
                vector v2movTmp;
                vector v3movTmp;
#ifndef STOCHASTIC_FOCAL_BLUR
                // Pure-rotation fast path: leave the quad at its static t=0
                // position — checkPixel tests it against the pre-rotated sample
                if (!fp.camera.rotationOnly)
#endif
                {
                    if (fp.camera.hasRotation) {
                        // Camera rotation: LERP of raster-space positions traces a
                        // chord instead of the correct arc. Unproject each vertex to
                        // camera-space, apply slerp(I, relRotQ, jt) rotation (+ lerped
                        // translation), then re-project (rasterCameraMotionTransform,
                        // shared with insertGrid's bound computation).
                        // Vertex layout: [rasterX, rasterY, camZ,  Ci(3), Oi(3), CoC]
                        //                    0         1      2   3..5  6..8    9
                        const float jt = pixel->jt;
                        matrix Mjt;
                        openrender::motion::cameraRotationAt(Mjt, fp.camera.relRotQ, jt);
                        const float tx = jt * fp.camera.relTrans[0];
                        const float ty = jt * fp.camera.relTrans[1];
                        const float tz = jt * fp.camera.relTrans[2];

                        if (!rasterCameraMotionTransform(v0movTmp + COMP_X, v0movTmp + COMP_Y, v0movTmp + COMP_Z, v0, Mjt, tx, ty, tz, fp) ||
                            !rasterCameraMotionTransform(v1movTmp + COMP_X, v1movTmp + COMP_Y, v1movTmp + COMP_Z, v1, Mjt, tx, ty, tz, fp) ||
                            !rasterCameraMotionTransform(v2movTmp + COMP_X, v2movTmp + COMP_Y, v2movTmp + COMP_Z, v2, Mjt, tx, ty, tz, fp) ||
                            !rasterCameraMotionTransform(v3movTmp + COMP_X, v3movTmp + COMP_Y, v3movTmp + COMP_Z, v3, Mjt, tx, ty, tz, fp)) {
                            // A vertex landed at/behind the eye plane at this time
                            continue;
                        }
                    }
                    else {
                        interpolatev(v0movTmp, v0, v0 + displacement, pixel->jt);
                        interpolatev(v1movTmp, v1, v1 + displacement, pixel->jt);
                        interpolatev(v2movTmp, v2, v2 + displacement, pixel->jt);
                        interpolatev(v3movTmp, v3, v3 + displacement, pixel->jt);
                    }
                    v0 = v0movTmp;
                    v1 = v1movTmp;
                    v2 = v2movTmp;
                    v3 = v3movTmp;
                }
#endif

#ifdef STOCHASTIC_FOCAL_BLUR
                vector v0focTmp;
                vector v1focTmp;
                vector v2focTmp;
                vector v3focTmp;
                v0focTmp[COMP_X] = v0[COMP_X] + pixel->jdx * v0d;
                v1focTmp[COMP_X] = v1[COMP_X] + pixel->jdx * v1d;
                v2focTmp[COMP_X] = v2[COMP_X] + pixel->jdx * v2d;
                v3focTmp[COMP_X] = v3[COMP_X] + pixel->jdx * v3d;

                v0focTmp[COMP_Y] = v0[COMP_Y] + pixel->jdy * v0d;
                v1focTmp[COMP_Y] = v1[COMP_Y] + pixel->jdy * v1d;
                v2focTmp[COMP_Y] = v2[COMP_Y] + pixel->jdy * v2d;
                v3focTmp[COMP_Y] = v3[COMP_Y] + pixel->jdy * v3d;

                v0focTmp[COMP_Z] = v0[COMP_Z];
                v1focTmp[COMP_Z] = v1[COMP_Z];
                v2focTmp[COMP_Z] = v2[COMP_Z];
                v3focTmp[COMP_Z] = v3[COMP_Z];

                v0 = v0focTmp;
                v1 = v1focTmp;
                v2 = v2focTmp;
                v3 = v3focTmp;
#endif

                // Check the orientation of the quad
                float a = rasterQuadOrientation(v0, v1, v2, v3, tinyEdges);
                if (a > 0) {

                    // Back face culling
                    if (!shouldDrawBack()) {
                        continue;
                    }

                    checkPixel(<);

                    v0 = vertices;
                    v1 = v0 + numVertexSamples;
                    v2 = v1 + udiv * numVertexSamples;
                    v3 = v2 + numVertexSamples;

                    drawPixelCheck();
                }
                else {

                    // Back face culling
                    if (!shouldDrawFront()) {
                        continue;
                    }

                    checkPixel(>);

                    v0 = vertices;
                    v1 = v0 + numVertexSamples;
                    v2 = v1 + udiv * numVertexSamples;
                    v3 = v2 + numVertexSamples;

                    drawPixelCheck();
                }
            }
        }

#endif
    }

    vertices += numVertexSamples;
}

#endif

#undef SLOW_RASTER
#undef lodCheck
#undef drawPixelCheck
#undef drawPixel
#undef drawExtraSamples
#undef displacement
#ifdef STOCHASTIC_MOVING
#undef strataColorBase
#undef strataExtraBase
#undef strataSetup
#endif
#undef colorOpacityUpdate
#undef flatUV
#undef deferStore
#undef shouldDrawFront
#undef shouldDrawBack
#undef checkPixel
