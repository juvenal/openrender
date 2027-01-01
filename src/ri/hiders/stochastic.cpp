/**
 * Project: openRender
 *
 * File: stochastic.cpp
 *
 * Description:
 *   This file implements the functionality for stochastic.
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
//  File				:	stochastic.cpp
//  Classes				:	CStochastic
//  Description			:	implements the stochastic hider
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include <algorithm>
#include <vector>

#include "common/portable_io.h"
#include "compositor.h"
#include "common/diagnostics.h"
#include "common/memory.h"
#include "motion.h"
#include "pixelFilter.h"
#include "rasterEdge.h"
#include "common/random.h"
#include "sampler.h"
#include "state/frameParams.h"
#include "state/frameShadingTime.h"
#include "stochastic.h"
#include "hiderAbi.hpp"
#include "hiderFrameValue.h"
#include "hiderRegistry.h"
#include "treeField.h"
#include "visibilitySamples.h"
#include <algorithm>
#include <unordered_set>

// This macro is used to allocate fragments
#define newFragment(__a)                                               \
    if (freeFragments == NULL) {                                       \
        __a = new CFragment;                                           \
        if (hiderFrameValue().numExtraSamples > 0) {                   \
            __a->extraSamples = new float[hiderFrameValue().numExtraSamples]; \
        }                                                              \
        else {                                                         \
            __a->extraSamples = NULL;                                  \
        }                                                              \
    }                                                                  \
    else {                                                             \
        __a = freeFragments;                                           \
        freeFragments = freeFragments->next;                           \
    }                                                                  \
    numFragments++;

// And deallocate macro
#define deleteFragment(__a)    \
    __a->next = freeFragments; \
    freeFragments = __a;       \
    numFragments--;

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	CStochastic
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CStochastic::CStochastic(int thread, const CHiderPeers &peers) : CReyes(thread, peers), COcclusionCuller() {
    const openrender::FrameParams &fp = openrender::frameParams();
    int i, j;
    float *cExtraSample;
    CPixel *cPixel;

    // The maximum width/height we should handle
    totalWidth = fp.sampling.nx * hiderFrameValue().bucketWidth + 2 * hiderFrameValue().xSampleOffset;
    totalHeight = fp.sampling.ny * hiderFrameValue().bucketHeight + 2 * hiderFrameValue().ySampleOffset;

    // Allocate the framebuffer for extra samples (checkpointed)
    if (hiderFrameValue().numExtraSamples > 0) {
        extraSampleMemory = (float *)ralloc(totalWidth * totalHeight * hiderFrameValue().numExtraSamples * sizeof(float), globalArena);
    }
    else {
        extraSampleMemory = NULL;
    }
    // Allocate the pixels (checkpointed)
    cExtraSample = extraSampleMemory;
    fb = (CPixel **)ralloc(totalHeight * sizeof(CPixel *), globalArena);
    for (i = 0; i < totalHeight; i++) {
        cPixel = fb[i] = (CPixel *)ralloc(totalWidth * sizeof(CPixel), globalArena);

        for (j = totalWidth; j > 0; j--, cPixel++, cExtraSample += hiderFrameValue().numExtraSamples) {
            cPixel->last.extraSamples = cExtraSample;
            cPixel->first.extraSamples = NULL;
        }
    }

    // Init the fragment buffer
    freeFragments = NULL;
    numFragments = 0;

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
// Class				:	CStochastic
// Method				:	~CStochastic
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CStochastic::~CStochastic() {
    CFragment *cFragment;

    // Ditch the extra fragments
    while ((cFragment = freeFragments) != NULL) {
        freeFragments = cFragment->next;
        if (hiderFrameValue().numExtraSamples > 0) {
            delete[] cFragment->extraSamples;
        }
        delete cFragment;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	rasterBegin
// Description			:	Begin drawing an image
// Return Value			:	-
// Comments				:
void CStochastic::rasterBegin(int w, int h, int l, int t, int /*nullBucket*/) {
    const openrender::FrameParams &fp = openrender::frameParams();
    const OrFilmLayout &layout = *hiderFilm().layout; // the frame's film layout, bound once
    int i, j, pxi, pxj;
    float zoldStart;
    CFragment *cFragment;

    assert(numFragments == 0);

    zoldStart = hiderFrameValue().clipMax;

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

    // Camera pure-rotation fast path: precompute the inverse rotation so each
    // sample can be rotated back to the t=0 camera frame once, letting the
    // rasterizer test moving quads against their static positions
    quaternion invRotQ = {0.0f, 0.0f, 0.0f, 1.0f};
    if (fp.camera.rotationOnly) {
        invRotQ[0] = -fp.camera.relRotQ[0];
        invRotQ[1] = -fp.camera.relRotQ[1];
        invRotQ[2] = -fp.camera.relRotQ[2];
        invRotQ[3] = fp.camera.relRotQ[3];
    }

    // Every camera value comes from the sampler's camera slots (spec 039, R3.1),
    // indexed by the sample's absolute subpixel coordinates (`left`/`top` are already
    // subpixels here), so raytrace and a neighbouring bucket compute the same values
    // for the same subpixel.
    const openrender::sampling::CSamplingConfig &samplingCfg = context.samplingConfig();
    const bool wantLens = (hiderFrameValue().flags & OPTIONS_FLAGS_FOCALBLUR) != 0;

    // Spec 042 (D20): a bucket of a frame whose integrator renders writes a material reference for every sample it draws (deep shadow maps are never deferred)
    directBucket = integratorRenders() && !(hiderFrameValue().flags & OPTIONS_FLAGS_DEEP_SHADOW_RENDERING);
    deferredUsed = 0;
    if (directBucket)
        sampleKeys.resize((size_t)totalWidth * (size_t)totalHeight);

    // Init the occlusion culler to zero
    initToZero();
    for (i = 0, pxi = fp.sampling.ny - hiderFrameValue().ySampleOffset; i < sampleHeight; i++, pxi++) {
        CPixel *pixel = fb[i];

        if (pxi >= fp.sampling.ny) {
            pxi = 0;
        }

        for (j = 0, pxj = fp.sampling.nx - hiderFrameValue().xSampleOffset; j < sampleWidth; j++, pxj++, pixel++) {

            // Time of the sample for motion blur
            if (pxj >= fp.sampling.nx) {
                pxj = 0;
            }
            pixel->jtStratum = ((pxi * fp.sampling.nx + pxj) * rasterTimeStrata(fp)) / (fp.sampling.nx * fp.sampling.ny);

            // `left`/`top` count from the rendered window; the crop's origin makes them absolute
            // in the full image, so a crop draws the same samples (spec 039, T116)
            const CSampleValue sample = CSampler::cameraSample(samplingCfg, context.cameraSeeds(), CSampler::reyesAbsSub(left + samplingCfg.originX * samplingCfg.nx, j),
                                                               CSampler::reyesAbsSub(top + samplingCfg.originY * samplingCfg.ny, i), wantLens);

            pixel->jx = sample.jitterX;
            pixel->jy = sample.jitterY;
            pixel->jt = sample.timeStratum;
            pixel->jimp = sample.importance;
            if (directBucket)
                sampleKeys[(size_t)i * totalWidth + j] = sample.key;
            // The lens point scaled to sample units, so that v + jdx * c scatters a vertex by lens * dSampled * c,
            // c the signed circle of confusion in screen units (reyesLensBounds.h expands the bounds by |c| * |dSampled|)
            pixel->jdx = sample.lensU * fp.dSampledx;
            pixel->jdy = sample.lensV * fp.dSampledy;

            // Center location of the sample
            pixel->xcent = (j + pixel->jx) + left;
            pixel->ycent = (i + pixel->jy) + top;

            if (fp.camera.rotationOnly) {
                // Inverse-rotate the sample ray to the t=0 camera frame. A pure
                // camera rotation maps image points independently of depth, so
                // this one transform replaces the per-(sample x quad) forward
                // vertex transforms in the rasterizer. zScale maps a t=0
                // interpolated depth to the sample's own time.
                matrix M;
                openrender::motion::cameraRotationAt(M, invRotQ, pixel->jt);
                const float sx = pixel->xcent / fp.dSampledx + hiderFrameValue().pixelLeft;
                const float sy = pixel->ycent / fp.dSampledy + hiderFrameValue().pixelTop;
                const float d[3] = {sx * fp.invImagePlane, sy * fp.invImagePlane, 1.0f};
                float r[3];
                mulmp(r, M, d);
                if (r[2] > C_EPSILON) {
                    pixel->xcentRot = (fp.imagePlane * r[0] / r[2] - hiderFrameValue().pixelLeft) * fp.dSampledx;
                    pixel->ycentRot = (fp.imagePlane * r[1] / r[2] - hiderFrameValue().pixelTop) * fp.dSampledy;
                    pixel->zScale = 1.0f / r[2];
                }
                else {
                    // Rotated beyond the eye plane: park the sample far outside
                    // every bound so no quad can ever match it
                    pixel->xcentRot = -1e9f;
                    pixel->ycentRot = -1e9f;
                    pixel->zScale = 1.0f;
                }
            }

            pixel->z = hiderFrameValue().clipMax;
            pixel->tie = CTieKey{0, 0}; // nothing wins a tie against an empty sample
            pixel->zold = zoldStart;
            pixel->numSplats = 0;
            pixel->node = getNode(j, i);
            pixel->node->zmax = hiderFrameValue().clipMax;

            cFragment = &pixel->last;
            cFragment->z = hiderFrameValue().clipMax;
            cFragment->deferred = NULL;
            initv(cFragment->color, 0);
            initv(cFragment->opacity, 0);
            cFragment->next = NULL;
            cFragment->prev = &pixel->first;
            // The last sample's extra samples are genuine AOV data
            if (hiderFrameValue().numExtraSamples > 0) {
                memcpy(cFragment->extraSamples, layout.sampleDefaults, sizeof(float) * hiderFrameValue().numExtraSamples);
            }
            initv(cFragment->accumulatedOpacity, 0);

            cFragment = &pixel->first;
            cFragment->z = -C_INFINITY;
            cFragment->deferred = NULL;
            initv(cFragment->color, 0);
            initv(cFragment->opacity, 0);
            cFragment->next = &pixel->last;
            cFragment->prev = NULL;
            // Note: The first fragment's extra samples are not used, and the pointer is NULL
            assert(cFragment->extraSamples == NULL);
            initv(cFragment->accumulatedOpacity, 0);

            pixel->update = &pixel->first;
        }
    }

    resetHierarchy();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	rasterDrawPrimitives
// Description			:	Draw bunch of primitives
// Return Value			:	-
// Comments				:
void CStochastic::rasterDrawPrimitives(CRasterGrid *grid){
// Instantiate the dispatch switch
#define DEFINE_STOCHASTIC_SWITCH
#include "stochasticPrimitives.h"
#undef DEFINE_STOCHASTIC_SWITCH
}

// The following macros help various fragment operations
#define depthFilterIfZMin()
#define depthFilterElseZMin()
#define depthFilterTouchNodeZMin() touchNode(pixel->node, z);

#define depthFilterIfZMid() pixel->zold = pixel->z;
#define depthFilterElseZMid()  \
    else {                     \
        if (z < pixel->zold) { \
            pixel->zold = z;   \
        }                      \
    }
#define depthFilterTouchNodeZMid() touchNode(pixel->node, pixel->zold);

// This macro is used to insert a fragment into the linked list for a pixel
#define findSample(__dest, __z)                                                                          \
    {                                                                                                    \
        CFragment *lSample = pixel->update;                                                              \
        if (__z >= lSample->z) {                                                                         \
            CFragment *cSample;                                                                          \
            for (cSample = lSample->next; __z >= cSample->z; lSample = cSample, cSample = cSample->next) \
                ;                                                                                        \
            assert(__z >= lSample->z);                                                                   \
            assert(__z <= cSample->z);                                                                   \
            newFragment(__dest);                                                                         \
            __dest->next = cSample;                                                                      \
            __dest->prev = lSample;                                                                      \
            cSample->prev = __dest;                                                                      \
            lSample->next = __dest;                                                                      \
        }                                                                                                \
        else {                                                                                           \
            CFragment *cSample;                                                                          \
            for (cSample = lSample->prev; __z < cSample->z; lSample = cSample, cSample = cSample->prev)  \
                ;                                                                                        \
            assert(__z >= cSample->z);                                                                   \
            assert(__z <= lSample->z);                                                                   \
            newFragment(__dest);                                                                         \
            __dest->next = lSample;                                                                      \
            __dest->prev = cSample;                                                                      \
            cSample->next = __dest;                                                                      \
            lSample->prev = __dest;                                                                      \
        }                                                                                                \
        pixel->update = __dest;                                                                          \
    }

// This macro is called when an opaque fragment is inserted
// Note: On the assumption that the opacity really is nearly opaque, we don't really need
// to bother messing with pixel->last though it might technicaly be more correct to do so
// so these sections are commented out in updateOpaque and updateTransparent

#define updateOpaque()                               \
    {                                                \
        CFragment *cSample = pixel->last.prev;       \
        while (cSample->z > z) {                     \
            CFragment *nSample = cSample->prev;      \
            nSample->next = &pixel->last;            \
            pixel->last.prev = nSample;              \
            assert(cSample != &pixel->first);        \
            deleteFragment(cSample);                 \
            cSample = nSample;                       \
        }                                            \
        /*initv(pixel->last.accumulatedOpacity,1);*/ \
        pixel->update = cSample;                     \
    }

// Note: due to the way we insert samples, we may have inserted a new one behind the
// maximum opaque depth - in which case we must flush the new sample and everything
// beind it.  Otherwise, we need to update accumulated opacity, and cull samples
// behind the point where we become opaque

#define debugTransparencyStack(cSample)                                                                         \
    {                                                                                                           \
        printf(">> cull opac %.6f %.6f %.6f\n", O[0], O[1], O[2]);                                              \
        CFragment *ds = cSample;                                                                                \
        while (ds) {                                                                                            \
            printf("opac %.6f %.6f %.6f\tropac %.6f %.6f %.6f", ds->opacity[0], ds->opacity[1], ds->opacity[2], \
                   ds->accumulatedOpacity[0], ds->accumulatedOpacity[1], ds->accumulatedOpacity[2]);            \
            if (ds == nSample) {                                                                                \
                if (ds == &pixel->last) {                                                                       \
                    printf("*");                                                                                \
                }                                                                                               \
                printf("*\n");                                                                                  \
            }                                                                                                   \
            else {                                                                                              \
                printf("\n");                                                                                   \
            }                                                                                                   \
            ds = ds->prev;                                                                                      \
        }                                                                                                       \
        printf("\n");                                                                                           \
    }

#define updateTransparent(dfIf, dfElse)                                                                                                    \
    {                                                                                                                                      \
        vector O, rO;                                                                                                                      \
        const float *Oc;                                                                                                                   \
        CFragment *cSample = nSample->prev;                                                                                                \
        movvv(O, cSample->accumulatedOpacity);                                                                                             \
        if (O[0] < hiderFrameValue().opacityThreshold[0] && O[1] < hiderFrameValue().opacityThreshold[1] && O[2] < hiderFrameValue().opacityThreshold[2]) { \
            /* not already opaque */                                                                                                       \
            cSample = nSample;                                                                                                             \
        }                                                                                                                                  \
        /* adjust accumulated opacities and test against threshold */                                                                      \
        initv(rO, 1 - O[0], 1 - O[1], 1 - O[2]);                                                                                           \
        while (cSample) {                                                                                                                  \
            Oc = cSample->opacity;                                                                                                         \
            if (Oc[0] < 0 || Oc[1] < 0 || Oc[2] < 0) {                                                                                     \
                rO[0] *= 1 + Oc[0];                                                                                                        \
                rO[1] *= 1 + Oc[1];                                                                                                        \
                rO[2] *= 1 + Oc[2];                                                                                                        \
            }                                                                                                                              \
            else {                                                                                                                         \
                O[0] += Oc[0] * rO[0];                                                                                                     \
                O[1] += Oc[1] * rO[1];                                                                                                     \
                O[2] += Oc[2] * rO[2];                                                                                                     \
                rO[0] *= 1 - Oc[0];                                                                                                        \
                rO[1] *= 1 - Oc[1];                                                                                                        \
                rO[2] *= 1 - Oc[2];                                                                                                        \
            }                                                                                                                              \
            movvv(cSample->accumulatedOpacity, O);                                                                                         \
                                                                                                                                           \
            if (O[0] > hiderFrameValue().opacityThreshold[0] && O[1] > hiderFrameValue().opacityThreshold[1] && O[2] > hiderFrameValue().opacityThreshold[2]) { \
                /* opaque after this point */                                                                                              \
                CFragment *dSample = cSample->next;                                                                                        \
                if (dSample && dSample != &pixel->last) {                                                                                  \
                    while (dSample && dSample != &pixel->last) {                                                                           \
                        CFragment *tSample = dSample->next;                                                                                \
                        deleteFragment(dSample);                                                                                           \
                        dSample = tSample;                                                                                                 \
                    }                                                                                                                      \
                    cSample->next = &pixel->last;                                                                                          \
                    pixel->last.prev = cSample;                                                                                            \
                    pixel->update = cSample;                                                                                               \
                    /*initv(pixel->last.color,0);				*/                                                                                    \
                    /*initv(pixel->last.opacity,0);				*/                                                                                  \
                    /*initv(pixel->last.accumulatedOpacity,1);	*/                                                                          \
                    /*pixel->last.z = the far clip;		*/                                                                                    \
                    /*initv(cSample->accumulatedOpacity,1);		*/                                                                            \
                }                                                                                                                          \
                const float z = cSample->z;                                                                                                \
                if (z < pixel->z) {                                                                                                        \
                    dfIf();                                                                                                                \
                    pixel->z = z;                                                                                                          \
                    depthFilterTouchNode();                                                                                                \
                }                                                                                                                          \
                dfElse();                                                                                                                  \
                break;                                                                                                                     \
            }                                                                                                                              \
            cSample = cSample->next;                                                                                                       \
        }                                                                                                                                  \
    }

#define DEFINE_STOCHASTIC_FUNCTIONS
#include "stochasticPrimitives.h"
#undef DEFINE_STOCHASTIC_FUNCTIONS

#undef depthFilterIfZMin
#undef depthFilterElseZMin
#undef depthFilterIfZMid
#undef depthFilterElseZMid
#undef findSample
#undef updateOpaque

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	collectDeferred
// Description			:	Collect the bucket's deferred fragments as the items of the resolve (spec 042, D20)
// Return Value			:	-
// Comments				:	Called by rasterEnd before the fragments are composited, which then hands the items to CHider::resolveVisibilitySamples. Every fragment a direct bucket's rasterizer stored holds a material reference or none; the deferred ones
//							become items, whose lit colour (and, after an atmosphere shader, opacity) go back into the fragment. A fragment behind the
//							first deferred one of its sample is a transparent layer and takes a key of its own (kDirectLayerSite): two layers of one sample never share their draws
void CStochastic::collectDeferred(std::vector<SResolveItem> &items) {
    const DeferredObserver observer = deferredObserver();
    std::unordered_set<const void *> pinned;
    if (observer != nullptr)
        pinned.insert(pinnedGrids.begin(), pinnedGrids.end());
    std::vector<uint64_t> usedKeys;

    for (int y = 0; y < sampleHeight; y++) {
        CPixel *cPixel = fb[y];
        for (int x = 0; x < sampleWidth; x++, cPixel++) {
            const openrender::sampling::SampleKey &key = sampleKeys[(size_t)y * totalWidth + x];
            int layer = 0;
            for (CFragment *f = cPixel->first.next; f != NULL; f = f->next) {
                if (f->z >= hiderFrameValue().clipMax && f->deferred == NULL)
                    continue; // the empty far sentinel
                deferredReport.fragments++;
                CDeferredRef *ref = f->deferred;
                if (ref == NULL) {
                    deferredReport.nullRefs++;
                    continue;
                }
                if (observer != nullptr && pinned.find(ref->grid) == pinned.end()) {
                    deferredReport.stale++;
                    continue; // never read a grid the bucket did not pin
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
                item.t = ref->t;
                item.key = layer == 0 ? key : openrender::sampling::childKey(key, 0, openrender::sampling::kDirectLayerSite, (uint32_t)layer, 0);
                item.colour = f->color;
                item.opacity = f->opacity;
                item.extra = f->extraSamples;
                if (layer > 0)
                    deferredReport.layerFragments++;
                if (observer != nullptr)
                    usedKeys.push_back(item.key.full);
                items.push_back(item);
                deferredReport.deferred++;
                layer++;
            }
        }
    }

    if (observer != nullptr) {
        std::sort(usedKeys.begin(), usedKeys.end());
        for (size_t i = 1; i < usedKeys.size(); ++i)
            if (usedKeys[i] == usedKeys[i - 1])
                deferredReport.duplicateKeys++;
    }

}

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	rasterEnd
// Description			:	Get the image from the screen
// Return Value			:	-
// Comments				:
void CStochastic::rasterEnd(float *fb2, int noObjects) {
    const openrender::FrameParams &fp = openrender::frameParams();
    const OrFilmLayout &layout = *hiderFilm().layout; // the frame's film layout, bound once
    const OrFilmFilter &filter = *hiderFilm().filter; // the frame's pixel filter, bound once
    int i;
    const int xres = width;
    const int yres = height;
    float *tmp;

    // Deep shadow map computation
    if (hiderFrameValue().flags & OPTIONS_FLAGS_DEEP_SHADOW_RENDERING)
        deepShadowCompute();
    else if (noObjects) {
        // early-out if we have no data

        // initialize the default samples and also the extra samples using "sampleDefaults"
        for (tmp = fb2, i = xres * yres; i > 0; i--) {
            *tmp++ = 0;          // r
            *tmp++ = 0;          // g
            *tmp++ = 0;          // b
            *tmp++ = 0;          // a
            *tmp++ = C_INFINITY; // z

            // default-fill extra samples
            if (hiderFrameValue().numExtraSamples > 0) {
                memcpy(tmp, layout.sampleDefaults, hiderFrameValue().numExtraSamples * sizeof(float));

                tmp += hiderFrameValue().numExtraSamples;
            }
        }

        return;
    }

    memBegin(context.threadMemory);

    // Spec 042 (D20): light the deferred samples before they are composited
    deferredReport.directBucket = directBucket;
    deferredReport.poolBlocks = (int)deferredBlocks.size();
    deferredReport.keyEntries = (int)sampleKeys.size();
    deferredReport.liveTreeFields = CTreeField::liveFields();
    if (directBucket) {
        std::vector<SResolveItem> items;
        collectDeferred(items);
        resolveVisibilitySamples(items, context.currentXBucket, context.currentYBucket);
    }

    // Collapse the samples (transparency composite)
    const int numExtraNonCompChannels = layout.numExtraNonCompChannels;

    // pull local for speed
    vector zvisibilityThreshold;
    movvv(zvisibilityThreshold, hiderFrameValue().zvisibilityThreshold);

    const int filterWidth = fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    const int filterHeight = fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;
    const float halfFilterWidth = filterWidth * 0.5f;
    const float halfFilterHeight = filterHeight * 0.5f;
    const int pixelSize = 6 + hiderFrameValue().numExtraSamples; // alpha + depth + color + opacity + extra samples
    float *fbs = (float *)ralloc(totalWidth * totalHeight * pixelSize * sizeof(float), context.threadMemory);
    const int sampleLineDisplacement = fp.sampling.nx * pixelSize;
    int sx, sy;

    // Reused across subsamples so vector capacity is amortized rather than
    // reallocated per pixel (CCompositor::evaluateDepth's flattened candidate
    // list, spec 008-hider-parity-convergence S3).
    std::vector<float> depthFilterZs;
    std::vector<float> depthFilterOpacities;

    // 0	=	alpha
    // 1	=	z;
    // 2-4	=	color
    // 5	=	z2 (unused since evaluateDepth's Mid mode returns the already-resolved midpoint)
    for (int y = 0; y < sampleHeight; y++) {
        CPixel *cPixel = fb[y];
        float *cFb = &fbs[y * totalWidth * pixelSize];

        for (i = sampleWidth; i > 0; i--, cPixel++, cFb += pixelSize) {
            CFragment *cSample;
            CFragment *oSample;
            float *Z = &cFb[1];
            float *C = &cFb[2];
            // float		*O			=	&cFb[5];
            vector O;
            float *ES = &cFb[6];

            assert(cPixel->first.z == -C_INFINITY);

            // We re-use cPixel->first as a marker as to whether the pixel has any matte samples,
            // cPixel->last ise really used, but cPixel->first is not (it's always skipped in the composite),
            // so this is safe to do

            ///////////////////////////////////////////////
            // Opacity thresholding for non composited aovs
            ///////////////////////////////////////////////

            {
                // Q: Why are we recalculating z
                // A: because maintaining an accurate z for transparent samples
                //    combined with zthreshold is very awkward.
                //    We desire z to have the same evaluation properties as a zmin
                //    aov, which will account for transparent samples.  So we pass
                //    thru to grab the right value.  In fully opaque scenes this
                //    should not add significant additional workload

#define NonCompositeSampleLoop()                                         \
    const float *sampleExtra = cSample->extraSamples;                    \
    for (int es = 0; es < numExtraNonCompChannels; es++) {               \
        const int sampleOffset = layout.nonCompChannelOrder[es * 4]; \
        const int numSamples = layout.nonCompChannelOrder[es * 4 + 1];

#define copyNonCompSamples(src)                \
    float *ESD = ES + sampleOffset;            \
    const float *ESS = src;                    \
    for (int ess = numSamples; ess > 0; ess--) \
        *ESD++ = *ESS++;

                cSample = cPixel->first.next;

                // Whether ANY fragment in this pixel's list is a matte
                // (opacity[i] < 0) decides which threshold formula applies
                // to EVERY sample tested below -- a pixel-level switch, not
                // a per-sample one (see CCompositor::compositeNonComp).
                const bool pixelHasMatte = !(cPixel->first.opacity[0] >= 0 || cPixel->first.opacity[1] >= 0 || cPixel->first.opacity[2] >= 0);

                for (; cSample != NULL; cSample = cSample->next) {
                    CompositeSample cs;
                    cs.color = cSample->color;
                    cs.opacity = cSample->opacity;
                    cs.extraSamples = cSample->extraSamples;
                    cs.z = cSample->z;

                    if (CCompositor::compositeNonComp(ES, cs, zvisibilityThreshold, pixelHasMatte)) {
                        Z[0] = cSample->z;
                        // We've found our sample, quit out
                        break;
                    }
                }

                // Deal with no samples, and resolve the depth-filter z (min/max/avg/mid)
                // via the shared CCompositor::evaluateDepth (spec 008-hider-parity-convergence,
                // S3) -- the candidate-list walk + threshold test + Mid-mode second-candidate
                // search + zold floor + clip-correct all now live there, ported verbatim from
                // what this block used to do inline.

                if (cSample == NULL) {
                    // No samples that satisfy zthreshold, use defaults
                    for (int es = 0; es < numExtraNonCompChannels; es++) {
                        const int sampleOffset = layout.nonCompChannelOrder[es * 4];
                        const int numSamples = layout.nonCompChannelOrder[es * 4 + 1];
                        copyNonCompSamples(layout.sampleDefaults + sampleOffset);
                    }
                    Z[0] = C_INFINITY;
                }
                else {
                    depthFilterZs.clear();
                    depthFilterOpacities.clear();
                    for (CFragment *dSample = cPixel->first.next; dSample != NULL; dSample = dSample->next) {
                        depthFilterZs.push_back(dSample->z);
                        depthFilterOpacities.push_back(dSample->opacity[0]);
                        depthFilterOpacities.push_back(dSample->opacity[1]);
                        depthFilterOpacities.push_back(dSample->opacity[2]);
                    }

                    // Min/Max/Avg all resolve identically at this per-sample-point level
                    // (nearest passing candidate) -- only Mid's second-candidate search
                    // differs, so any non-Mid mode is passed through as Min here.
                    const DepthFilterMode mode = (hiderFrameValue().depthFilter == DEPTH_MID) ? DepthFilterMode::Mid : DepthFilterMode::Min;

                    Z[0] = CCompositor::evaluateDepth(depthFilterZs.data(), depthFilterOpacities.data(),
                                                      (int)depthFilterZs.size(), mode, zvisibilityThreshold,
                                                      pixelHasMatte, cPixel->zold);
                }

#undef NonCompositeSampleLoop
#undef copyNonCompSamples
            }

            ///////////////////////////////////////////////
            // Composite loop for composited aovs, rgba
            // Note: we also remove the samples here
            ///////////////////////////////////////////////

            {
                CompositeAccumulator acc;
                CCompositor::begin(acc, ES);

                cSample = cPixel->first.next;
                oSample = cSample;
                cSample = cSample->next;

                CompositeSample cs;
                cs.color = oSample->color;
                cs.opacity = oSample->opacity;
                cs.extraSamples = oSample->extraSamples;
                cs.z = oSample->z;
                CCompositor::composite(acc, cs);

                // Transparency collapse, and delete samples
                for (; cSample != NULL;) {
                    deleteFragment(oSample);

                    cs.color = cSample->color;
                    cs.opacity = cSample->opacity;
                    cs.extraSamples = cSample->extraSamples;
                    cs.z = cSample->z;
                    CCompositor::composite(acc, cs);

                    oSample = cSample;
                    cSample = cSample->next;
                }

                movvv(C, acc.color);
                movvv(O, acc.opacity);

                // Alpha is the average opacity
                // I know this is wrong but this is more useful
                cFb[0] = ((O[0] + O[1] + O[2]) * 0.3333333333333333f);
            }
        }
    }

    // Note: at this point, all the subpixel samples are valid
    // We could output subpixel samples here if we wish to support a subpixel hider

    // Clear the memory first
    for (tmp = fb2, i = xres * yres * hiderFrameValue().numSamples; i > 0; i--)
        *tmp++ = 0;

    // Perform non area-filtering for depth
    // Note: technically, this should filter in the specified width/height
    // but > 1 pixel doesn't really make sense
    switch (hiderFrameValue().depthFilter) {
        case DEPTH_MIN:

            for (int y = 0; y < yres; y++) {
                float *cPixelLine = &fb2[y * xres * hiderFrameValue().numSamples];
                float *cPixel = cPixelLine;
                float *cSampleLine = &fbs[((y * fp.sampling.ny + hiderFrameValue().ySampleOffset) * totalWidth + hiderFrameValue().xSampleOffset) * pixelSize];
                float *cSample = cSampleLine;

                for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples, cSample += fp.sampling.nx * pixelSize) {
                    cPixel[4] = cSample[1]; // initialize with first sample
                }

                cSample = cSampleLine;
                for (sy = 0; sy < fp.sampling.ny; sy++) {
                    cPixel = cPixelLine;
                    for (i = 0; i < xres; i++) {
                        for (sx = 0; sx < fp.sampling.nx; sx++, cSample += pixelSize) {
                            if (cSample[1] < cPixel[4]) {
                                cPixel[4] = cSample[1];
                            }
                        }
                        cPixel += hiderFrameValue().numSamples;
                    }
                    // cSample += the x sample offset*pixelSize;
                    cSample = cSampleLine + totalWidth * pixelSize;
                    cSampleLine = cSample;
                }
            }

            break;
        case DEPTH_MAX:

            for (int y = 0; y < yres; y++) {
                float *cPixelLine = &fb2[y * xres * hiderFrameValue().numSamples];
                float *cPixel = cPixelLine;
                float *cSampleLine = &fbs[((y * fp.sampling.ny + hiderFrameValue().ySampleOffset) * totalWidth + hiderFrameValue().xSampleOffset) * pixelSize];
                float *cSample = cSampleLine;

                for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples, cSample += fp.sampling.nx * pixelSize) {
                    cPixel[4] = cSample[1]; // initialize with first sample
                }

                cSample = cSampleLine;
                for (sy = 0; sy < fp.sampling.ny; sy++) {
                    cPixel = cPixelLine;
                    for (i = 0; i < xres; i++) {
                        for (sx = 0; sx < fp.sampling.nx; sx++, cSample += pixelSize) {
                            if (cSample[1] > cPixel[4]) {
                                cPixel[4] = cSample[1];
                            }
                        }
                        cPixel += hiderFrameValue().numSamples;
                    }
                    // cSample += the x sample offset*pixelSize;
                    cSample = cSampleLine + totalWidth * pixelSize;
                    cSampleLine = cSample;
                }
            }

            break;
        case DEPTH_AVG:

            for (int y = 0; y < yres; y++) {
                float *cPixelLine = &fb2[y * xres * hiderFrameValue().numSamples];
                float *cPixel = cPixelLine;
                float *cSampleLine = &fbs[((y * fp.sampling.ny + hiderFrameValue().ySampleOffset) * totalWidth + hiderFrameValue().xSampleOffset) * pixelSize];
                float *cSample = cSampleLine;

                for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples, cSample += fp.sampling.nx * pixelSize) {
                    cPixel[4] = 0; // initialize with zero
                }

                cSample = cSampleLine;
                for (sy = 0; sy < fp.sampling.ny; sy++) {
                    cPixel = cPixelLine;
                    for (i = 0; i < xres; i++) {
                        for (sx = 0; sx < fp.sampling.nx; sx++, cSample += pixelSize) {
                            cPixel[4] += cSample[1];
                        }
                        cPixel += hiderFrameValue().numSamples;
                    }
                    // cSample += the x sample offset*pixelSize;
                    cSample = cSampleLine + totalWidth * pixelSize;
                    cSampleLine = cSample;
                }
            }

            {
                // A pixel whose subsamples are all background must read exactly
                // C_INFINITY, as the noObjects early-out above writes it: summing
                // C_INFINITY subsamples in float lands a rounding step above it, and
                // whether a bucket has objects queued depends on thread timing. Any
                // finite subsample keeps the average well below C_INFINITY, so the
                // clamp touches only all-background pixels.
                const float normalizer = 1.0f / ((float)fp.sampling.nx * (float)fp.sampling.ny);
                for (int y = 0; y < yres; y++) {
                    float *cPixel = &fb2[y * xres * hiderFrameValue().numSamples];
                    for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples) {
                        cPixel[4] = std::min(cPixel[4] * normalizer, C_INFINITY);
                    }
                }
            }

            break;

        case DEPTH_MID:
            // cSample[1] already holds the per-subsample midpoint z resolved by
            // CCompositor::evaluateDepth (spec 008-hider-parity-convergence, S3);
            // this is just the cross-subsample average of that value.

            for (int y = 0; y < yres; y++) {
                float *cPixelLine = &fb2[y * xres * hiderFrameValue().numSamples];
                float *cPixel = cPixelLine;
                float *cSampleLine = &fbs[((y * fp.sampling.ny + hiderFrameValue().ySampleOffset) * totalWidth + hiderFrameValue().xSampleOffset) * pixelSize];
                float *cSample = cSampleLine;

                for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples, cSample += fp.sampling.nx * pixelSize) {
                    cPixel[4] = 0; // initialize with zero
                }

                cSample = cSampleLine;
                for (sy = 0; sy < fp.sampling.ny; sy++) {
                    cPixel = cPixelLine;
                    for (i = 0; i < xres; i++) {
                        for (sx = 0; sx < fp.sampling.nx; sx++, cSample += pixelSize) {
                            cPixel[4] += cSample[1];
                        }
                        cPixel += hiderFrameValue().numSamples;
                    }
                    // cSample += the x sample offset*pixelSize;
                    cSample = cSampleLine + totalWidth * pixelSize;
                    cSampleLine = cSample;
                }
            }

            {
                // Clamped at C_INFINITY as in DEPTH_AVG above.
                const float normalizer = 1.0f / ((float)fp.sampling.nx * (float)fp.sampling.ny);
                for (int y = 0; y < yres; y++) {
                    float *cPixel = &fb2[y * xres * hiderFrameValue().numSamples];
                    for (i = 0; i < xres; i++, cPixel += hiderFrameValue().numSamples) {
                        cPixel[4] = std::min(cPixel[4] * normalizer, C_INFINITY);
                    }
                }
            }
    }

    // Filter the samples
    if (filter.mode == CRenderer::FILTER_MODE_PRECOMPUTED) {
        for (int y = 0; y < yres; y++) {
            for (sy = 0; sy < filterHeight; sy++) {
                for (sx = 0; sx < filterWidth; sx++) {
                    float *pixelLine = &fb2[y * xres * hiderFrameValue().numSamples];
                    const float *sampleLine = &fbs[((y * fp.sampling.ny + sy) * totalWidth + sx) * pixelSize];
                    const float filterResponse = filter.kernel[sy * filterWidth + sx];

                    for (i = 0; i < xres; i++) {
                        CPixelFilterAccumulator::splat(&pixelLine[0], &sampleLine[2], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pixelLine[1], &sampleLine[3], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pixelLine[2], &sampleLine[4], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pixelLine[3], &sampleLine[0], 1, filterResponse);

                        // Filter the extra samples here
                        CPixelFilterAccumulator::splat(&pixelLine[5], &sampleLine[6], hiderFrameValue().numExtraSamples, filterResponse);

                        // Advance
                        pixelLine += hiderFrameValue().numSamples;
                        sampleLine += sampleLineDisplacement;
                    }
                }
            }
        }
    }
    else {
        // Continuous mode: evaluate filter function at exact sample positions and normalize per pixel
        float *filterNorm = (float *)ralloc(xres * sizeof(float), context.threadMemory);

        for (int y = 0; y < yres; y++) {
            memset(filterNorm, 0, xres * sizeof(float));
            float *pixelLine = &fb2[y * xres * hiderFrameValue().numSamples];

            for (sy = 0; sy < filterHeight; sy++) {
                for (sx = 0; sx < filterWidth; sx++) {
                    const float *sampleLine = &fbs[((y * fp.sampling.ny + sy) * totalWidth + sx) * pixelSize];
                    // Position of this sample relative to the pixel center, in pixel units
                    const float cy = (sy - halfFilterHeight + 0.5f) / (float)fp.sampling.ny;
                    const float cx = (sx - halfFilterWidth + 0.5f) / (float)fp.sampling.nx;
                    const float filterResponse = filter.function(
                        cx, cy, filter.width, filter.height);

                    float *pLine = pixelLine;
                    const float *sLine = sampleLine;
                    for (i = 0; i < xres; i++) {
                        CPixelFilterAccumulator::splat(&pLine[0], &sLine[2], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pLine[1], &sLine[3], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pLine[2], &sLine[4], 1, filterResponse);
                        CPixelFilterAccumulator::splat(&pLine[3], &sLine[0], 1, filterResponse);

                        CPixelFilterAccumulator::splat(&pLine[5], &sLine[6], hiderFrameValue().numExtraSamples, filterResponse);

                        filterNorm[i] += filterResponse;
                        pLine += hiderFrameValue().numSamples;
                        sLine += sampleLineDisplacement;
                    }
                }
            }

            // Normalize each pixel by accumulated filter weight
            CPixelFilterAccumulator::normalizeByWeight(pixelLine, filterNorm, xres, hiderFrameValue().numSamples);
        }
    }

    memEnd(context.threadMemory);
}

