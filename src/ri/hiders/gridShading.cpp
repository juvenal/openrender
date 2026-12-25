/**
 * Project: openRender
 *
 * File: gridShading.cpp
 *
 * Description:
 *   CHider::shadeGridVertices (spec 054, contracts/cell-shading.md section 1): the one function that writes a grid's vertex parameters and shades
 *   them, shared by REYES (CReyes::shadeGrid) and the raytrace cell shader, and the grid-shade observer test seam (data-model.md section 7).
 *   References no CRenderer symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <atomic>

#include "common/rendererc.h"
#include "frameShadingTime.h"
#include "hider.h"
#include "object.h"
#include "patchLayout.h"

namespace {
    std::atomic<void (*)(const CGridShadeReport &)> gridShadeObserver{nullptr};
}

void setGridShadeObserver(void (*observer)(const CGridShadeReport &)) {
    gridShadeObserver.store(observer, std::memory_order_release);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	shadeGridVertices
// Description			:	Write a grid's vertex parameters and shade (or displace, or probe) them
// Return Value			:	-
// Comments				:	The stores are the ones CReyes::shadeGrid made inline before spec 054, in the same order, so a REYES image is
//							byte for byte what it was (CellShade_ReyesByteIdentical)
void CHider::shadeGridVertices(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, float time, unsigned int usedParameters, int displaceOnly, const std::function<void()> &afterParameters) {
    float **varying = context.currentShadingState->varying;
    float *u = varying[VARIABLE_U];
    float *v = varying[VARIABLE_V];
    float *t = varying[VARIABLE_TIME];

    for (int j = 0; j <= vdiv; j++) {
        const float cv = gridParam(vmin, vmax, vdiv, j);
        for (int i = 0; i <= udiv; i++) {
            *u++ = gridParam(umin, umax, udiv, i);
            *v++ = cv;
            *t++ = time;
        }
    }

    if (afterParameters)
        afterParameters();

    CShadingState *shadingState = context.currentShadingState;
    shadingState->traceSuppressed = gridTraceSuppress; // GitHub #279: null for every grid REYES shades
    shadingState->numTraceSuppressed = 0;
    shadingState->maskSensitive = FALSE;
    shadeSurface(surface, udiv + 1, vdiv + 1, SHADING_2D_GRID, usedParameters, displaceOnly, displaceOnly ? libshader::BatchOrigin::Displacement : libshader::BatchOrigin::CameraVisibility);
    lastTraceSuppressed = shadingState->numTraceSuppressed;
    lastMaskSensitive = shadingState->maskSensitive != FALSE;
    shadingState->traceSuppressed = nullptr;
    shadingState->numTraceSuppressed = 0;

    if (displaceOnly == FALSE) {
        if (void (*observer)(const CGridShadeReport &) = gridShadeObserver.load(std::memory_order_acquire)) {
            CGridShadeReport report;
            report.surface = surface;
            report.umin = umin;
            report.umax = umax;
            report.vmin = vmin;
            report.vmax = vmax;
            report.udiv = udiv;
            report.vdiv = vdiv;
            report.time = time;
            report.varying = context.currentShadingState->varying;
            report.rasterizes = rasterizes();
            observer(report);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	shadeGridStratum
// Description			:	Shade a grid at one time stratum (spec 054, data-model.md section 6)
// Return Value			:	-
// Comments				:	What CCellShader::ensure did inline in Phase 4, moved here so that REYES's strata shade through the same code
void CHider::shadeGridStratum(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, int timeIndex, bool moves) {
    unsigned int parameters = PARAMETER_P;
    if (timeIndex == 0)
        parameters |= PARAMETER_BEGIN_SAMPLE;
    else if (timeIndex == openrender::kFrameTimeStrata && moves)
        parameters |= PARAMETER_END_SAMPLE; // only a moving object has an end-of-shutter sample (a static one has no second key frame: REYES asks only when RASTER_MOVING)
    const float time = (float)timeIndex / (float)openrender::kFrameTimeStrata;

    if (timeIndex == 0) {
        shadeGridVertices(surface, udiv, vdiv, umin, umax, vmin, vmax, 0.0f, parameters, FALSE);
        return;
    }

    const int numVertices = (udiv + 1) * (vdiv + 1);
    const openrender::sampling::CSamplingConfig &sampling = context.samplingConfig();
    CShadingState *state = context.currentShadingState;
    shadeGridVertices(surface, udiv, vdiv, umin, umax, vmin, vmax, time, parameters, FALSE, [&]() {
        // The vertex parameters are written: the keys are the hider's (the shading takes them as a ray hit's, pointKeysFromRays)
        const float *u = state->varying[VARIABLE_U];
        const float *v = state->varying[VARIABLE_V];
        for (int j = 0; j < numVertices; j++)
            state->pointKeys[j] = openrender::sampling::cellKey(surface->stableId, u[j], v[j], (uint32_t)timeIndex, sampling.frame, sampling.seed);
        state->batchKey = openrender::sampling::detail::mix(openrender::sampling::cellKey(surface->stableId, u[0], v[0], (uint32_t)timeIndex, sampling.frame, sampling.seed).full,
                                                             0xBA7C4ull, (uint64_t)timeIndex);
        state->pointKeysFromRays = TRUE;
    });
    state->pointKeysFromRays = FALSE;
}
