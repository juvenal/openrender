/**
 * Project: openRender
 *
 * File: geometryFrame.h
 *
 * Description:
 *   The frame limits and constants that dicing and ray tessellation share (spec 031, FR-002). The renderer core
 *   builds the value once per frame from its own values (stored copies, never recomputed) and installs it until
 *   the end of the frame; Geometry reads it lock-free through geometryFrame(). With nothing installed every
 *   field is 0.
 *
 *   Validation: numThreads >= 1 and maxGridSize >= 1 whenever a frame is installed (asserted in debug at
 *   install). With nothing installed only raytracingFlags may be read (by CObject::raytraced(), which then
 *   answers false, as the renderer's own flags do outside a frame today); a debug build of the renderer
 *   reports once any other read with no frame installed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef GEOMETRYFRAME_H
#define GEOMETRYFRAME_H

#include "camera.h"  // openrender::LensModel (Graphics State)
#include "common/algebra.h"
#include "options.h" // OPTIONS_PROJECTION_*, OPTIONS_FLAGS_* (Graphics State)

///////////////////////////////////////////////////////////////////////
// Class				:	CGeometryFrame
// Description			:	The frame values Geometry reads
// Comments				:	A plain aggregate: value-initialise it to get the all-zero default
struct CGeometryFrame {
        int numThreads, maxGridSize, maxEyeSplits;
        unsigned int flags;           // OPTIONS_FLAGS_MOTIONBLUR, OPTIONS_FLAGS_FOCALBLUR, ...
        unsigned int raytracingFlags; // the attribute flags that make an object raytraced
        int projection;               // an EProjectionType value
        float imagePlane, dPixeldx, dPixeldy, pixelLeft, pixelTop, clipMin;
        openrender::LensModel lens; // the frame's lens: the circle of confusion the dicing heuristic reads

        // The four side planes of the viewing frustum (spec 054, plan Q18): the coefficients of the renderer core's clipping plane equations, copied
        // by the core in beginFrame() after beginClipping(). Read by inFrustum() below.
        float leftX, leftZ, leftD;
        float rightX, rightZ, rightD;
        float topY, topZ, topD;
        float bottomY, bottomZ, bottomD;
};

void installGeometryFrame(const CGeometryFrame *frame); // the renderer core; nullptr uninstalls
const CGeometryFrame &geometryFrame();                  // never null: the installed value or the zero default

// The attribute flags that make an object raytraced: the installed frame's, or 0 with none installed. The one
// read that is allowed outside a frame (CObject::raytraced()).
unsigned int geometryFrameRaytracingFlags();

// camera2pixels() of renderer.h over the frame's copies: the same expression, character for character
inline void camera2pixels(const CGeometryFrame &f, int n, float *P) {
    if (f.projection == OPTIONS_PROJECTION_PERSPECTIVE) {
        for (; n > 0; n--, P += 3) {
            P[COMP_X] = (f.imagePlane * P[COMP_X] / P[COMP_Z] - f.pixelLeft) * f.dPixeldx;
            P[COMP_Y] = (f.imagePlane * P[COMP_Y] / P[COMP_Z] - f.pixelTop) * f.dPixeldy;
        }
    }
    else {
        for (; n > 0; n--, P += 3) {
            P[COMP_X] = (P[COMP_X] - f.pixelLeft) * f.dPixeldx;
            P[COMP_Y] = (P[COMP_Y] - f.pixelTop) * f.dPixeldy;
        }
    }
}

// Is the camera-space box in the viewing frustum? The core's inFrustrum(bmin, bmax) of rendererClipping.cpp over the frame's copies of the plane
// equations, operator for operator (spec 054; Geometry_FrustumEquivalence compares the two). TRUE when some corner of the box is on the inner side
// of each of the four planes.
inline int inFrustum(const CGeometryFrame &f, const float *bmin, const float *bmax) {
    vector corners[8];
    int i;

    initv(corners[0], bmin[COMP_X], bmin[COMP_Y], bmin[COMP_Z]);
    initv(corners[1], bmin[COMP_X], bmax[COMP_Y], bmin[COMP_Z]);
    initv(corners[2], bmin[COMP_X], bmax[COMP_Y], bmax[COMP_Z]);
    initv(corners[3], bmin[COMP_X], bmin[COMP_Y], bmax[COMP_Z]);
    initv(corners[4], bmax[COMP_X], bmin[COMP_Y], bmin[COMP_Z]);
    initv(corners[5], bmax[COMP_X], bmax[COMP_Y], bmin[COMP_Z]);
    initv(corners[6], bmax[COMP_X], bmax[COMP_Y], bmax[COMP_Z]);
    initv(corners[7], bmax[COMP_X], bmin[COMP_Y], bmax[COMP_Z]);

    // Check against the left bounding plane
    for (i = 0; i < 8; i++) {
        const float *corner = corners[i];

        if ((corner[COMP_X] * f.leftX + corner[COMP_Z] * f.leftZ + f.leftD) > 0) {
            break;
        }
    }

    if (i == 8)
        return FALSE;

    // Check against the right bounding plane
    for (i = 0; i < 8; i++) {
        const float *corner = corners[i];

        if ((corner[COMP_X] * f.rightX + corner[COMP_Z] * f.rightZ + f.rightD) > 0) {
            break;
        }
    }

    if (i == 8)
        return FALSE;

    // Check against the top bounding plane
    for (i = 0; i < 8; i++) {
        const float *corner = corners[i];

        if ((corner[COMP_Y] * f.topY + corner[COMP_Z] * f.topZ + f.topD) > 0) {
            break;
        }
    }

    if (i == 8)
        return FALSE;

    // Check against the bottom bounding plane
    for (i = 0; i < 8; i++) {
        const float *corner = corners[i];

        if ((corner[COMP_Y] * f.bottomY + corner[COMP_Z] * f.bottomZ + f.bottomD) > 0) {
            break;
        }
    }

    if (i == 8)
        return FALSE;

    return TRUE;
}

#endif
