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
#include "hider.h"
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

    shadeSurface(surface, udiv + 1, vdiv + 1, SHADING_2D_GRID, usedParameters, displaceOnly);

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
