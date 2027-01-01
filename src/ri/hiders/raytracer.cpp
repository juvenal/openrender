/**
 * Project: openRender
 *
 * File: raytracer.cpp
 *
 * Description:
 *   This file implements the functionality for raytracer.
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
//  File				:	raytracer.cpp
//  Classes				:	CRaytracer
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include <vector>

#include "common/diagnostics.h"
#include "common/memory.h"
#include "hiderAbi.hpp"
#include "hiderFrameValue.h"
#include "hiderHost.h"
#include "hiderRegistry.h"
#include "pixelFilter.h"
#include "raytracer.h"
#include "renderer.h"
#include "sampler.h"
#include "shading.h"
#include "state/frameParams.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CPrimaryBundle
// Method				:	CPrimaryBundle
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPrimaryBundle::CPrimaryBundle(int mr, int numSamples, int nExtraChans, const int *sampOrder, int numExtraSamp, const float *sampDefaults) {
    maxPrimaryRays = mr;
    numExtraChannels = 0; // These will be filled in after constuction if needed
    sampleOrder = NULL;
    rayBase = new CPrimaryRay[maxPrimaryRays];
    rays = new CRay *[maxPrimaryRays];
    last = 0;
    depth = 0;
    numRays = 0;
    allSamples = new float[numSamples * maxPrimaryRays];

    float *src = allSamples;
    for (int i = 0; i < maxPrimaryRays; i++, src += numSamples) {
        rayBase[i].samples = src;
    }

    numExtraChannels = nExtraChans;
    sampleOrder = sampOrder;
    numExtraSamples = numExtraSamp;
    sampleDefaults = sampDefaults;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPrimaryBundle
// Method				:	~CPrimaryBundle
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CPrimaryBundle::~CPrimaryBundle() {
    delete[] rayBase;
    delete[] rays;
    delete[] allSamples;
}

///////////////////////////////////////////////////////////////////////
// Function				:	resolveNonComp
// Description			:	Resolve a ray's buffered non-comp AOV samples
//							once its whole continuation chain is known
//							(the ray stopped: opaque hit, miss, or maxRayDepth
//							cap). `pixelHasMatte` is the OR of every buffered
//							hit's matte-ness -- mirrors stochastic.cpp's
//							pixel-wide flag, computed there upfront because
//							the whole fragment list is built before
//							compositing starts (T031/T032; see
//							CBufferedNonCompSample in raytracer.h). Falls back
//							to the film layout's sampleDefaults if nothing passes,
//							mirroring stochastic.cpp's `cSample == NULL`
//							branch.
// Return Value			:	-
// Comments				:
static void resolveNonComp(CPrimaryRay *cRay) {
    if (cRay->nonCompLatched)
        return;

    bool pixelHasMatte = false;
    for (const auto &s : cRay->pendingNonComp) {
        if (s.opacity[0] < 0 || s.opacity[1] < 0 || s.opacity[2] < 0) {
            pixelHasMatte = true;
            break;
        }
    }

    for (const auto &s : cRay->pendingNonComp) {
        CompositeSample sample;
        sample.color = NULL;
        sample.opacity = s.opacity;
        sample.extraSamples = s.extra.data();
        sample.z = 0;

        if (CCompositor::compositeNonComp(cRay->samples + 5, sample, hiderFrameValue().zvisibilityThreshold, pixelHasMatte)) {
            cRay->nonCompLatched = true;
            return;
        }
    }

    const OrFilmLayout &layout = *hiderFilm().layout;
    const int numExtraNonCompChannels = layout.numExtraNonCompChannels;
    const int *nonCompChannelOrder = layout.nonCompChannelOrder;
    for (int es = 0; es < numExtraNonCompChannels; es++) {
        const int sampleOffset = nonCompChannelOrder[es * 4];
        const int numSamples = nonCompChannelOrder[es * 4 + 1];
        float *d = cRay->samples + 5 + sampleOffset;
        const float *s = layout.sampleDefaults + sampleOffset;
        for (int i = 0; i < numSamples; i++)
            *d++ = *s++;
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	resolveDepth
// Description			:	Resolve a ray's z output (samples[4]) from its
//							buffered continuation-hit chain once the chain
//							is known to have stopped, via the shared
//							CCompositor::evaluateDepth (spec
//							008-hider-parity-convergence, S3/T042-T043) --
//							mirrors CStochastic::rasterEnd's per-subsample
//							Z[0] resolution, with `cRay->pendingDepth`
//							standing in for a reyes subsample's fragment
//							list. Min/Max/Avg all resolve identically at this
//							per-ray level (nearest zvisibilityThreshold-
//							passing candidate) -- only Mid's second-candidate
//							search differs, so any non-Mid mode is passed
//							through as Min here, exactly matching
//							stochastic.cpp's own mode-collapsing rule. The
//							cross-sample min/max/avg/mid grid reduction (this
//							function's caller-side analog of reyes's Stage-2
//							switch(depthFilter)) is out of scope here --
//							raytrace has none yet, matching its pre-existing
//							filter-only splat of this channel.
//							`zold` floors Mid's second candidate as
//							CPixel::zold does in reyes: the depth of the
//							nearest surface behind the opaque hit that ended
//							the chain (found by CRaytracer::probeDepth), or
//							clipMax when there is none. With one surface,
//							midpoint depth is then 0.5 * (z + clipMax),
//							Pixie's convention: nothing behind the only
//							surface can receive a shadow.
// Return Value			:	-
// Comments				:
static void resolveDepth(CPrimaryRay *cRay, float zold) {
    const int count = (int)cRay->pendingDepth.size();
    if (count == 0) {
        cRay->samples[4] = C_INFINITY;
        return;
    }

    std::vector<float> zs(count);
    std::vector<float> opacities((size_t)count * 3);
    bool pixelHasMatte = false;

    for (int i = 0; i < count; i++) {
        const CDepthCandidate &c = cRay->pendingDepth[i];
        zs[i] = c.z;
        opacities[i * 3 + 0] = c.opacity[0];
        opacities[i * 3 + 1] = c.opacity[1];
        opacities[i * 3 + 2] = c.opacity[2];
        if (c.opacity[0] < 0 || c.opacity[1] < 0 || c.opacity[2] < 0)
            pixelHasMatte = true;
    }

    const DepthFilterMode mode = (hiderFrameValue().depthFilter == DEPTH_MID) ? DepthFilterMode::Mid : DepthFilterMode::Min;

    cRay->samples[4] = CCompositor::evaluateDepth(zs.data(), opacities.data(), count, mode,
                                                  hiderFrameValue().zvisibilityThreshold, pixelHasMatte, zold);
}

///////////////////////////////////////////////////////////////////////
// Function				:	cameraDepth
// Description			:	Camera-space z of the point at parameter t along
//							a primary ray. Primary rays are built in camera
//							space with a normalized direction, so t itself is
//							the distance along the ray: 1/cos too deep
//							off-axis (GitHub #49). `from` is the lens point
//							for a depth-of-field ray.
// Return Value			:	The camera-space z
// Comments				:
static inline float cameraDepth(const CRay *cRay, float t) {
    return cRay->from[COMP_Z] + t * cRay->dir[COMP_Z];
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	postTraceAction
// Description			:	Post trace action, force shading
// Return Value			:	-
// Comments				:
int CPrimaryBundle::postTraceAction() {
    return TRUE;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	postShade
// Description			:	Record the raytracing results
// Return Value			:	-
// Comments				:
void CPrimaryBundle::postShade(int nr, CRay **r, float **varying) {
    float *Ci = varying[VARIABLE_CI];
    float *Oi = varying[VARIABLE_OI];

    const OrFilmLayout &layout = *hiderFilm().layout;
    const int numExtraCompChannels = layout.numExtraCompChannels;
    const int *compChannelOrder = layout.compChannelOrder;
    const int numExtraNonCompChannels = layout.numExtraNonCompChannels;
    const int *nonCompChannelOrder = layout.nonCompChannelOrder;

    // Per-hit scratch for this depth level's extra AOV samples, keyed by the
    // shared sampleOffset numbering (rendererDisplay.cpp) -- CompositeSample
    // needs a location distinct from CompositeAccumulator::extra (the running
    // total CCompositor::composite() writes into).
    std::vector<float> scratch(numExtraSamples > 0 ? numExtraSamples : 0);

    for (int i = 0; i < nr; i++, Ci += 3, Oi += 3) {
        CPrimaryRay *cRay = (CPrimaryRay *)r[i];
        // A cell hit whose cell is a full holdout (Bxdf, `direct`, M7) is a matte hit like the attribute's: CCellShader::shadeHits says so on the ray
        const bool isMatteHit = (cRay->object->attributes->flags & ATTRIBUTES_FLAGS_MATTE) != 0 || cRay->matteCell;

        for (int es = 0; es < numExtraCompChannels; es++) {
            const int sampleOffset = compChannelOrder[es * 4];
            const int chanSamples = compChannelOrder[es * 4 + 1];
            const int outType = compChannelOrder[es * 4 + 3];
            const float *s = varying[outType] + (size_t)i * chanSamples;
            for (int k = 0; k < chanSamples; k++)
                scratch[sampleOffset + k] = s[k];
        }
        for (int es = 0; es < numExtraNonCompChannels; es++) {
            const int sampleOffset = nonCompChannelOrder[es * 4];
            const int chanSamples = nonCompChannelOrder[es * 4 + 1];
            const int outType = nonCompChannelOrder[es * 4 + 3];
            const float *s = varying[outType] + (size_t)i * chanSamples;
            for (int k = 0; k < chanSamples; k++)
                scratch[sampleOffset + k] = s[k];
        }

        // Matte is CCompositor's negative-opacity convention; negating Oi
        // here reproduces the old ropacity carve-out math bit-for-bit (see
        // compositor.cpp) while also gaining the matte AOV holdout for free.
        vector sOpacity;
        if (isMatteHit) {
            sOpacity[0] = -Oi[0];
            sOpacity[1] = -Oi[1];
            sOpacity[2] = -Oi[2];
        }
        else {
            movvv(sOpacity, Oi);
        }

        CompositeSample sample;
        sample.color = Ci;
        sample.opacity = sOpacity;
        sample.extraSamples = scratch.data();
        sample.z = cameraDepth(cRay, cRay->t);

        if (depth == 0) {
            CCompositor::begin(cRay->acc, cRay->samples + 5);
            cRay->pendingNonComp.clear();
            cRay->pendingDepth.clear();
            cRay->nonCompLatched = false;
        }

        CCompositor::composite(cRay->acc, sample);

        // pixelHasMatte can't be resolved yet -- a farther hit not seen
        // until a later depth can retroactively change which threshold
        // formula this and every other buffered hit should use (see
        // resolveNonComp()). Buffer this hit and defer the decision until
        // the chain is known to have stopped. Skip entirely when there are
        // no non-comp AOVs to resolve -- nothing for resolveNonComp() to
        // latch, so the buffering would be pure per-ray heap traffic.
        if (!cRay->nonCompLatched && numExtraNonCompChannels > 0) {
            CBufferedNonCompSample entry;
            movvv(entry.opacity, sOpacity);
            entry.extra = scratch;
            cRay->pendingNonComp.push_back(std::move(entry));
        }

        // Unlike pendingNonComp above, this buffers unconditionally: z is
        // always output, and Mid mode's evaluateDepth() needs the whole
        // front-to-back list even past a first passing candidate (see
        // resolveDepth()).
        {
            CDepthCandidate dc;
            dc.z = sample.z;
            movvv(dc.opacity, sOpacity);
            cRay->pendingDepth.push_back(dc);
        }

        const bool transparent = (Oi[0] < hiderFrameValue().opacityThreshold[0]) ||
                                 (Oi[1] < hiderFrameValue().opacityThreshold[1]) ||
                                 (Oi[2] < hiderFrameValue().opacityThreshold[2]);

        if (transparent) {
            rays[last++] = cRay;
        }
        else {
            movvv(cRay->samples, cRay->acc.color);
            resolveNonComp(cRay);

            // Midpoint depth needs the surface behind this opaque hit, which
            // the chain never reaches: CRaytracer::probeDepth finds it once
            // the bundle is done and resolves the depth then (GitHub #47).
            if (hiderFrameValue().depthFilter == DEPTH_MID)
                cRay->depthProbe = true;
            else
                resolveDepth(cRay, hiderFrameValue().clipMax);
        }

        cRay->samples[3] = (float)((cRay->acc.opacity[0] + cRay->acc.opacity[1] + cRay->acc.opacity[2]) * 0.333333333);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	CRaytracer
// Description			:	Ctor
// Return Value			:	-
// Comments				:
void CPrimaryBundle::postShade(int nr, CRay **r) {
    if (depth == 0) {
        for (int i = 0; i < nr; i++) {
            CPrimaryRay *cRay = (CPrimaryRay *)r[i];

            cRay->samples[0] = 0;
            cRay->samples[1] = 0;
            cRay->samples[2] = 0;
            cRay->samples[3] = 0;
            cRay->samples[4] = C_INFINITY;
        }

        // zero the extra samples
        if (numExtraSamples > 0) {
            for (int j = 0; j < nr; j++) {
                float *d = ((CPrimaryRay *)r[j])->samples + 5;
                const float *src = sampleDefaults;
                for (int i = 0; i < numExtraSamples; i++)
                    *d++ = *src++;
            }
        }
    }
    else {
        for (int i = 0; i < nr; i++) {
            CPrimaryRay *cRay = (CPrimaryRay *)r[i];

            movvv(cRay->samples, cRay->acc.color);
            resolveNonComp(cRay);
            resolveDepth(cRay, hiderFrameValue().clipMax);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	CRaytracer
// Description			:	Ctor
// Return Value			:	-
// Comments				:
void CPrimaryBundle::post() {
    numRays = last;
    last = 0;
    depth++;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	CRaytracer
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CRaytracer::CRaytracer(int thread, const openrender::ICamera &cam) : CHider(thread), primaryBundle(hiderFrameValue().shootStep, hiderFrameValue().numSamples, hiderFilm().layout->numExtraChannels, hiderFilm().layout->sampleOrder, hiderFrameValue().numExtraSamples, hiderFilm().layout->sampleDefaults), camera(cam) {
    hiderHost().requirePrimaryVisibleRays();

    const OrFilmFilter &filter = *hiderFilm().filter; // the frame's pixel filter, bound once
    const int xoffset = (int)ceil((filter.width - 1) * 0.5f);
    const int yoffset = (int)ceil((filter.height - 1) * 0.5f);
    const int xpixels = hiderFrameValue().bucketWidth + 2 * xoffset;
    const int ypixels = hiderFrameValue().bucketHeight + 2 * yoffset;

    fbContribution = new float[xpixels * ypixels];
    fbPixels = new float[xpixels * ypixels * hiderFrameValue().numSamples];
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	attachCellShader
// Description			:	Share the frame's cell shader (spec 054): camera hits are shaded through it when the frame's Option asks for cells
// Return Value			:	-
// Comments				:
void CRaytracer::attachCellShader(const std::shared_ptr<CCellShader> &shader, bool setLayout) {
    if (setLayout) {
        // The channels the primary bundle composites: the varying slot of each (sampleOrder holds variableEntry, numSamples pairs, one per extra
        // channel, the same slots postShade() reads for the compositing and the non-compositing channels)
        std::vector<CCellShader::SChannel> channels;
        for (int i = 0; i < primaryBundle.numExtraChannels; i++)
            channels.push_back({primaryBundle.sampleOrder[i * 2], primaryBundle.sampleOrder[i * 2 + 1]});
        shader->setChannels(channels);
    }
    cellShaderOwner = shader;
    cellShader = shader.get();
    cellBundle = &primaryBundle;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	~CRaytracer
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CRaytracer::~CRaytracer() {
    delete[] fbContribution;
    delete[] fbPixels;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	replace
// Description			:	Replace the occurance of a pointer with another
// Return Value			:	-
// Comments				:
void CRaytracer::renderingLoop() {
    int left;
    int top;
    SHiderWorkUnit job;

    memBegin(context.threadMemory);

    // While not done
    while (TRUE) {

        // Get the job from the renderer
        job = hiderHost().nextWork(context.thread);

        // Process the job
        if (job.kind == SHiderWorkUnit::End) {

            // End the context
            break;
        }
        else if (job.kind == SHiderWorkUnit::Bucket) {
            const int x = job.xBucket;
            const int y = job.yBucket;

            assert(x < hiderFrameValue().xBuckets);
            assert(y < hiderFrameValue().yBuckets);

            context.currentXBucket = x;
            context.currentYBucket = y;

            left = x * hiderFrameValue().bucketWidth;
            top = y * hiderFrameValue().bucketHeight;
            int availableWidth2 = hiderFrameValue().xPixels - left;
            int width;
            if (hiderFrameValue().bucketWidth < availableWidth2) {
                width = hiderFrameValue().bucketWidth;
            }
            else {
                width = availableWidth2;
            }
            int availableHeight2 = hiderFrameValue().yPixels - top;
            int height;
            if (hiderFrameValue().bucketHeight < availableHeight2) {
                height = hiderFrameValue().bucketHeight;
            }
            else {
                height = availableHeight2;
            }

            // Sample the framebuffer
            sample(left, top, width, height);

            // Flush the data to the out devices
            // (and, for a netrender, the bucket's data channels: the host does both, in this order)
            hiderHost().commitBucket({left, top, width, height, fbPixels, context.currentXBucket, context.currentYBucket});

            context.currentXBucket++;
            if (context.currentXBucket == hiderFrameValue().xBuckets) {
                context.currentXBucket = 0;
                context.currentYBucket++;
            }
        }
        else {
            error(CODE_BUG, "Invalid job for the hider\n");
        }
    }

    memEnd(context.threadMemory);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	sampleFi
// Description			:	Samples a rectangular array of pixels
// Return Value			:	-
// Comments				:
void CRaytracer::sample(int left, int top, int xpixels, int ypixels) {
    const openrender::FrameParams &fp = openrender::frameParams();

    int maxShading = primaryBundle.maxPrimaryRays;
    int i, j;
    const int xsamples = xpixels * fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    const int ysamples = ypixels * fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;
    CPrimaryRay *rays = primaryBundle.rayBase;
    CRay **rayPointers = primaryBundle.rays;
    CPrimaryRay *cRay;
    const float invXsamples = 1 / (float)fp.sampling.nx;
    const float invYsamples = 1 / (float)fp.sampling.ny;

    const bool sampleMotion = (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) != 0;

    // The camera values come from the sampler's camera slots (spec 039, R3.1), indexed by
    // the absolute subpixel (left/top are pixels here, so the bucket's first subpixel is
    // left * nx - xSampleOffset), exactly as reyes computes them. The primary ray keeps
    // its camera importance and key.
    const openrender::sampling::CSamplingConfig &samplingCfg = context.samplingConfig();
    const bool wantLens = (hiderFrameValue().flags & OPTIONS_FLAGS_FOCALBLUR) != 0;
    const int xSampleOffset = hiderFrameValue().xSampleOffset, ySampleOffset = hiderFrameValue().ySampleOffset;

    // Clear the framebuffer
    for (i = 0; i < (xpixels * ypixels); i++) {
        fbContribution[i] = 0;
        fbPixels[i] = 0;
    }
    for (; i < (xpixels * ypixels * hiderFrameValue().numSamples); i++) {
        fbPixels[i] = 0;
    }

    // Generate the image
    {
        int numShading = 0;
        int x, y;
        cRay = rays;

        for (j = 0; j < ysamples; j += 8) {
            for (i = 0; i < xsamples; i += 8) {
                int myLimit = ysamples - j;
                int my;
                if (8 < myLimit) {
                    my = 8;
                }
                else {
                    my = myLimit;
                }
                int mxLimit = xsamples - i;
                int mx;
                if (8 < mxLimit) {
                    mx = 8;
                }
                else {
                    mx = mxLimit;
                }
                for (y = 0; y < my; y++) {
                    for (x = 0; x < mx; x++) {
                        // The time stratum is the sample's index in its pixel, as in the
                        // stochastic hider (CSampler::cameraSample).
                        const int nx = fp.sampling.nx;
                        const int ny = fp.sampling.ny;
                        // `left`/`top` count from the rendered window; adding the crop's origin
                        // makes the subpixel absolute in the full image (spec 039, T116)
                        const CSampleValue jitterSample = CSampler::cameraSample(samplingCfg, context.cameraSeeds(), CSampler::raytraceAbsSub(left + samplingCfg.originX, nx, hiderFrameValue().xSampleOffset, i + x),
                                                                                 CSampler::raytraceAbsSub(top + samplingCfg.originY, ny, hiderFrameValue().ySampleOffset, j + y), wantLens);

                        // The location from the window's origin, for the splat (x, y), and in the full
                        // image, for the projection (xAbs, yAbs): the full image's position is summed
                        // from the sample's own pixel (T124), not from its bucket's origin, so the same
                        // subpixel gets the same bits in every window (a crop splits the bucket grid
                        // differently from the full frame)
                        cRay->x = (float)left + (float)(i + x - xSampleOffset + jitterSample.jitterX) * invXsamples; // Center the sample location in the pixel
                        cRay->y = (float)top + (float)(j + y - ySampleOffset + jitterSample.jitterY) * invYsamples;
                        {
                            const int absSubX = CSampler::raytraceAbsSub(left + samplingCfg.originX, nx, xSampleOffset, i + x);
                            const int absSubY = CSampler::raytraceAbsSub(top + samplingCfg.originY, ny, ySampleOffset, j + y);
                            cRay->xAbs = (float)openrender::sampling::floorDiv(absSubX, nx) +
                                         (float)(openrender::sampling::floorMod(absSubX, nx) + jitterSample.jitterX) * invXsamples;
                            cRay->yAbs = (float)openrender::sampling::floorDiv(absSubY, ny) +
                                         (float)(openrender::sampling::floorMod(absSubY, ny) + jitterSample.jitterY) * invYsamples;
                        }
                        cRay->time = sampleMotion ? jitterSample.timeStratum : 0.0f;
                        cRay->lensU = jitterSample.lensU;
                        cRay->lensV = jitterSample.lensV;
                        cRay->jimp = jitterSample.importance;
                        cRay->key = jitterSample.key;
                        cRay->depth = 0;
                        cRay->cameraImportance = true;

                        rayPointers[numShading++] = cRay;
                        cRay++;

                        if (numShading >= maxShading) {
                            computeSamples(rays, numShading);
                            splatSamples(rays, numShading, left, top, xpixels, ypixels);
                            cRay = rays;
                            numShading = 0;
                        }
                    }
                }
            }
        }

        // Shade the leftover samples
        if (numShading > 0) {
            computeSamples(rays, numShading);
            splatSamples(rays, numShading, left, top, xpixels, ypixels);
        }
    }

    // Normalize each pixel by accumulated filter weights (both modes).
    // Precomputed kernel sums to 1 per sample, but multiple samples accumulate
    // per pixel; fbContribution tracks the true total weight applied.
    CPixelFilterAccumulator::normalizeByWeight(fbPixels, fbContribution, xpixels * ypixels, hiderFrameValue().numSamples);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	computeSamples
// Description			:	Raytrace the sample locations
// Return Value			:	-
// Comments				:
void CRaytracer::computeSamples(CPrimaryRay *rays, int numShading) {
    CPrimaryRay *cRay = rays;

    // Every primary ray comes from the camera layer (spec 028): the film position in the full
    // image's pixels (a crop projects as the full frame does), the shutter fraction and the lens
    // point that sample() drew for this ray. cRay->time is pre-assigned with stratified sampling
    // in sample(); the camera passes it through unchanged.
    for (int i = numShading; i > 0; i--, cRay++) {
        const float lens[2] = {cRay->lensU, cRay->lensV};
        const openrender::CameraRay r = camera.generateRay(cRay->xAbs, cRay->yAbs, cRay->time, lens);

        movvv(cRay->from, r.from);
        movvv(cRay->dir, r.dir);
        cRay->da = r.da;
        cRay->db = r.db;

        cRay->t = C_INFINITY;
        cRay->flags = ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
        cRay->tmin = 0;
        cRay->depthProbe = false;
    }

    // Camera motion blur is handled entirely by the per-object xform interpolation in
    // motion::transformRay (motion.h): addObject() sets privXform->next for each static object
    // when cameraHasMotion, and transformRay lerps between xform->to and xform->next->to at
    // cRay->time. No explicit ray transformation is needed here -- applying one would
    // double-count the camera motion and cancel the blur.

    // Actually raytrace
    primaryBundle.numRays = numShading;
    primaryBundle.last = 0;
    primaryBundle.depth = 0;
    traceGroups(&primaryBundle);

    if (hiderFrameValue().depthFilter == DEPTH_MID)
        probeDepth(rays, numShading);

    numRaytraceRays += numShading;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	probeDepth
// Description			:	Resolve midpoint depth for the rays whose chain
//							stopped on an opaque hit. Reyes floors the second
//							candidate with CPixel::zold, the depth of the
//							nearest surface behind the opaque one; the ray
//							chain never continues past an opaque hit, so a
//							depth-only probe (traced, never shaded) finds that
//							surface here (GitHub #47).
// Return Value			:	-
// Comments				:	The probe is traced exactly as a continuation ray
//							(CShadingContext::trace's transparency loop): from
//							just past the hit to C_INFINITY, keeping the ray's
//							origin, direction, time and visibility flags, so
//							motion, depth of field and Sides behave as for the
//							camera ray. Like a continuation ray, it does not
//							re-apply user clip planes.
void CRaytracer::probeDepth(CPrimaryRay *rays, int numShading) {
    CPrimaryRay *cRay = rays;

    for (int i = numShading; i > 0; i--, cRay++) {
        if (!cRay->depthProbe)
            continue;

        cRay->tmin = cRay->t + C_EPSILON;
        cRay->t = C_INFINITY;
        traceRayImpl(context, (CRay *)cRay);

        const float zold = (cRay->object != NULL) ? cameraDepth(cRay, cRay->t) : hiderFrameValue().clipMax;
        cRay->depthProbe = false;
        resolveDepth(cRay, zold);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRaytracer
// Method				:	splatSamples
// Description			:	Splat the samples on the image
// Return Value			:	-
// Comments				:
void CRaytracer::splatSamples(CPrimaryRay *samples, int numShading, int left, int top, int xpixels, int ypixels) {
    const openrender::FrameParams &fp = openrender::frameParams();

    const OrFilmFilter &filter = *hiderFilm().filter; // the frame's pixel filter, bound once (no call in the loops below)
    const int pw = (int)ceil((filter.width - 1) * 0.5f);
    const int ph = (int)ceil((filter.height - 1) * 0.5f);
    const int filterWidth = fp.sampling.nx + 2 * hiderFrameValue().xSampleOffset;
    const int filterHeight = fp.sampling.ny + 2 * hiderFrameValue().ySampleOffset;

    // Process each sample
    for (int i = 0; i < numShading; i++, samples++) {
        const float x = samples->x;
        const float y = samples->y;
        float *fbs = samples->samples;
        int pixelX, pixelY;
        int ix = (int)floor(x);
        int iy = (int)floor(y);
        int pl = ix - pw;
        int pr = ix + pw;
        int pt = iy - ph;
        int pb = iy + ph;

        if (left > pl) {
            pl = left;
        }
        if (top > pt) {
            pt = top;
        }
        int rightBound = left + xpixels - 1;
        if (rightBound < pr) {
            pr = rightBound;
        }
        int bottomBound = top + ypixels - 1;
        if (bottomBound < pb) {
            pb = bottomBound;
        }

        if (filter.mode == CRenderer::FILTER_MODE_PRECOMPUTED) {
            const float halfFilterWidth = filterWidth * 0.5f;
            const float halfFilterHeight = filterHeight * 0.5f;
            for (pixelY = pt; pixelY <= pb; pixelY++) {
                for (pixelX = pl; pixelX <= pr; pixelX++) {
                    const int px = (int)floor((pixelX + 0.5f - x) * fp.sampling.nx + halfFilterWidth);
                    const int py = (int)floor((pixelY + 0.5f - y) * fp.sampling.ny + halfFilterHeight);

                    // A pixel whose centre lies outside the kernel window gets no weight from this sample, as
                    // no subsample of the reyes rasterizer outside the window reaches it (GitHub #383); the
                    // edge cell's weight is not a stand-in for it
                    if (px < 0 || px >= filterWidth || py < 0 || py >= filterHeight)
                        continue;
                    const float contribution = CPixelFilterAccumulator::precomputedWeight(filter.kernel, px, py, filterWidth);
                    const int pixelIdx = (pixelY - top) * xpixels + pixelX - left;

                    assert((top + ypixels) > pixelY);
                    assert((left + xpixels) > pixelX);

                    fbContribution[pixelIdx] += contribution;

                    CPixelFilterAccumulator::splat(&fbPixels[pixelIdx * hiderFrameValue().numSamples], fbs, hiderFrameValue().numSamples, contribution);
                }
            }
        }
        else {
            const float halfFilterWidth = filterWidth * 0.5f;
            const float halfFilterHeight = filterHeight * 0.5f;
            float cx, cy;
            for (cy = pt + 0.5f - y, pixelY = pt; pixelY <= pb; pixelY++, cy++) {
                for (cx = pl + 0.5f - x, pixelX = pl; pixelX <= pr; pixelX++, cx++) {
                    // Same window as the precomputed kernel's: the filter function itself is not bounded by its
                    // width (the gaussian is not), and reyes only evaluates it at the window's subsamples (GitHub #383)
                    if (fabsf(cx) * fp.sampling.nx > halfFilterWidth || fabsf(cy) * fp.sampling.ny > halfFilterHeight)
                        continue;

                    const float contribution = filter.function(cx, cy, filter.width, filter.height);
                    const int pixelIdx = (pixelY - top) * xpixels + pixelX - left;

                    assert((top + ypixels) > pixelY);
                    assert((left + xpixels) > pixelX);

                    // Save the contribution for later normalization
                    fbContribution[pixelIdx] += contribution;

                    // Accumulate the pixel filter results
                    CPixelFilterAccumulator::splat(&fbPixels[pixelIdx * hiderFrameValue().numSamples], fbs, hiderFrameValue().numSamples, contribution);
                }
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// The registration table of this hider (spec 030, contracts/hider-registration.md "Built-in registrations")
namespace {

    // Spec 042 (T076, FR-003): the raytrace hider answers light-sampling (its contexts own the light service, 041), ray-occlusion (its tracer answers ITracer::occluded) and surface-closures
    // (a Bxdf's trees reach the integrator through the deferred capture and the frame consumer), the three capabilities the direct integrator requires
    const OrCapability kRaytraceProvides[] = {{OR_CAP_DISPLAY_OUTPUT, OR_CAP_VERSION},   {OR_CAP_DISPLAY_CHANNELS, OR_CAP_VERSION}, {OR_CAP_LIGHT_SAMPLING, OR_CAP_VERSION},
                                              {OR_CAP_RAY_OCCLUSION, OR_CAP_VERSION},    {OR_CAP_SURFACE_CLOSURES, OR_CAP_VERSION}};

    // The frame's cell shader (spec 054): thread 0, in the single-threaded frame setup, creates it; the other threads take a reference. Held weakly
    // here so that the frame's hiders own it and it goes with the last of them, before the surfaces it holds references to
    std::weak_ptr<CCellShader> frameCellShader;

    OrHiderInstance *raytraceCreate(const OrHiderCreateInfo *info) {
        const SHiderFrame &frame = frameOf(info->frame);
        CRaytracer *hider = new CRaytracer(info->thread, *frame.camera);

        std::shared_ptr<CCellShader> shader;
        if (info->thread == 0) {
            shader = std::make_shared<CCellShader>();

            frameCellShader = shader;
        }
        else
            shader = frameCellShader.lock();
        if (shader)
            hider->attachCellShader(shader, info->thread == 0);

        return instanceOf(hider);
    }

    void raytraceDestroy(OrHiderInstance *instance) {
        delete hiderOf(instance);
    }

    const OrHiderTable kRaytraceTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION},
        "raytrace",
        nullptr,
        0,
        kRaytraceProvides,
        5,
        OR_HIDER_DISPATCH_BUCKETS,
        nullptr,
        raytraceCreate,
        raytraceDestroy,
    };

} // namespace

const OrHiderTable *orHiderTableRaytrace() {
    return &kRaytraceTable;
}