// A transient data structure to hold TSM data
class CTSMData {
    public:
        float origin[4];
        float lastZ;
        float rSlopeMin;
        float gSlopeMin;
        float bSlopeMin;
        float rSlopeMax;
        float gSlopeMax;
        float bSlopeMax;
        FILE *deepShadowFile;
        float tsmThreshold;
};

///////////////////////////////////////////////////////////////////////
// Function				:	outSample
// Description			:	This function is used to output a depth sample
// Return Value			:	-
// Comments				:
inline void startSample(FILE *outFile, float threshold, CTSMData &data) {
    data.deepShadowFile = outFile;
    data.tsmThreshold = threshold;

    data.rSlopeMax = C_INFINITY;
    data.gSlopeMax = C_INFINITY;
    data.bSlopeMax = C_INFINITY;
    data.rSlopeMin = -C_INFINITY;
    data.gSlopeMin = -C_INFINITY;
    data.bSlopeMin = -C_INFINITY;

    // Output the first sample (at z=-C_INFINITY) (portable I/O - Phase 2)
    data.origin[0] = -C_INFINITY;
    data.origin[1] = 1;
    data.origin[2] = 1;
    data.origin[3] = 1;
    if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
        error(CODE_SYSTEM, "Failed to write deep shadow initial sample\n");
        return;
    }
    data.lastZ = -C_INFINITY;
}

