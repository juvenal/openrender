/**
 * Project: openRender
 *
 * File: spaceCursor.h
 *
 * Description:
 *   A coordinate system read at each point's shutter fraction (GitHub #278). The renderer answers a system that moves with its two
 *   keys (the shutter-open `from`/`to` and the shutter-close `from1`/`to1`, services 2.7.0); the cursor blends them for the point
 *   being shaded, with the model of Geometry's atTime (key0 * (1 - t) + key1 * t, in float), and takes the inverse for `to`.
 *   A system that does not move, or a point at t == 0, gets the renderer's own pointers back, so a frame with no moving space
 *   reads exactly what it read before.
 *
 *   The last time answered is cached: a grid or a time stratum has one time for every point and blends once.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SPACECURSOR_H
#define SPACECURSOR_H

#include "common/algebra.h"

class CSpaceCursor {
    public:
        CSpaceCursor() = default;
        CSpaceCursor(const CSpaceCursor &) = delete; // the synthesized key lives in keyScratch
        CSpaceCursor &operator=(const CSpaceCursor &) = delete;

        // True when the system has a second key and the points have times: from(i)/to(i) may differ from the shutter-open matrices
        bool moving = false;

        // Forget the cached blends (a cursor that is given new keys)
        void reset() { fromAt = toAt = -1.0f; }

        // The matrices of the point i (the vertex index of the shading call)
        const float *from(int i) {
            const float t = fraction[i];
            if (t == 0.0f)
                return from0;
            blend(t);
            return mFrom;
        }
        const float *to(int i) {
            const float t = fraction[i];
            if (t == 0.0f)
                return to0;
            if (t != toAt) {
                blend(t);
                if (invertm(mTo, mFrom) != 0)
                    movmm(mTo, to0); // a singular blend: keep the shutter-open inverse
                toAt = t;
            }
            return mTo;
        }

        // Set by CShadingContext::findCoordinateSystem from the renderer's answer
        const float *from0 = nullptr, *to0 = nullptr;
        const float *from1 = nullptr, *to1 = nullptr;
        const float *fraction = nullptr; // the 0..1 shutter fraction of each vertex
        float keyScratch[32];            // the renderer's scratch for a synthesized key 1 (MatrixRequest::scratch)

    private:
        void blend(float t) {
            if (t == fromAt)
                return;
            for (int k = 0; k < 16; ++k)
                mFrom[k] = from0[k] * (1.0f - t) + from1[k] * t;
            fromAt = t;
        }

        float mFrom[16], mTo[16];
        float fromAt = -1.0f, toAt = -1.0f; // the time mFrom and mTo hold (-1: none; the fractions are not negative)
};

#endif
