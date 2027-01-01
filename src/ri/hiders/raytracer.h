/**
 * Project: openRender
 *
 * File: raytracer.h
 *
 * Description:
 *   This file defines the interface for raytracer.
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
//  File				:	raytracer.h
//  Classes				:	CRaytracer
//							and helper classes
//  Description			:	The raytracer hider
//
////////////////////////////////////////////////////////////////////////
#ifndef RAYTRACER_H
#define RAYTRACER_H

#include <memory>
#include <vector>

#include "camera.h"
#include "cellShading.h"
#include "common/global.h"
#include "compositor.h"
#include "hider.h"
#include "object.h"
#include "options.h"
#include "shading.h"

///////////////////////////////////////////////////////////////////////
// Struct				:	CBufferedNonCompSample
// Description			:	One hit's opacity + extra-channel snapshot,
//							held until a ray's whole continuation chain is
//							known. CStochastic knows `pixelHasMatte` for the
//							whole pixel before it ever walks the fragment
//							list (the fragment list is fully built first);
//							the raytracer discovers hits progressively, so
//							compositeNonComp() can't be resolved per-depth --
//							a later hit can be matte when an earlier one
//							wasn't, which retroactively changes which
//							threshold formula the earlier hit should have
//							used (see stochastic.cpp:534-596).
class CBufferedNonCompSample {
    public:
        vector opacity;
        std::vector<float> extra;
};

///////////////////////////////////////////////////////////////////////
// Struct				:	CDepthCandidate
// Description			:	One hit's (z, opacity) pair, buffered across a
//							ray's whole continuation chain so
//							CCompositor::evaluateDepth can walk the complete
//							front-to-back candidate list once the chain is
//							known to have stopped (spec
//							008-hider-parity-convergence, S3/T042) -- mirrors
//							a reyes CFragment list's role in
//							CStochastic::rasterEnd's depth-filter resolution.
// Comments				:	Buffered unconditionally, unlike
//							CBufferedNonCompSample above (which is gated on
//							numExtraNonCompChannels > 0 and stops once
//							latched): the z channel is always output
//							regardless of whether any non-comp AOVs were
//							requested, and Mid mode's second-candidate search
//							needs the full list even after a first candidate
//							has already passed threshold.
class CDepthCandidate {
    public:
        float z;
        vector opacity;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Description			:	Encapsulates a primary camera ray
// Comments				:	`acc` replaces the old color/opacity/ropacity
//							trio (spec 008-hider-parity-convergence, R3/T032)
//							-- it survives across postShade() calls at
//							increasing continuation depth, matching
//							CCompositor's contract. `pendingNonComp` buffers
//							one CBufferedNonCompSample per hit so
//							compositeNonComp() can be resolved once the whole
//							chain is known (see CBufferedNonCompSample);
//							`nonCompLatched` short-circuits that resolution
//							once a sample has latched. `pendingDepth` is the
//							analogous always-on buffer feeding
//							CCompositor::evaluateDepth (see CDepthCandidate).
//							`depthProbe` marks a midpoint-depth ray whose
//							chain stopped on an opaque hit: its depth waits
//							for a depth-only probe past that hit (see
//							CRaytracer::probeDepth).
class CPrimaryRay : public CRay {
    public:
        CompositeAccumulator acc;
        std::vector<CBufferedNonCompSample> pendingNonComp;
        std::vector<CDepthCandidate> pendingDepth;
        bool nonCompLatched;
        bool depthProbe;
        float *samples;     // The extra samples that need to be saved
        float x, y;         // The x,y location of the ray on the screen (pixels, from the rendered window)
        float xAbs, yAbs;   // The same location in the full image's pixels (spec 039, T117): the
                            // projection uses it, so a crop projects as the full frame does
        float lensU, lensV; // The camera lens point (spec 039, the lens slot), carried
                            // from sample() to computeSamples(), which offsets the
                            // ray origin by it when depth of field is on.
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Description			:	Defines a raytracer
// Comments				:
class CPrimaryBundle : public CRayBundle {
    public:
        CPrimaryBundle(int, int, int, const int *, int, const float *);
        ~CPrimaryBundle();

        int postTraceAction();
        void postShade(int nr, CRay **r, float **varyings);
        void postShade(int nr, CRay **r);
        void post();

        CPrimaryRay *rayBase;  // The ray memory
        int maxPrimaryRays;          // The maximum number of primary rays
        int numExtraChannels;        // The number of extra channels
        int numExtraSamples;         // The number of extra samples
        const int *sampleOrder;      // The order of the extra samples
        const float *sampleDefaults; // The defaults for the extra samples
        float *allSamples;           // The memory area for all the samples
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Description			:	Defines a raytracer
// Comments				:
class CRaytracer : public CHider {
    public:
        // The camera is the frame's (spec 028): every primary ray comes from it. It outlives the context.
        CRaytracer(int thread, const openrender::ICamera &camera);
        virtual ~CRaytracer();


        // The main hider interface
        void renderingLoop() override;

        // The frame's cell shader, shared by every raytrace thread (spec 054): camera hits are shaded through it when the frame asks for cells
        // setLayout: this is the frame's first hider, which gives the shader the channel layout
        void attachCellShader(const std::shared_ptr<CCellShader> &shader, bool setLayout);

    protected:
        // Sampling functions
        void sample(int, int, int, int);
        void computeSamples(CPrimaryRay *, int);
        void probeDepth(CPrimaryRay *, int);
        void splatSamples(CPrimaryRay *, int, int, int, int, int);

        CPrimaryBundle primaryBundle;
        std::shared_ptr<CCellShader> cellShaderOwner; // the last raytrace hider of the frame to go deletes it, in endFrame, before the surfaces

        const openrender::ICamera &camera; // The frame's camera

        float *fbContribution;
        float *fbPixels;

        // Some stats
        int numRaytraceRays;
};

#endif