///////////////////////////////////////////////////////////////////////
// Function				:	outSample
// Description			:	This function is used to output a depth sample
// Return Value			:	-
// Comments				:
inline void outSample(float cZ, const float *opacity, CTSMData &data) {
    // Always output the closest sample (portable I/O - Phase 2)
    if (data.origin[0] == -C_INFINITY) {
        data.origin[0] = cZ;
        data.origin[1] = opacity[0];
        data.origin[2] = opacity[1];
        data.origin[3] = opacity[2];

        if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
            error(CODE_SYSTEM, "Failed to write deep shadow closest sample\n");
            return;
        }
    }
    else if (cZ == data.origin[0]) { // Do we have a step ?
        const float dr = absf(data.origin[1] - opacity[0]);
        const float dg = absf(data.origin[2] - opacity[1]);
        const float db = absf(data.origin[3] - opacity[2]);

        // Is the step small enough ?
        if ((dr >= data.tsmThreshold) || (dg >= data.tsmThreshold) || (db >= data.tsmThreshold)) {

            // No, output the step (portable I/O - Phase 2)
            data.origin[1] = opacity[0];
            data.origin[2] = opacity[1];
            data.origin[3] = opacity[2];
            if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
                error(CODE_SYSTEM, "Failed to write deep shadow step sample\n");
                return;
            }
        }
    }
    else {
        // Check for the window of validity
        const float denom = 1 / (cZ - data.origin[0]);
        float crSlopeMax = (opacity[0] - data.origin[1] + data.tsmThreshold) * denom;
        float cgSlopeMax = (opacity[1] - data.origin[2] + data.tsmThreshold) * denom;
        float cbSlopeMax = (opacity[2] - data.origin[3] + data.tsmThreshold) * denom;
        float crSlopeMin = (opacity[0] - data.origin[1] - data.tsmThreshold) * denom;
        float cgSlopeMin = (opacity[1] - data.origin[2] - data.tsmThreshold) * denom;
        float cbSlopeMin = (opacity[2] - data.origin[3] - data.tsmThreshold) * denom;

        if (data.rSlopeMax < crSlopeMax) {
            crSlopeMax = data.rSlopeMax;
        }
        if (data.gSlopeMax < cgSlopeMax) {
            cgSlopeMax = data.gSlopeMax;
        }
        if (data.bSlopeMax < cbSlopeMax) {
            cbSlopeMax = data.bSlopeMax;
        }

        if (data.rSlopeMin > crSlopeMin) {
            crSlopeMin = data.rSlopeMin;
        }
        if (data.gSlopeMin > cgSlopeMin) {
            cgSlopeMin = data.gSlopeMin;
        }
        if (data.bSlopeMin > cbSlopeMin) {
            cbSlopeMin = data.bSlopeMin;
        }

        if ((crSlopeMin < crSlopeMax) && (cgSlopeMin < cgSlopeMax) && (cbSlopeMin < cbSlopeMax)) {
            // We're in range
            data.rSlopeMax = crSlopeMax;
            data.gSlopeMax = cgSlopeMax;
            data.bSlopeMax = cbSlopeMax;

            data.rSlopeMin = crSlopeMin;
            data.gSlopeMin = cgSlopeMin;
            data.bSlopeMin = cbSlopeMin;
        }
        else {
            data.origin[1] += (data.rSlopeMin + data.rSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
            data.origin[2] += (data.gSlopeMin + data.gSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
            data.origin[3] += (data.bSlopeMin + data.bSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
            data.origin[0] = data.lastZ;
            if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
                error(CODE_SYSTEM, "Failed to write deep shadow slope sample\n");
                return;
            }

            data.rSlopeMax = C_INFINITY;
            data.gSlopeMax = C_INFINITY;
            data.bSlopeMax = C_INFINITY;
            data.rSlopeMin = -C_INFINITY;
            data.gSlopeMin = -C_INFINITY;
            data.bSlopeMin = -C_INFINITY;

            // Do we have a step ?
            if (cZ == data.origin[0]) {
                const float dr = absf(data.origin[1] - opacity[0]);
                const float dg = absf(data.origin[2] - opacity[1]);
                const float db = absf(data.origin[3] - opacity[2]);

                // Is the step small enough ?
                if ((dr >= data.tsmThreshold) || (dg >= data.tsmThreshold) || (db >= data.tsmThreshold)) {

                    // No, output the step (portable I/O - Phase 2)
                    data.origin[1] = opacity[0];
                    data.origin[2] = opacity[1];
                    data.origin[3] = opacity[2];
                    if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
                        error(CODE_SYSTEM, "Failed to write deep shadow nested step sample\n");
                        return;
                    }
                }
            }
            else {
                const float denom = 1 / (cZ - data.origin[0]);
                data.rSlopeMax = (opacity[0] - data.origin[1] + data.tsmThreshold) * denom;
                data.gSlopeMax = (opacity[1] - data.origin[2] + data.tsmThreshold) * denom;
                data.bSlopeMax = (opacity[2] - data.origin[3] + data.tsmThreshold) * denom;
                data.rSlopeMin = (opacity[0] - data.origin[1] - data.tsmThreshold) * denom;
                data.gSlopeMin = (opacity[1] - data.origin[2] - data.tsmThreshold) * denom;
                data.bSlopeMin = (opacity[2] - data.origin[3] - data.tsmThreshold) * denom;
            }
        }
    }

    data.lastZ = cZ;
}

