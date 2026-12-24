/**
 * Project: openRender
 *
 * File: executeMisc.cpp
 *
 * Description:
 *   This file implements the functionality for executeMisc.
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

///////////////////////////////////////////////////////////////////////
//
//  File				:	executeMisc.cpp
//  Classes				:	-
//  Description			:	This file implements the main shader execution
//
////////////////////////////////////////////////////////////////////////
#include <float.h>
#include <math.h>

#include "attributes.h"
#include "bundles.h"
#include "common/global.h"
#include "common/memory.h"
#include "ri_config.h"
#include "shaderRefs.h"
#include "traceCalls.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////////////////////////////////
//
//	Misc. derivative functions
//
///////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Function				:	gridDifference
// Description			:	The u or v difference of a grid, skipping inactive lanes
// Return Value			:	-
// Comments				:	GitHub #61, grid half. A lane the lane tags mark inactive was not
//							written by the expression (it was evaluated in a block that switched
//							the lane off: the solar() block of raydistant.sl switches off the
//							lanes facing away from the light), so it holds stale memory. It is
//							never read: an active lane differences towards its active neighbours
//							only, central with two, one-sided with one (as at the grid edges),
//							and 0 with none; an inactive lane's own result is 0. A lane with no
//							inactive neighbour gets exactly the arithmetic of the unmasked code.
//							inv1 scales a one-sided difference and inv2 a central one (1 and 0.5
//							for the Du()/Dv() differences, 1/d and 1/(2d) for the derivatives).
template <int C>
static void gridDifference(float *dest, const float *src, const int *tags, int uVertices, int vVertices, bool alongU, double inv1, double inv2) {
    const int len = alongU ? uVertices : vVertices;
    const int lines = alongU ? vVertices : uVertices;
    const int step = alongU ? 1 : uVertices;
    const int lineStep = alongU ? uVertices : 1;

    for (int j = 0; j < lines; ++j) {
        for (int i = 0; i < len; ++i) {
            const int l = j * lineStep + i * step;
            float *res = dest + l * C;
            const float *cur = src + l * C;

            if (tags[l] != 0) {
                for (int c = 0; c < C; ++c)
                    res[c] = 0;
                continue;
            }

            const bool hasL = (i > 0) && (tags[l - step] == 0);
            const bool hasR = (i < len - 1) && (tags[l + step] == 0);
            const float *lo = cur - step * C;
            const float *hi = cur + step * C;

            for (int c = 0; c < C; ++c) {
                if (hasL && hasR)
                    res[c] = (float)(((double)hi[c] - (double)lo[c]) * inv2); // Central differencing
                else if (hasR)
                    res[c] = (float)(((double)hi[c] - (double)cur[c]) * inv1); // Forward differencing
                else if (hasL)
                    res[c] = (float)(((double)cur[c] - (double)lo[c]) * inv1); // Backward differencing
                else
                    res[c] = 0;
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	duFloat
// Description			:	Compute the u derivative
// Return Value			:	-
// Comments				:
void CShadingContext::duFloat(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Du executing on Points or Curves (note that curves are defined along v)
        case SHADING_0D:
        {
            for (int j = currentShadingState->numVertices; j > 0; --j) {
                *dest++ = 0;
            }
        } break;

        // Du executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            const float *u = currentShadingState->varying[VARIABLE_U];

            assert(uVertices >= 2);
            assert(vVertices >= 2);
            assert(u[1] > u[0]);

            // These values are constant accross a grid
            const double invDu1 = 1.0 / ((double)u[1] - (double)u[0]);
            const double invDu2 = 1.0 / (2.0 * ((double)u[1] - (double)u[0]));

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<1>(dest, src, currentShadingState->tags, uVertices, vVertices, true, invDu1, invDu2);
        } break;

        // Du executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices;
            float *ddest = dest + numRealVertices;
            const float *du = currentShadingState->varying[VARIABLE_DU];

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 0] != 0;

                assert(*du != 0);

                const float val = (float)(((double)(inactive ? src[0] : dsrc[0]) - (double)src[0]) / ((double)*du++));

                ddest[0] = val;
                ddest[1] = val;
                dest[0] = val;

                dest++;
                src++;
                ddest += 2;
                dsrc += 2;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	DuFloat
// Description			:	Compute the u differences
// Return Value			:	-
// Comments				:
void CShadingContext::DuFloat(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Du executing on Points or Curves (note that curves are defined along v)
        case SHADING_0D:
        {
            for (int j = currentShadingState->numVertices; j > 0; --j) {
                *dest++ = 0;
            }
        } break;

        // Du executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;

            assert(uVertices >= 2);
            assert(vVertices >= 2);

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<1>(dest, src, currentShadingState->tags, uVertices, vVertices, true, 1.0, 0.5);
        } break;

        // Du executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices;
            float *ddest = dest + numRealVertices;

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 0] != 0;

                const float val = (float)((double)(inactive ? src[0] : dsrc[0]) - (double)src[0]);

                ddest[0] = val;
                ddest[1] = val;
                dest[0] = val;

                dest++;
                src++;
                ddest += 2;
                dsrc += 2;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	dvFloat
// Description			:	Compute the v derivatives
// Return Value			:	-
// Comments				:
void CShadingContext::dvFloat(float *dest, const float *src) {

    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {
            for (int i = currentShadingState->numVertices; i > 0; --i) {
                *dest++ = 0;
            }
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            const float *v = currentShadingState->varying[VARIABLE_V];

            assert(uVertices >= 2);
            assert(vVertices >= 2);
            assert(v[uVertices] > v[0]);

            const double invDv1 = 1.0 / ((double)v[uVertices] - (double)v[0]);
            const double invDv2 = 1.0 / (2.0 * ((double)v[uVertices] - (double)v[0]));

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<1>(dest, src, currentShadingState->tags, uVertices, vVertices, false, invDv1, invDv2);
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices;
            float *ddest = dest + numRealVertices;
            const float *dv = currentShadingState->varying[VARIABLE_DV];

            assert(currentShadingState->numVertices == numRealVertices * 3);

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 1] != 0;

                assert(*dv != 0);

                const float val = (float)(((double)(inactive ? src[0] : dsrc[1]) - (double)src[0]) / ((double)*dv++));

                ddest[0] = val;
                ddest[1] = val;
                dest[0] = val;

                ++dest;
                ++src;
                ddest += 2;
                dsrc += 2;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	DvFloat
// Description			:	Compute the v differences
// Return Value			:	-
// Comments				:
void CShadingContext::DvFloat(float *dest, const float *src) {

    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {
            for (int i = currentShadingState->numVertices; i > 0; --i) {
                *dest++ = 0;
            }
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;

            assert(uVertices >= 2);
            assert(vVertices >= 2);

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<1>(dest, src, currentShadingState->tags, uVertices, vVertices, false, 1.0, 0.5);
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices;
            float *ddest = dest + numRealVertices;

            assert(currentShadingState->numVertices == numRealVertices * 3);

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 1] != 0;

                const float val = (float)((double)(inactive ? src[0] : dsrc[1]) - (double)src[0]);

                ddest[0] = val;
                ddest[1] = val;
                dest[0] = val;

                ++dest;
                ++src;
                ddest += 2;
                dsrc += 2;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	duVector
// Description			:	Compute the u derivative
// Return Value			:	-
// Comments				:
void CShadingContext::duVector(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Du executing on Points or Curves (note that curves are defined along v)
        case SHADING_0D:
        {
            for (int j = currentShadingState->numVertices; j > 0; --j) {
                initv(dest, 0);
                dest += 3;
            }
        } break;

        // Du executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            const float *u = currentShadingState->varying[VARIABLE_U];

            assert(uVertices >= 2);
            assert(vVertices >= 2);
            assert(u[1] > u[0]);

            // These values are constant accross a grid
            const double invDu1 = 1.0 / ((double)u[1] - (double)u[0]);
            const double invDu2 = 1.0 / (2.0 * ((double)u[1] - (double)u[0]));

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<3>(dest, src, currentShadingState->tags, uVertices, vVertices, true, invDu1, invDu2);
        } break;

        // Du executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices * 3;
            float *ddest = dest + numRealVertices * 3;
            const float *du = currentShadingState->varying[VARIABLE_DU];

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 0] != 0;

                assert(*du != 0);

                const double invDu = 1 / ((double)*du++);
                const float val0 = (float)(((double)(inactive ? src[0] : dsrc[0]) - (double)src[0]) * invDu);
                const float val1 = (float)(((double)(inactive ? src[1] : dsrc[1]) - (double)src[1]) * invDu);
                const float val2 = (float)(((double)(inactive ? src[2] : dsrc[2]) - (double)src[2]) * invDu);

                ddest[0] = val0;
                ddest[1] = val1;
                ddest[2] = val2;
                ddest[3] = val0;
                ddest[4] = val1;
                ddest[5] = val2;
                dest[0] = val0;
                dest[1] = val1;
                dest[2] = val2;

                assert(dotvv(dest, dest) >= 0);

                dest += 3;
                src += 3;
                ddest += 6;
                dsrc += 6;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	DuVector
// Description			:	Compute the u differences
// Return Value			:	-
// Comments				:
void CShadingContext::DuVector(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Du executing on Points or Curves (note that curves are defined along v)
        case SHADING_0D:
        {
            for (int j = currentShadingState->numVertices; j > 0; --j) {
                initv(dest, 0);
                dest += 3;
            }
        } break;

        // Du executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;

            assert(uVertices >= 2);
            assert(vVertices >= 2);

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<3>(dest, src, currentShadingState->tags, uVertices, vVertices, true, 1.0, 0.5);
        } break;

        // Du executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices * 3;
            float *ddest = dest + numRealVertices * 3;

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 0] != 0;

                const float val0 = (float)((double)(inactive ? src[0] : dsrc[0]) - (double)src[0]);
                const float val1 = (float)((double)(inactive ? src[1] : dsrc[1]) - (double)src[1]);
                const float val2 = (float)((double)(inactive ? src[2] : dsrc[2]) - (double)src[2]);

                ddest[0] = val0;
                ddest[1] = val1;
                ddest[2] = val2;
                ddest[3] = val0;
                ddest[4] = val1;
                ddest[5] = val2;
                dest[0] = val0;
                dest[1] = val1;
                dest[2] = val2;

                assert(dotvv(dest, dest) >= 0);

                dest += 3;
                src += 3;
                ddest += 6;
                dsrc += 6;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	dvVector
// Description			:	Compute the v derivative
// Return Value			:	-
// Comments				:
void CShadingContext::dvVector(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {
            for (int i = currentShadingState->numVertices; i > 0; --i) {
                initv(dest, 0);
                dest += 3;
            }
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            const float *v = currentShadingState->varying[VARIABLE_V];

            assert(uVertices >= 2);
            assert(vVertices >= 2);
            assert(v[uVertices] > v[0]);

            const double invDv1 = 1.0 / ((double)v[uVertices] - (double)v[0]);
            const double invDv2 = 1.0 / (2.0 * ((double)v[uVertices] - (double)v[0]));

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<3>(dest, src, currentShadingState->tags, uVertices, vVertices, false, invDv1, invDv2);
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices * 3;
            float *ddest = dest + numRealVertices * 3;
            const float *dv = currentShadingState->varying[VARIABLE_DV];

            assert(currentShadingState->numVertices == numRealVertices * 3);

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 1] != 0;

                assert(*dv > 0);

                const double invDv = 1 / ((double)*dv++);
                const float val0 = (float)(((double)(inactive ? src[0] : dsrc[3]) - (double)src[0]) * invDv);
                const float val1 = (float)(((double)(inactive ? src[1] : dsrc[4]) - (double)src[1]) * invDv);
                const float val2 = (float)(((double)(inactive ? src[2] : dsrc[5]) - (double)src[2]) * invDv);

                ddest[0] = val0;
                ddest[1] = val1;
                ddest[2] = val2;
                ddest[3] = val0;
                ddest[4] = val1;
                ddest[5] = val2;
                dest[0] = val0;
                dest[1] = val1;
                dest[2] = val2;

                dest += 3;
                src += 3;
                ddest += 6;
                dsrc += 6;
            }
        } break;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	DvVector
// Description			:	Compute the v differences
// Return Value			:	-
// Comments				:
void CShadingContext::DvVector(float *dest, const float *src) {
    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {
            for (int i = currentShadingState->numVertices; i > 0; --i) {
                initv(dest, 0);
                dest += 3;
            }
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;

            assert(uVertices >= 2);
            assert(vVertices >= 2);

            // Inactive lanes are never read (GitHub #61, see gridDifference)
            gridDifference<3>(dest, src, currentShadingState->tags, uVertices, vVertices, false, 1.0, 0.5);
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dsrc = src + numRealVertices * 3;
            float *ddest = dest + numRealVertices * 3;

            assert(currentShadingState->numVertices == numRealVertices * 3);

            for (int i = numRealVertices; i > 0; --i) {

                // A tail lane the lane tags mark inactive was not written by the expression (it was
                // evaluated in a block that switched the lane off), so it holds stale memory: the
                // real lane's derivative then ignores it and is 0 (the lane mirrors the real lane)
                const bool inactive = currentShadingState->tags[numRealVertices + 2 * (numRealVertices - i) + 1] != 0;

                const float val0 = (float)((double)(inactive ? src[0] : dsrc[3]) - (double)src[0]);
                const float val1 = (float)((double)(inactive ? src[1] : dsrc[4]) - (double)src[1]);
                const float val2 = (float)((double)(inactive ? src[2] : dsrc[5]) - (double)src[2]);

                ddest[0] = val0;
                ddest[1] = val1;
                ddest[2] = val2;
                ddest[3] = val0;
                ddest[4] = val1;
                ddest[5] = val2;
                dest[0] = val0;
                dest[1] = val1;
                dest[2] = val2;

                dest += 3;
                src += 3;
                ddest += 6;
                dsrc += 6;
            }
        } break;
    }
}

// Common code for trace transmission and trace reflection
// Note: we are including the cone angle tangent here because
// there's no point finely tesselating if we have a large coneangle blur
#define computeRayDifferentials                                                                     \
    const float lD = lengthv(rays->D);                                                              \
    const float da = ((lengthv(rays->dDdu) + lengthv(rays->dDdv)) * 0.5f + lD * tanConeAngle) / lD; \
    const float db = (lengthv(rays->dPdu) + lengthv(rays->dPdv)) * 0.5f;

// Should we be using only ray-orthogonal components?
/*
    vector t1,t2,nD;																				\
    mulvf(t1,rays->dDdu,dotvv(rays->dDdu,rays->D)/lD);												\
    subvv(t1,rays->dDdu,t1);																		\
    mulvf(t2,rays->dDdv,dotvv(rays->dDdv,rays->D)/lD);												\
    subvv(t2,rays->dDdv,t2);																		\
    const float	da	=	((lengthv(t1) + lengthv(t2))*0.5f + lD*tanConeAngle) / lD;	\
    const float	db	=	(lengthv(rays->dPdu) + lengthv(rays->dPdv))*0.5f;
*/

