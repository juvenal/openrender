/**
 * Project: openRender
 *
 * File: zbuffer.h
 *
 * Description:
 *   This file defines the interface for zbuffer.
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
//  File				:	zbuffer.h
//  Classes				:	CZbuffer
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef ZBUFFER_H
#define ZBUFFER_H

#include "common/global.h"
#include "occlusion.h"
#include "rasterTie.h"
#include "reyes.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Description			:	This is the zbuffer hider (a scanline renderer)
// Comments				:
class CZbuffer : public CReyes, public COcclusionCuller {
    public:
        CZbuffer(int thread, const CHiderPeers &peers);
        ~CZbuffer();

        // The functions inherited from the CReyes
        void rasterBegin(int, int, int, int, int);
        void rasterDrawPrimitives(CRasterGrid *);
        void rasterEnd(float *, int);

    protected:
        bool shadesOverShutter() const { return false; } // (an override: the class marks none of its overrides) zbuffer shades at time 0 in every frame (RQ5)

        int probeArea(int *xbound, int *ybound, int bw, int bh, int bl, int bt, float zmin) {
            return probeRect(xbound, ybound, bw, bh, bl, bt, zmin);
        }

    private:
        // The local variables
        int totalWidth, totalHeight;
        float **fb; // The sample buffer
        // Spec 042 (D20): in a direct bucket the material reference of every sample position (totalWidth x totalHeight, row-major, null for a position whose nearest sample is not a deferred
        // grid's); the sample keys are CReyes's
        std::vector<CDeferredRef *> deferredRefs;
        void collectDeferred(std::vector<struct SResolveItem> &items);
        int top, left, bottom, right;
        int width, height;
        int sampleWidth, sampleHeight;
};

#endif