///////////////////////////////////////////////////////////////////////
// Function				:	finishSample
// Description			:	This function is used to output the last sample
// Return Value			:	-
// Comments				:
inline void finishSample(float cZ, const float *opacity, CTSMData &data) {
    if (data.origin[0] < cZ) {
        data.origin[1] += (data.rSlopeMin + data.rSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
        data.origin[2] += (data.gSlopeMin + data.gSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
        data.origin[3] += (data.bSlopeMin + data.bSlopeMax) * (data.lastZ - data.origin[0]) * 0.5f;
        data.origin[0] = data.lastZ;
        if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
            error(CODE_SYSTEM, "Failed to write deep shadow finish slope sample\n");
            return;
        }
    }

    data.origin[0] = cZ;
    data.origin[1] = opacity[0];
    data.origin[2] = opacity[1];
    data.origin[3] = opacity[2];
    if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
        error(CODE_SYSTEM, "Failed to write deep shadow finish sample\n");
        return;
    }

    data.origin[0] = C_INFINITY;
    if (!writeFloat32Array(data.deepShadowFile, data.origin, 4)) {
        error(CODE_SYSTEM, "Failed to write deep shadow finish infinity sample\n");
        return;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	filterSamples
// Description			:	Filter / output the pixel
// Return Value			:	-
// Comments				:
void CStochastic::filterSamples(int numSamples, CFragment **samples, float *weights) {
    int minSample = 0;
    int i;
    vector opacity;
    CTSMData data;

    initv(opacity, 1, 1, 1); // The current opacity

    startSample(CRenderer::deepShadowFile, CRenderer::tsmThreshold, data); // The beginning of a pixel

    // Find the closest sample
    for (i = 1; i < numSamples; i++) {
        if (samples[i]->z < samples[minSample]->z) {
            minSample = i;
        }
    }

    // Filter / output pixels incrementally
    while (TRUE) {
        int stop = FALSE; // TRUE when the opacity drops below 0
        const CFragment *cSample = samples[minSample];
        const float cZ = cSample->z; // The current Z coordinate
        float *oldOpacity = weights + (minSample << 2);
        vector newOpacity;

        outSample(cZ, opacity, data);

        newOpacity[0] = oldOpacity[1] * (1 - cSample->opacity[0]);
        newOpacity[1] = oldOpacity[2] * (1 - cSample->opacity[1]);
        newOpacity[2] = oldOpacity[3] * (1 - cSample->opacity[2]);

        opacity[0] += (newOpacity[0] - oldOpacity[1]) * oldOpacity[0];
        opacity[1] += (newOpacity[1] - oldOpacity[2]) * oldOpacity[0];
        opacity[2] += (newOpacity[2] - oldOpacity[3]) * oldOpacity[0];

        oldOpacity[1] = newOpacity[0];
        oldOpacity[2] = newOpacity[1];
        oldOpacity[3] = newOpacity[2];

        if (opacity[0] <= 0) {
            opacity[0] = 0;
            stop++;
        }

        if (opacity[1] <= 0) {
            opacity[1] = 0;
            stop++;
        }

        if (opacity[2] <= 0) {
            opacity[2] = 0;
            stop++;
        }

        // Advance the minSample
        if ((samples[minSample] = samples[minSample]->next) == NULL) {
            int nindex = minSample << 2;
            int oindex = (numSamples - 1) << 2;
            samples[minSample] = samples[numSamples - 1];
            weights[nindex + 0] = weights[oindex + 0];
            weights[nindex + 1] = weights[oindex + 1];
            weights[nindex + 2] = weights[oindex + 2];
            weights[nindex + 3] = weights[oindex + 3];
            numSamples--;
            if (numSamples == 0) {
                stop = 3;
            }
        }

        // Decide whether we should stop or keep going
        if (stop == 3) {
            finishSample(cZ, opacity, data);
            break;
        }
        else {
            outSample(cZ, opacity, data);
        }

        for (minSample = 0, i = 1; i < numSamples; i++) {
            if (samples[i]->z < samples[minSample]->z) {
                minSample = i;
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStochastic
// Method				:	deepShadowCompute
// Description			:	Compute/write deep shadow map data
// Return Value			:	-
// Comments				:
void CStochastic::deepShadowCompute() {
    const openrender::FrameParams &fp = openrender::frameParams();
    const OrFilmFilter &filter = *hiderFilm().filter; // the frame's pixel filter, bound once
    int i;
    const int xres = width;
    const int yres = height;
    const int filterWidth = fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    const int filterHeight = fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;
    const float invPixelXsamples = 1 / (float)fp.sampling.nx;
    const float invPixelYsamples = 1 / (float)fp.sampling.ny;
    int prevFilePos;
    int numSamples;
    int x, y;
    CFragment **samples;
    CFragment **fSamples;
    float *fWeights;

    osLock(CRenderer::deepShadowMutex);

    memBegin(context.threadMemory);

    prevFilePos = ftell(CRenderer::deepShadowFile);

    // Allocate the memory for misc junk
    samples = (CFragment **)ralloc(totalHeight * totalWidth * sizeof(CFragment *), context.threadMemory);
    fSamples = (CFragment **)ralloc(filterWidth * filterHeight * sizeof(CFragment *), context.threadMemory);
    fWeights = (float *)ralloc(filterWidth * filterHeight * sizeof(float) * 4, context.threadMemory);

    // Init the samples
    for (i = 0; i < totalWidth * totalHeight; i++)
        samples[i] = NULL;

    // Collect the samples first
    for (i = 0, y = 0; y < sampleHeight; y++) {
        for (x = 0; x < sampleWidth; x++, i++) {
            samples[i] = fb[y][x].first.next;
        }
    }

    assert(hiderFrameValue().bucketWidth >= xres);
    assert(hiderFrameValue().bucketHeight >= yres);

    // Compute the visibility function for each pixel
    for (y = 0; y < hiderFrameValue().bucketHeight; y++) {
        for (x = 0; x < hiderFrameValue().bucketWidth; x++) {

            if ((x < xres) && (y < yres)) {
                // Gather the samples for this pixel and the filter response
                int sx, sy;
                float filterSum = 0;

                for (i = 0, sy = 0; sy < filterHeight; sy++) {
                    for (sx = 0; sx < filterWidth; sx++, i++) {
                        const int xsample = x * fp.sampling.nx + sx;
                        const int ysample = y * fp.sampling.ny + sy;
                        const CPixel *pixels = &fb[ysample][xsample];
                        const float cx = (sx + pixels->jx - filterWidth * 0.5f * invPixelXsamples);
                        const float cy = (sy + pixels->jy - filterHeight * 0.5f * invPixelYsamples);
                        fSamples[i] = samples[ysample * sampleWidth + xsample];
                        fWeights[i << 2] = filter.function(cx, cy, filter.width, filter.height);
                        filterSum += fWeights[i << 2];
                    }
                }

                // Normalize the pixel filter responses
                numSamples = i;
                for (i = 0; i < numSamples; i++) {
                    const int index = i << 2;
                    fWeights[index + 0] /= filterSum;
                    fWeights[index + 1] = 1;
                    fWeights[index + 2] = 1;
                    fWeights[index + 3] = 1;
                }

                // Filter/write the pixels
                filterSamples(numSamples, fSamples, fWeights);
            }
            else {
                // Output a dummy pixel (portable I/O - Phase 2)
                float dummy[4];

                dummy[0] = -C_INFINITY;
                dummy[1] = 1;
                dummy[2] = 1;
                dummy[3] = 1;
                if (!writeFloat32Array(CRenderer::deepShadowFile, dummy, 4)) {
                    error(CODE_SYSTEM, "Failed to write deep shadow dummy pixel start\n");
                    // NOTE: Cannot call memEnd here due to macro brace scoping
                    osUnlock(CRenderer::deepShadowMutex);
                    return;
                }

                dummy[0] = C_INFINITY;
                dummy[1] = 1;
                dummy[2] = 1;
                dummy[3] = 1;
                if (!writeFloat32Array(CRenderer::deepShadowFile, dummy, 4)) {
                    error(CODE_SYSTEM, "Failed to write deep shadow dummy pixel end\n");
                    // NOTE: Cannot call memEnd here due to macro brace scoping
                    osUnlock(CRenderer::deepShadowMutex);
                    return;
                }
            }
        }
    }

    // Record the index in the file
    //	we now save sizes too in order to support arbitrary bucket orders
    //	indices are now bucket starts
    const int tileIndex = context.currentYBucket * hiderFrameValue().xBuckets + context.currentXBucket;
    CRenderer::deepShadowIndex[tileIndex] = prevFilePos;
    CRenderer::deepShadowIndex[tileIndex + hiderFrameValue().xBuckets * hiderFrameValue().yBuckets] = ftell(CRenderer::deepShadowFile) - prevFilePos;

    memEnd(context.threadMemory);

    osUnlock(CRenderer::deepShadowMutex);
}

///////////////////////////////////////////////////////////////////////
// The registration table of this hider (spec 030, contracts/hider-registration.md "Built-in registrations")
namespace {

    const OrHiderAlias kReyesAliases[] = {
        {"hidden", nullptr, nullptr},
        {"stochastic", "Deprecated Hider \"stochastic\"; use \"reyes\" instead", nullptr},
    };

    const OrCapability kReyesProvides[] = {
        {OR_CAP_RASTERIZATION, OR_CAP_VERSION},
        {OR_CAP_DISPLAY_OUTPUT, OR_CAP_VERSION},
        {OR_CAP_DISPLAY_CHANNELS, OR_CAP_VERSION},
        {OR_CAP_DEEP_SHADOW_OUTPUT, OR_CAP_VERSION},
        {OR_CAP_LIGHT_SAMPLING, OR_CAP_VERSION},
        {OR_CAP_RAY_OCCLUSION, OR_CAP_VERSION},
        {OR_CAP_SURFACE_CLOSURES, OR_CAP_VERSION},
    };

    OrHiderInstance *reyesCreate(const OrHiderCreateInfo *info) {
        return instanceOf(new CStochastic(info->thread, *frameOf(info->frame).peers));
    }

    void reyesDestroy(OrHiderInstance *instance) {
        delete hiderOf(instance);
    }

    const OrHiderTable kReyesTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION},
        "reyes",
        kReyesAliases,
        2,
        kReyesProvides,
        7,
        OR_HIDER_DISPATCH_BUCKETS,
        nullptr,
        reyesCreate,
        reyesDestroy,
    };

} // namespace

const OrHiderTable *orHiderTableReyes() {
    return &kReyesTable;
}
