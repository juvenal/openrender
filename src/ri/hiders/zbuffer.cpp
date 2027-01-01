/**
 * Project: openRender
 *
 * File: zbuffer.cpp
 *
 * Description:
 *   This file implements the functionality for zbuffer.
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
//  File				:	zbuffer.cpp
//  Classes				:	CZbuffer
//  Description			:	The cheap simple rasterizer
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include "common/memory.h"
#include "hiderAbi.hpp"
#include "hiderFrameValue.h"
#include "hiderRegistry.h"
#include "pixelFilter.h"
#include "rasterEdge.h"
#include "sampler.h"
#include "state/frameParams.h"
#include <unordered_set>
#include "zbuffer.h"
#include "treeField.h"
#include "visibilitySamples.h"

///////////////////////////////////////////////////////////////////////
//	Sample	0	->	z
//	Sample	1	->	r
//	Sample	2	->	g
//	Sample	3	->	b
//	Samples	4-6	->	the key of the fragment that owns the sample (CTieKey, rasterTie.h)

#define SAMPLES_PER_PIXEL 8 // Four, then the tie key (rasterTie.h) in three more floats, then the matte flag (GitHub #367)

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	CZbuffer
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CZbuffer::CZbuffer(int thread, const CHiderPeers &peers) : CReyes(thread, peers), COcclusionCuller() {
    int i;
    const openrender::FrameParams &fp = openrender::frameParams();

    totalWidth = hiderFrameValue().bucketWidth * fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    totalHeight = hiderFrameValue().bucketHeight * fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;

    // Allocate the framebuffer (globalArena is checkpointed)
    fb = (float **)ralloc(totalHeight * sizeof(float *), globalArena);
    for (i = 0; i < totalHeight; i++) {
        fb[i] = (float *)ralloc(totalWidth * SAMPLES_PER_PIXEL * sizeof(float), globalArena);
    }

    // Initialize the occlusion culler
    int cullerSize;
    if (totalHeight > totalWidth) {
        cullerSize = totalHeight;
    }
    else {
        cullerSize = totalWidth;
    }
    initCuller(cullerSize, &maxDepth);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	~CZbuffer
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CZbuffer::~CZbuffer() {

    // Framebuffer is allocated from the frame memory
}

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	rasterBegin
// Description			:	Init the framebuffer
// Return Value			:	-
// Comments				:	Thread safe
void CZbuffer::rasterBegin(int w, int h, int l, int t, int /*nullBucket*/) {
    int i, j;
    const openrender::FrameParams &fp = openrender::frameParams();

    // Set the digits
    width = w;
    height = h;
    left = l;
    top = t;
    sampleWidth = width * fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    sampleHeight = height * fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;
    right = left + sampleWidth;
    bottom = top + sampleHeight;

    assert(sampleWidth <= totalWidth);
    assert(sampleHeight <= totalHeight);

    assert(width <= hiderFrameValue().bucketWidth);
    assert(height <= hiderFrameValue().bucketHeight);
    assert(sampleWidth <= totalWidth);
    assert(sampleHeight <= totalHeight);

    // Spec 042 (D20): a bucket of a frame whose integrator renders writes a material reference for every sample it draws (a deep shadow render is reyes's alone: this hider does not
    // provide deep-shadow-output, so no bucket of it is one). Zbuffer draws its samples
    // at fixed centres, so the key of a position is the camera sample's key at the position's absolute subpixel coordinates (the same one reyes and the raytracer take)
    directBucket = integratorRenders();
    deferredUsed = 0;
    if (directBucket) {
        sampleKeys.resize((size_t)totalWidth * (size_t)totalHeight);
        deferredRefs.assign((size_t)totalWidth * (size_t)totalHeight, nullptr);
        const openrender::sampling::CSamplingConfig &samplingCfg = context.samplingConfig();
        for (i = 0; i < sampleHeight; i++)
            for (j = 0; j < sampleWidth; j++)
                sampleKeys[(size_t)i * totalWidth + j] =
                    CSampler::cameraSample(samplingCfg, context.cameraSeeds(), CSampler::reyesAbsSub(left + samplingCfg.originX * samplingCfg.nx, j),
                                           CSampler::reyesAbsSub(top + samplingCfg.originY * samplingCfg.ny, i), false)
                        .key;
    }

    // Clear the framebuffer
    initToZero();
    for (i = 0; i < sampleHeight; i++) {
        float *cLine = fb[i];

        for (j = 0; j < sampleWidth; j++) {
            COcclusionNode *cNode;

            cLine[0] = hiderFrameValue().clipMax;         // z
            cLine[1] = 0;                          // r
            cLine[2] = 0;                          // g
            cLine[3] = 0;                          // b
            storeTieKey(cLine + 4, CTieKey{0, 0}); // tie key: nothing wins a tie against an empty sample
            cLine[7] = 0;                          // matte flag
            cLine += SAMPLES_PER_PIXEL;

            // Set the occlusion cache entry
            cNode = getNode(j, i);
            cNode->zmax = hiderFrameValue().clipMax;
        }
    }
    resetHierarchy();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	rasterDrawTriangles
// Description			:	Draw rectangles
// Return Value			:	-
// Comments				:	Thread safe
void CZbuffer::rasterDrawPrimitives(CRasterGrid *grid) {
    const openrender::FrameParams &fp = openrender::frameParams();

    // Draw the suckers one by one
    if (grid->flags & RASTER_POINT) {
#include "zbufferPoint.h"
    }
    else {
#include "zbufferQuad.h"
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	collectDeferred
// Description			:	Collect the bucket's deferred samples as the items of the resolve (spec 042, D20)
// Return Value			:	-
// Comments				:	One opaque sample per position: its colour (sample[1..3]) is the lit radiance the integrator returns for the sample's reference. There is no opacity, no extra sample
//							and no transparent layer here (zbuffer draws the nearest surface only)
void CZbuffer::collectDeferred(std::vector<SResolveItem> &items) {
    const DeferredObserver observer = deferredObserver();
    std::unordered_set<const void *> pinned;
    if (observer != nullptr)
        pinned.insert(pinnedGrids.begin(), pinnedGrids.end());

    for (int y = 0; y < sampleHeight; y++) {
        for (int x = 0; x < sampleWidth; x++) {
            float *sample = &fb[y][x * SAMPLES_PER_PIXEL];
            if (sample[0] == hiderFrameValue().clipMax)
                continue;
            deferredReport.fragments++;
            CDeferredRef *ref = deferredRefs[(size_t)y * totalWidth + x];
            if (ref == nullptr) {
                deferredReport.nullRefs++;
                continue;
            }
            if (observer != nullptr && pinned.find(ref->grid) == pinned.end()) {
                deferredReport.stale++;
                continue;
            }
            const CRasterGrid *grid = ref->grid;
            const int udiv1 = grid->udiv + 1;
            const bool point = (grid->flags & RASTER_POINT) != 0;

            SResolveItem item;
            item.field = grid->treeField;
            item.object = grid->object;
            item.group = grid;
            item.corner[0] = ref->vertex;
            item.corner[1] = point ? ref->vertex : ref->vertex + 1;
            item.corner[2] = point ? ref->vertex : ref->vertex + udiv1;
            item.corner[3] = point ? ref->vertex : ref->vertex + udiv1 + 1;
            item.weight[0] = (1 - ref->cu) * (1 - ref->cv);
            item.weight[1] = ref->cu * (1 - ref->cv);
            item.weight[2] = (1 - ref->cu) * ref->cv;
            item.weight[3] = ref->cu * ref->cv;
            item.t = 0.0f; // zbuffer shades at time 0 (RQ5)
            item.key = sampleKeys[(size_t)y * totalWidth + x];
            item.colour = sample + 1;
            item.opacity = nullptr;
            item.extra = nullptr;
            items.push_back(item);
            deferredReport.deferred++;
        }
    }

}

///////////////////////////////////////////////////////////////////////
// Class				:	CZbuffer
// Method				:	rasterEnd
// Description			:	Retrieve the image
// Return Value			:	-
// Comments				:	Thread safe
void CZbuffer::rasterEnd(float *fb2, int /*noObjects*/) {
    int sx, sy;
    int i, y;
    const int xres = width;
    const int yres = height;
    const openrender::FrameParams &fp = openrender::frameParams();
    const float *kernel = hiderFilm().filter->kernel; // the frame's precomputed pixel filter kernel, bound once
    const int filterWidth = fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    const int filterHeight = fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;
    float *tmp;

    assert(hiderFrameValue().numSamples == 5);

    // Spec 042 (D20): light the deferred samples before they are filtered
    deferredReport.directBucket = directBucket;
    deferredReport.poolBlocks = (int)deferredBlocks.size();
    deferredReport.keyEntries = (int)sampleKeys.size();
    deferredReport.liveTreeFields = CTreeField::liveFields();
    if (directBucket) {
        std::vector<SResolveItem> items;
        collectDeferred(items);
        resolveVisibilitySamples(items, context.currentXBucket, context.currentYBucket);
    }

    for (tmp = fb2, i = xres * yres; i > 0; i--) {
        *tmp++ = 0;
        *tmp++ = 0;
        *tmp++ = 0;
        *tmp++ = 0;
        *tmp++ = 0;
    }

    for (y = 0; y < yres; y++) {
        for (sy = 0; sy < filterHeight; sy++) {
            for (sx = 0; sx < filterWidth; sx++) {
                const float *sampleLine = &fb[y * fp.sampling.ny + sy][sx * SAMPLES_PER_PIXEL];
                float *pixelLine = &fb2[y * xres * 5];
                const float filterResponse = kernel[sy * filterWidth + sx];

                for (i = 0; i < xres; i++) {
                    // A matte sample is transparent in the output (RISpec 3.2 section 4.2.9, GitHub #367)
                    const float coverage = (sampleLine[0] != hiderFrameValue().clipMax && sampleLine[7] == 0) ? 1.0f : 0.0f;

                    CPixelFilterAccumulator::splat(&pixelLine[0], &sampleLine[1], 3, filterResponse);
                    CPixelFilterAccumulator::splat(&pixelLine[3], &coverage, 1, filterResponse);
                    CPixelFilterAccumulator::splat(&pixelLine[4], &sampleLine[0], 1, filterResponse);
                    pixelLine += 5;
                    sampleLine += fp.sampling.nx * SAMPLES_PER_PIXEL;
                }
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// The registration table of this hider (spec 030, contracts/hider-registration.md "Built-in registrations")
namespace {

    const OrCapability kZbufferProvides[] = {{OR_CAP_RASTERIZATION, OR_CAP_VERSION},
                                                  {OR_CAP_DISPLAY_OUTPUT, OR_CAP_VERSION},
                                                  {OR_CAP_LIGHT_SAMPLING, OR_CAP_VERSION},
                                                  {OR_CAP_RAY_OCCLUSION, OR_CAP_VERSION},
                                                  {OR_CAP_SURFACE_CLOSURES, OR_CAP_VERSION}};

    OrHiderInstance *zbufferCreate(const OrHiderCreateInfo *info) {
        return instanceOf(new CZbuffer(info->thread, *frameOf(info->frame).peers));
    }

    void zbufferDestroy(OrHiderInstance *instance) {
        delete hiderOf(instance);
    }

    const OrHiderTable kZbufferTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION},
        "zbuffer",
        nullptr,
        0,
        kZbufferProvides,
        5,
        OR_HIDER_DISPATCH_BUCKETS,
        nullptr,
        zbufferCreate,
        zbufferDestroy,
    };

} // namespace

const OrHiderTable *orHiderTableZbuffer() {
    return &kZbufferTable;
}