// Spec 039: the four jitter values (origin, then direction) come from the call's
// sub-stream (`keyedSub`; a location no call bound draws from a fixed sub-stream).
#define sampleRay(__from, __dir)                                          \
    vector tmp0, tmp1;                                                    \
    float jitter4[4];                                                     \
    drawJitter4(keyedSub, sampleIndex, jitter4);                          \
    mulvf(tmp0, rays->dPdu, (jitter4[0] - 0.5f) * rays->sampleBase);      \
    mulvf(tmp1, rays->dPdv, (jitter4[1] - 0.5f) * rays->sampleBase);      \
    addvv(__from, tmp0, tmp1);                                            \
    mulvf(tmp0, rays->dDdu, jitter4[2] - 0.5f);                           \
    mulvf(tmp1, rays->dDdv, jitter4[3] - 0.5f);                           \
    addvv(__dir, tmp0, tmp1);                                             \
    addvv(__dir, rays->D);                                                \
    keepOriginAbove(__from, rays->N, __dir);                              \
    addvv(__from, rays->P);

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	traceTransmission
// Description			:	Trace transmission rays
// Return Value			:	-
// Comments				:
void CShadingContext::traceTransmission(int numRays, CTraceLocation *rays, int probeOnly) {
    CTransmissionRay *interiorRayBase = nullptr, *cInteriorRay = nullptr;
    CTransmissionRay *exteriorRayBase, *cExteriorRay;
    CTransmissionRay **interiorRaysBase = nullptr, **exteriorRaysBase, **cInteriorRays = nullptr, **cExteriorRays;
    const CShadingScratch *scratch = &(currentShadingState->scratch);
    const int shootStep = rendererShootStep();
    int numInteriorRemaining = shootStep;
    int numExteriorRemaining = shootStep;
    CTransmissionBundle interiorBundle(*this), exteriorBundle(*this);

    // The volume shader of each side is the spawning surface's, as for trace() (spec 056, FR-001, FR-010); with none bound both are
    // null, every ray goes to the one bundle in the order of the starting tree (FR-016). No volume for a ray built inside a volume step.
    const CAttributes *cAttr = objectAttributes();
    const bool attachVolume = cAttr != nullptr && !currentShadingState->volumeSegment;
    CShaderInstance *interiorShader = attachVolume ? shaderInstanceOf(cAttr->interior()) : nullptr;
    CShaderInstance *exteriorShader = attachVolume ? shaderInstanceOf(cAttr->exterior()) : nullptr;

    // Set the ray label we're tracing
    // A shader can in principle hand a NULL string as "label"; it means the empty label, as the default does.
    exteriorBundle.label = scratch->traceParams.label != NULL ? scratch->traceParams.label : "";
    interiorBundle.label = exteriorBundle.label;

    // Allocate temp memory
    cExteriorRay = exteriorRayBase = (CTransmissionRay *)ralloc(shootStep * sizeof(CTransmissionRay), threadMemory);
    cExteriorRays = exteriorRaysBase = (CTransmissionRay **)ralloc(shootStep * sizeof(CTransmissionRay *), threadMemory);
    if (interiorShader != exteriorShader) {
        cInteriorRay = interiorRayBase = (CTransmissionRay *)ralloc(shootStep * sizeof(CTransmissionRay), threadMemory);
        cInteriorRays = interiorRaysBase = (CTransmissionRay **)ralloc(shootStep * sizeof(CTransmissionRay *), threadMemory);
    }

    // We are in shadow while the rays are traced. A ray's hit can run a shader (transmissionhitmode "shader"), and that shader can call
    // transmission() itself, so we may already be in shadow here: put the state back as it was, not as "outside"
    const int savedInShadow = inShadow;
    inShadow = TRUE;

    // Are we sampling the motion in the reflections?
    // (no object: no motion sampling, FR-027)
    const CAttributes *objectAttrs = objectAttributes();
    const int sampleMotion = objectAttrs != nullptr ? (objectAttrs->flags & ATTRIBUTES_FLAGS_SAMPLEMOTION) : 0;

    // For each ray
    for (int i = numRays; i > 0; --i, ++rays) {
        const int numSamples = rays->numSamples;
        const float coneAngle = rays->coneAngle;
        float tanValue = fabsf(tanf(coneAngle));
        float tanConeAngle;
        if (1.0f < tanValue) {
            tanConeAngle = 1.0f;
        }
        else {
            tanConeAngle = tanValue;
        }
        const float multiplier = 1 / (float)numSamples;

        // Compute the ray differentials
        computeRayDifferentials;

        // Clear the transmission
        initv(rays->C, 0, 0, 0);
        rays->t = 0;
        if (rays->suppressed) // GitHub #279: a point no camera hit needs: a miss, no ray
            continue;

        // Sample
        const openrender::sampling::SubstreamKey *keyedSub = rays->keyed ? &rays->sub : nullptr;
        for (int currentSample = numSamples; currentSample > 0; --currentSample) {
            const int sampleIndex = numSamples - currentSample;
            vector from, L, dir, rdir;

            // Sample the ray
            sampleRay(from, L);
            subvv(L, from);
            const float d = lengthv(L);
            mulvf(dir, L, 1 / d);

            // Sample a point in the cone
            drawCone(keyedSub, sampleIndex, rdir, dir, coneAngle, false);
            if (dotvv(rdir, rdir) > C_EPSILON) {
                const int isExterior = (dotvv(rdir, rays->sideN) > 0) || (interiorShader == exteriorShader);
                CTransmissionRay *cRay = isExterior ? cExteriorRay : cInteriorRay;

                movvv(cRay->dir, rdir);
                movvv(cRay->from, from);
                // These rays come from raw memory: set every field trace() reads
                cRay->cameraImportance = false;
                if (rays->keyed) {
                    cRay->depth = (uint16_t)(currentRayDepth + 1);
                    cRay->key = openrender::sampling::childKey(rays->key, cRay->depth, (uint16_t)rays->callSite, rays->occurrence, (uint32_t)sampleIndex);
                }
                else {
                    cRay->depth = 0;
                    cRay->key = openrender::sampling::SampleKey{};
                }
                float minDist;
                if (d < rays->maxDist) {
                    minDist = d;
                }
                else {
                    minDist = rays->maxDist;
                }
                cRay->t = minDist - rays->bias;
                cRay->tEnd = cRay->t; // A continuation past a transparent hit stops here (GitHub #153)
                // Spec 056: the segment starts at the origin and a miss ends at the destination (the same end point as tEnd: since #153 the
                // hider continues a ray to continuationLimit(), so a continued ray's t is tEnd, and segmentLimit keeps the step independent of that)
                cRay->segmentStart = 0;
                cRay->segmentLimit = cRay->t;
                cRay->tmin = rays->bias;
                if (sampleMotion)
                    cRay->time = (drawTime(keyedSub, sampleIndex) + currentSample - 1) * multiplier;
                else
                    cRay->time = rays->time;
                cRay->flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;
                cRay->dest = rays->C;
                cRay->multiplier = multiplier;
                cRay->da = da; // The ray differential
                cRay->db = db;

                // Are we shooting this ray for real?
                if (probeOnly) {

                    // No, just query an intersection. rays->t becomes the fraction of the samples that reached their end point:
                    // a hit sets cRay->object, and a miss leaves cRay->t finite too, so t says nothing about it (GitHub #169)
                    libshader::traceRay(*this, cRay, libshader::TraceKind::Visibility, exteriorBundle.label);
                    if (cRay->object == nullptr)
                        rays->t += multiplier;
                }
                else if (isExterior) {
                    *cExteriorRays++ = cRay;
                    cExteriorRay++;
                    if (--numExteriorRemaining == 0) {
                        numTransmissionRays += shootStep;
                        exteriorBundle.begin(shootStep, (CRay **)exteriorRaysBase, exteriorShader);
                        libshader::traceBundle(*this, &exteriorBundle, libshader::TraceKind::Transmission);
                        cExteriorRay = exteriorRayBase;
                        cExteriorRays = exteriorRaysBase;
                        numExteriorRemaining = shootStep;
                    }
                }
                else {
                    *cInteriorRays++ = cRay;
                    cInteriorRay++;
                    if (--numInteriorRemaining == 0) {
                        numTransmissionRays += shootStep;
                        interiorBundle.begin(shootStep, (CRay **)interiorRaysBase, interiorShader);
                        libshader::traceBundle(*this, &interiorBundle, libshader::TraceKind::Transmission);
                        cInteriorRay = interiorRayBase;
                        cInteriorRays = interiorRaysBase;
                        numInteriorRemaining = shootStep;
                    }
                }
            }
        }
    }

    // Finish the bundles
    if (numExteriorRemaining != shootStep) {
        numTransmissionRays += shootStep - numExteriorRemaining;
        exteriorBundle.begin(shootStep - numExteriorRemaining, (CRay **)exteriorRaysBase, exteriorShader);
        libshader::traceBundle(*this, &exteriorBundle, libshader::TraceKind::Transmission);
    }
    if (numInteriorRemaining != shootStep) {
        numTransmissionRays += shootStep - numInteriorRemaining;
        interiorBundle.begin(shootStep - numInteriorRemaining, (CRay **)interiorRaysBase, interiorShader);
        libshader::traceBundle(*this, &interiorBundle, libshader::TraceKind::Transmission);
    }

    inShadow = savedInShadow; // We're no longer in this shadow
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	traceReflection
// Description			:	Trace reflected rays
// Return Value			:	-
// Comments				:
void CShadingContext::traceReflection(int numRays, CTraceLocation *rays, int probeOnly) {
    CTraceRay *interiorRayBase = nullptr, *cInteriorRay = nullptr;
    CTraceRay *exteriorRayBase, *cExteriorRay;
    CTraceRay **interiorRaysBase = nullptr, **exteriorRaysBase, **cInteriorRays = nullptr, **cExteriorRays;
    const CShadingScratch *scratch = &(currentShadingState->scratch);
    const int shootStep = rendererShootStep();
    int numInteriorRemaining = shootStep;
    int numExteriorRemaining = shootStep;
    CTraceBundle interiorBundle(*this), exteriorBundle(*this);

    // Verify atmosphere shaders
    // (no object: no interior or exterior shader and no motion sampling, FR-027)
    const CAttributes *cAttr = objectAttributes();
    // (spec 056: the volume shader is the spawning surface's, never one for a ray built inside a volume step: FR-009)
    const bool attachVolume = cAttr != nullptr && !currentShadingState->volumeSegment;
    CShaderInstance *interiorShader = attachVolume ? shaderInstanceOf(cAttr->interior()) : nullptr;
    CShaderInstance *exteriorShader = attachVolume ? shaderInstanceOf(cAttr->exterior()) : nullptr;

    // Set the ray label
    // A shader can in principle hand a NULL string as "label"; it means the empty label, as the default does.
    exteriorBundle.label = scratch->traceParams.label != NULL ? scratch->traceParams.label : "";
    interiorBundle.label = exteriorBundle.label;

    // Allocate temp memory
    cExteriorRay = exteriorRayBase = (CTraceRay *)ralloc(shootStep * sizeof(CTraceRay), threadMemory);
    cExteriorRays = exteriorRaysBase = (CTraceRay **)ralloc(shootStep * sizeof(CTraceRay *), threadMemory);

    if (interiorShader != exteriorShader) {
        cInteriorRay = interiorRayBase = (CTraceRay *)ralloc(shootStep * sizeof(CTraceRay), threadMemory);
        cInteriorRays = interiorRaysBase = (CTraceRay **)ralloc(shootStep * sizeof(CTraceRay *), threadMemory);
    }

    // Are we sampling the motion in the reflections?
    const int sampleMotion = cAttr != nullptr ? (cAttr->flags & ATTRIBUTES_FLAGS_SAMPLEMOTION) : 0;

    // For each ray
    for (int i = numRays; i > 0; --i, ++rays) {
        const int numSamples = rays->numSamples;
        const float coneAngle = rays->coneAngle;
        float tanValue = fabsf(tanf(coneAngle));
        float tanConeAngle;
        if (1.0f < tanValue) {
            tanConeAngle = 1.0f;
        }
        else {
            tanConeAngle = tanValue;
        }
        const float multiplier = 1 / (float)numSamples;

        // Compute the ray differentials
        computeRayDifferentials;

        // Clear the reflection
        initv(rays->C, 0, 0, 0);
        rays->t = 0;
        if (rays->suppressed) // GitHub #279: a point no camera hit needs: a miss, no ray
            continue;

        // Sample
        const openrender::sampling::SubstreamKey *keyedSub = rays->keyed ? &rays->sub : nullptr;
        for (int currentSample = numSamples; currentSample > 0; --currentSample) {
            const int sampleIndex = numSamples - currentSample;
            vector from, D, dir;

            sampleRay(from, D);

            normalizev(D);

            drawCone(keyedSub, sampleIndex, dir, D, coneAngle, false);
            if (dotvv(dir, dir) > C_EPSILON) {
                CTraceRay *cRay;
                int isExterior = (dotvv(dir, rays->sideN) > 0) || (interiorShader == exteriorShader);

                if (isExterior)
                    cRay = cExteriorRay;
                else
                    cRay = cInteriorRay;

                movvv(cRay->dir, dir);
                movvv(cRay->from, from);
                // These rays come from raw memory: set every field trace() reads
                cRay->cameraImportance = false;
                if (rays->keyed) {
                    cRay->depth = (uint16_t)(currentRayDepth + 1);
                    cRay->key = openrender::sampling::childKey(rays->key, cRay->depth, (uint16_t)rays->callSite, rays->occurrence, (uint32_t)sampleIndex);
                }
                else {
                    cRay->depth = 0;
                    cRay->key = openrender::sampling::SampleKey{};
                }
                if (sampleMotion)
                    cRay->time = (drawTime(keyedSub, sampleIndex) + currentSample - 1) * multiplier;
                else
                    cRay->time = rays->time;
                cRay->t = C_INFINITY;
                cRay->segmentStart = 0; // Spec 056: the segment starts at the origin and a miss ends at the world bound's exit (trace() ignores maxdist)
                cRay->segmentLimit = C_INFINITY;
                cRay->tmin = rays->bias;
                cRay->flags = ATTRIBUTES_FLAGS_SPECULAR_VISIBLE;
                cRay->dest = rays->C;
                cRay->multiplier = multiplier;
                cRay->da = da;
                cRay->db = db;
                if (probeOnly) {

                    // No, just query an intersection and record the distance
                    libshader::traceRay(*this, cRay, libshader::TraceKind::Trace, exteriorBundle.label);
                    rays->t += cRay->t * multiplier;
                }
                else {
                    if (isExterior) {
                        *cExteriorRays++ = cRay;
                        cExteriorRay++;

                        if (--numExteriorRemaining == 0) {
                            numReflectionRays += shootStep;
                            exteriorBundle.begin(shootStep, (CRay **)exteriorRaysBase, exteriorShader);
                            libshader::traceBundle(*this, &exteriorBundle, libshader::TraceKind::Trace);
                            cExteriorRay = exteriorRayBase;
                            cExteriorRays = exteriorRaysBase;
                            numExteriorRemaining = shootStep;
                        }
                    }
                    else {
                        *cInteriorRays++ = cRay;
                        cInteriorRay++;

                        if (--numInteriorRemaining == 0) {
                            numReflectionRays += shootStep;
                            interiorBundle.begin(shootStep, (CRay **)interiorRaysBase, interiorShader);
                            libshader::traceBundle(*this, &interiorBundle, libshader::TraceKind::Trace);
                            cInteriorRay = interiorRayBase;
                            cInteriorRays = interiorRaysBase;
                            numInteriorRemaining = shootStep;
                        }
                    }
                }
            }
        }
    }

    // Finish the bundles
    if (numExteriorRemaining != shootStep) {
        numReflectionRays += shootStep - numExteriorRemaining;
        exteriorBundle.begin(shootStep - numExteriorRemaining, (CRay **)exteriorRaysBase, exteriorShader);
        libshader::traceBundle(*this, &exteriorBundle, libshader::TraceKind::Trace);
    }
    if (numInteriorRemaining != shootStep) {
        numReflectionRays += shootStep - numInteriorRemaining;
        interiorBundle.begin(shootStep - numInteriorRemaining, (CRay **)interiorRaysBase, interiorShader);
        libshader::traceBundle(*this, &interiorBundle, libshader::TraceKind::Trace);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	rayDiff
// Description			:	Compute the ray differentials
// Return Value			:	-
// Comments				:
float *CShadingContext::rayDiff(const float *from, const float *dir, const float *to) {

    // Allocate the return value
    const int numVertices = currentShadingState->numVertices;
    float *ab = (float *)ralloc(numVertices * 2 * sizeof(float), threadMemory);

    // Compute the direction vector if not already computed
    if (dir == NULL) {
        int i;

        float *D = (float *)ralloc(numVertices * 3 * sizeof(float), threadMemory);
        for (i = numVertices; i > 0; i--, D += 3, from += 3, to += 3)
            subvv(D, to, from);

        D -= numVertices * 3;
        from -= numVertices * 3;
        to -= numVertices * 3;
        dir = D;
    }

    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {

            // Set anyway
            for (int i = numVertices; i > 0; i--) {
                *ab++ = DEFAULT_RAY_DA;
                *ab++ = DEFAULT_RAY_DB;
            }

            return ab - numVertices * 2;
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            int i, j;

            for (j = 0; j < vVertices; j++) {
                for (i = 0; i < uVertices; i++) {

                    int ii;
                    if ((uVertices - 2) < i) {
                        ii = uVertices - 2;
                    }
                    else {
                        ii = i;
                    }
                    int jj;
                    if ((vVertices - 2) < j) {
                        jj = vVertices - 2;
                    }
                    else {
                        jj = j;
                    }

                    // The 4 corners of the current quad
                    const float *cFrom0 = from + jj * uVertices * 3 + ii * 3;
                    const float *cFrom1 = cFrom0 + 3;
                    const float *cFrom2 = cFrom0 + uVertices * 3;
                    const float *cFrom3 = cFrom2 + 3;

                    ab[0] = 0;
                    ab[1] = 0;

                    vector tmp;
                    subvv(tmp, cFrom1, cFrom0);
                    ab[1] += lengthv(tmp);
                    subvv(tmp, cFrom2, cFrom0);
                    ab[1] += lengthv(tmp);
                    subvv(tmp, cFrom1, cFrom3);
                    ab[1] += lengthv(tmp);
                    subvv(tmp, cFrom2, cFrom3);
                    ab[1] += lengthv(tmp);

                    // The directions at 4 corners of the quad
                    const float *cDir0 = dir + jj * uVertices * 3 + ii * 3;
                    const float *cDir1 = cDir0 + 3;
                    const float *cDir2 = cDir0 + uVertices * 3;
                    const float *cDir3 = cDir2 + 3;

                    float a = dotvv(cDir1, cDir0);
                    ab[0] += acosf(sqrtf(a * a / (dotvv(cDir0, cDir0) * dotvv(cDir1, cDir1) + C_EPSILON)));

                    a = dotvv(cDir2, cDir0);
                    ab[0] += acosf(sqrtf(a * a / (dotvv(cDir0, cDir0) * dotvv(cDir2, cDir2) + C_EPSILON)));

                    a = dotvv(cDir3, cDir1);
                    ab[0] += acosf(sqrtf(a * a / (dotvv(cDir3, cDir3) * dotvv(cDir1, cDir1) + C_EPSILON)));

                    a = dotvv(cDir2, cDir3);
                    ab[0] += acosf(sqrtf(a * a / (dotvv(cDir2, cDir2) * dotvv(cDir3, cDir3) + C_EPSILON)));

                    ab[0] *= 0.25f;
                    ab[1] *= 0.25f;

                    float clampedAb0;
                    float piHalf = ((float)C_PI) * 0.5f - C_EPSILON;
                    if (piHalf < ab[0]) {
                        clampedAb0 = piHalf;
                    }
                    else {
                        clampedAb0 = ab[0];
                    }
                    ab[0] = tanf(clampedAb0);
                    if (DEFAULT_RAY_DA < ab[0]) {
                        ab[0] = DEFAULT_RAY_DA;
                    }

                    // guard against bad differentials

                    if (ab[0] != ab[0])
                        ab[0] = DEFAULT_RAY_DA;

                    assert(ab[0] >= 0);
                    assert(ab[1] >= 0);

                    ab += 2;
                }
            }

            return ab - uVertices * vVertices * 2;
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dfrom = from + numRealVertices * 3;
            const float *ddir = dir + numRealVertices * 3;
            int i;

            assert(numVertices == numRealVertices * 3);

            for (i = numRealVertices; i > 0; i--) {
                vector tmp;

                ab[0] = 0;
                ab[1] = 0;

                subvv(tmp, dfrom, from);
                ab[1] += lengthv(tmp);
                subvv(tmp, dfrom + 3, from);
                ab[1] += lengthv(tmp);

                float a;
                a = dotvv(dir, ddir);
                ab[0] += acosf(sqrtf(a * a / (dotvv(dir, dir) * dotvv(ddir, ddir) + C_EPSILON)));
                a = dotvv(dir, ddir + 3);
                ab[0] += acosf(sqrtf(a * a / (dotvv(dir, dir) * dotvv(ddir + 3, ddir + 3) + C_EPSILON)));

                ab[0] *= 0.5f;
                ab[1] *= 0.5f;
                float clampedAb0_single;
                float piHalf_single = ((float)C_PI) * 0.5f - C_EPSILON;
                if (piHalf_single < ab[0]) {
                    clampedAb0_single = piHalf_single;
                }
                else {
                    clampedAb0_single = ab[0];
                }
                ab[0] = tanf(clampedAb0_single);
                if (DEFAULT_RAY_DA < ab[0]) {
                    ab[0] = DEFAULT_RAY_DA;
                }

                // guard against bad differentials

                if (ab[0] != ab[0])
                    ab[0] = DEFAULT_RAY_DA;

                assert(ab[0] >= 0);
                assert(ab[1] >= 0);

                ab += 2;
                from += 3;
                dir += 3;
                dfrom += 6;
                ddir += 6;
            }

            return ab - numRealVertices * 2;
        } break;
    }

    assert(FALSE);
    return NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	rayDiff
// Description			:	Compute the ray differentials
// Return Value			:	-
// Comments				:
float *CShadingContext::rayDiff(const float *from) {

    // Allocate the return value
    const int numVertices = currentShadingState->numVertices;
    float *b = (float *)ralloc(numVertices * sizeof(float), threadMemory);

    switch (currentShadingState->shadingDim) {

        // Dv executing on Points
        case SHADING_0D:
        {
            // Set anyway
            for (int i = numVertices; i > 0; i--) {
                *b++ = DEFAULT_RAY_DB;
            }

            return b - numVertices;
        } break;

        // Dv executing on a 2D grid
        case SHADING_2D_GRID:
        {
            const int uVertices = currentShadingState->numUvertices;
            const int vVertices = currentShadingState->numVvertices;
            int i, j;

            for (j = 0; j < vVertices; j++) {
                for (i = 0; i < uVertices; i++) {

                    int ii;
                    if ((uVertices - 2) < i) {
                        ii = uVertices - 2;
                    }
                    else {
                        ii = i;
                    }
                    int jj;
                    if ((vVertices - 2) < j) {
                        jj = vVertices - 2;
                    }
                    else {
                        jj = j;
                    }

                    // The 4 corners of the current quad
                    const float *cFrom0 = from + jj * uVertices * 3 + ii * 3;
                    const float *cFrom1 = cFrom0 + 3;
                    const float *cFrom2 = cFrom0 + uVertices * 3;
                    const float *cFrom3 = cFrom2 + 3;

                    b[0] = 0;

                    vector tmp;
                    subvv(tmp, cFrom1, cFrom0);
                    b[0] += lengthv(tmp);
                    subvv(tmp, cFrom2, cFrom0);
                    b[0] += lengthv(tmp);
                    subvv(tmp, cFrom1, cFrom3);
                    b[0] += lengthv(tmp);
                    subvv(tmp, cFrom2, cFrom3);
                    b[0] += lengthv(tmp);

                    b[0] *= 0.25f;
                    b++;
                }
            }

            return b - uVertices * vVertices;
        } break;

        // Dv executing on a 2D raytraced surface
        case SHADING_2D:
        {
            const int numRealVertices = currentShadingState->numRealVertices;
            const float *dfrom = from + numRealVertices * 3;
            int i;

            assert(numVertices == numRealVertices * 3);

            for (i = numRealVertices; i > 0; i--) {
                vector tmp;

                b[0] = 0;

                subvv(tmp, dfrom, from);
                b[0] += lengthv(tmp);
                subvv(tmp, dfrom + 3, from);
                b[0] += lengthv(tmp);
                b[0] *= 0.5f;

                b++;
                from += 3;
                dfrom += 6;
            }

            return b - numRealVertices;
        } break;
    }

    assert(FALSE);
    return NULL;
}
