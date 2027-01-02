/**
 * Project: openRender
 *
 * File: renderer.cpp
 *
 * Description:
 *   This file implements the functionality for renderer.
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
//  File				:	renderer.cpp
//  Classes				:	CRenderer
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <math.h>
#include <string.h>

#include <chrono>

#include "shadeop/shadeopModule.h"
#include "include/logging.hpp"

#include "brickmap.h"
#include "curves.h"
#include "delayed.h"
#include "dlobject.h"
#include "common/cancel.h"
#include "common/diagnostics.h"
#include "implicitSurface.h"
#include "irradianceCache.h"
#include "common/memory.h"
#include "netFileMapping.h"
#include "noise.h"
#include "object.h"
#include "patches.h"
#include "photonMap.h"
#include "pl.h"
#include "points.h"
#include "polygons.h"
#include "quadrics.h"
#include "common/random.h"
#include "ray.h"
#include "remoteChannel.h"
#include "proceduralModules.h"
#include "emitterRegistry.h"
#include "hider.h"
#include "libshader/closures/closureFrame.h"
#include "libshader/lights/lightSeam.h"
#include "hiderAbi.hpp"
#include "frameObserver.h"
#include "hiderFrameValue.h"
#include "hiderRegistry.h"
#include "renderer.h"
#include "rendererContext.h"
#include "rendererFrame.h"
#include "rendererHost.h"
#include "rendererLightFrame.h"
#include "rendererProcedures.h"
#include "rendererTransport.h"
#include "transport/integratorRegistry.h"
#include "ri.h"
#include "ri_config.h"
#include "rib.h"
#include "searchPathResolver.h"
#include "shader.h"
#include "shaderRefs.h"
#include "common/stats.h"
#include "subdivisionCreator.h"
#include "texmake.h"
#include "texture.h"
#include "textureSystem.h"
#include "xform.h"

// Defined in rendererShadingServices.cpp: register / deregister the renderer
// services with the shading engine for the lifetime of the renderer
void rendererShadingServicesInit();
void rendererShadingServicesShutdown();

// CRenderer's static data member definitions and the coordinate/color system
// name constants live in rendererStatics.cpp -- see that file's header
// comment for why this file (the actual render pipeline) is excluded from a
// ribVector build while rendererStatics.cpp is not.

namespace {

    // The wall clock in seconds, for the frame's wallTime (spec 067): a steady clock, so a change of the system time does not reach it
    double wallSeconds() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void collectQuantity(void *state, const SStatsQuantity &quantity) {
        static_cast<std::vector<SStatsQuantity> *>(state)->push_back(quantity);
    }

} // namespace

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	beginRenderer
// Description			:	Begin the renderer
// Return Value			:	-
// Comments				:
void CRenderer::beginRenderer(CRendererContext *c, const char *ribFile, const char *riNetString) {
    const float startTime = osCPUTime();

    // Save the context
    context = c;

    // Build the hider and integrator registries now (spec 030): their registration reports, if any, are raised once per
    // process, at the first RiBegin, through the sink installed by then
    (void)hiderRegistry().size();
    (void)integratorRegistry().size();

    // Reset the stats
    stats.reset();

    // The frame index counts the world blocks of this session (spec 067)
    frameBlocksBegun = 0;
    frameIndex = 0;

    // Init the global memory
    globalArena.init();

    // Create the synchronization objects
    initMutexes();

    // Init the files
    initFiles();

    // Init the declarations
    initDeclarations();

    // Register the renderer services before anything loads a shader: shader
    // loading resolves its globals through them, and the Imager and default
    // shaders load before the first frame
    rendererShadingServicesInit();

    // The DynamicLoad expansion of the Scene Interface's hook (spec 037); removed in endRenderer(), like the services
    rendererProceduresInit();

    // Init the network (if applicable)
    initNetwork(ribFile, riNetString);

    // Init the light sources we use
    allLights = new CArray<CShaderInstance *>;
    lightFrameBeginRenderer(); // spec 041: the frame mark is 0, nothing is active yet

    // Record the start overhead
    stats.rendererStartOverhead = osCPUTime() - startTime;

    // Create a temporary directory for the lifetime of the renderer
    // Make the temporary directory pid-unique in case we have more than one on a given host
    osTempdir(temporaryPath, OS_MAX_PATH_LENGTH);

    // Good to rock and roll
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	endRenderer
// Description			:	End the renderer
// Return Value			:	-
// Comments				:
void CRenderer::endRenderer() {
    // The frame's light state, if a frame never ended: before the end-of-session check, which a counted reference kept past it would fail (spec 041)
    lightFrameShutdown();

    // Ditch the allocated lights
    CShaderInstance **array = allLights->array;
    int size = allLights->numItems;
    int i;

    for (i = 0; i < size; i++)
        array[i]->detach();
    delete allLights;

    // Init the network
    shutdownNetwork();

    // Init the declarations
    shutdownDeclarations();

    // Init the files
    shutdownFiles();

    // Remove the DynamicLoad hook, dropping any frame reference a frame that never ended still holds
    rendererProceduresShutdown();

    // Cleanup the parser
    parserCleanup();

    // Delete the synchronization objects
    shutdownMutexes();

    // Turn off the memory manager
    globalArena.tini();

    // Check the stats for memory leaks
    stats.check();

    // Last: nothing above may look up a renderer service after this
    rendererShadingServicesShutdown();
}

// The frame's closure object (spec 035): made in beginFrame() before the hider-creation loop, deleted in endFrame()
static openrender::shading::ClosureFrame *s_closureFrame = nullptr;

///////////////////////////////////////////////////////////////////////
// Function				:	copyOptions
// Description			:	Make a local copy of the options
// Return Value			:	-
// Comments				:
static void copyOptions(const COptions *o) {
    CRenderer::xres = o->xres;
    CRenderer::yres = o->yres;
    CRenderer::frame = o->frame;
    CRenderer::pixelAR = o->pixelAR;
    CRenderer::frameAR = o->frameAR;
    CRenderer::cropLeft = o->cropLeft;
    CRenderer::cropRight = o->cropRight;
    CRenderer::cropTop = o->cropTop;
    CRenderer::cropBottom = o->cropBottom;
    CRenderer::screenLeft = o->screenLeft;
    CRenderer::screenRight = o->screenRight;
    CRenderer::screenTop = o->screenTop;
    CRenderer::screenBottom = o->screenBottom;
    CRenderer::clipMin = o->clipMin;
    CRenderer::clipMax = o->clipMax;
    CRenderer::pixelVariance = o->pixelVariance;
    CRenderer::jitter = o->jitter;
    CRenderer::hider = o->hider;
    CRenderer::archivePath = o->archivePath;
    CRenderer::proceduralPath = o->proceduralPath;
    CRenderer::texturePath = o->texturePath;
    CRenderer::shaderPath = o->shaderPath;
    CRenderer::displayPath = o->displayPath;
    CRenderer::modulePath = o->modulePath;
    CRenderer::geometryPath = o->geometryPath;
    CRenderer::pixelXsamples = o->pixelXsamples;
    CRenderer::pixelYsamples = o->pixelYsamples;
    CRenderer::samplingBackend = o->samplingBackend;
    CRenderer::samplingSeed = o->samplingSeed;
    CRenderer::gamma = o->gamma;
    CRenderer::gain = o->gain;
    CRenderer::pixelFilterWidth = o->pixelFilterWidth;
    CRenderer::pixelFilterHeight = o->pixelFilterHeight;
    CRenderer::pixelFilter = o->pixelFilter;
    CRenderer::pixelFilterMode = o->pixelFilterMode;
    memcpy(CRenderer::colorQuantizer, o->colorQuantizer, 5 * sizeof(float));
    memcpy(CRenderer::depthQuantizer, o->depthQuantizer, 5 * sizeof(float));
    movvv(CRenderer::opacityThreshold, o->opacityThreshold);
    movvv(CRenderer::zvisibilityThreshold, o->zvisibilityThreshold);
    CRenderer::displays = o->displays;
    CRenderer::clipPlanes = o->clipPlanes;
    CRenderer::relativeDetail = o->relativeDetail;
    CRenderer::projection = o->projection;
    CRenderer::fov = o->fov;
    CRenderer::nColorComps = o->nColorComps;
    CRenderer::fromRGB = o->fromRGB;
    CRenderer::toRGB = o->toRGB;
    CRenderer::fstop = o->fstop;
    CRenderer::focallength = o->focallength;
    CRenderer::focaldistance = o->focaldistance;
    CRenderer::shutterOpen = o->shutterOpen;
    CRenderer::shutterClose = o->shutterClose;
    CRenderer::flags = o->flags;

    CRenderer::endofframe = o->endofframe;
    CRenderer::filelog = o->filelog;
    CRenderer::numThreads = o->numThreads;
    CRenderer::maxTextureSize = o->maxTextureSize;
    CRenderer::maxBrickSize = o->maxBrickSize;
    CRenderer::maxGridSize = o->maxGridSize;
    CRenderer::maxRayDepth = o->maxRayDepth;
    CRenderer::maxPhotonDepth = o->maxPhotonDepth;
    CRenderer::bucketWidth = o->bucketWidth;
    CRenderer::bucketHeight = o->bucketHeight;
    CRenderer::netXBuckets = o->netXBuckets;
    CRenderer::netYBuckets = o->netYBuckets;
    CRenderer::threadStride = o->threadStride;
    CRenderer::geoCacheSize = o->geoCacheMemory;
    CRenderer::maxEyeSplits = o->maxEyeSplits;
    CRenderer::tsmThreshold = o->tsmThreshold;
    CRenderer::causticIn = o->causticIn;
    CRenderer::causticOut = o->causticOut;
    CRenderer::globalIn = o->globalIn;
    CRenderer::globalOut = o->globalOut;
    CRenderer::numEmitPhotons = o->numEmitPhotons;
    CRenderer::shootStep = o->shootStep;
    CRenderer::depthFilter = o->depthFilter;

    CRenderer::userOptions = &(o->userOptions);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	acquireWorldAttributes
// Description			:	What a hider's create asks for through SHiderFrame (the photon hider needs the world attributes)
// Return Value			:	The world-level attributes, for the hider to copy
// Comments				:
static CAttributes *acquireWorldAttributes(void *host) {
    return static_cast<CRendererContext *>(host)->getAttributes(TRUE);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	beginFrame
// Description			:	Begin a frame / compute misc data
// Return Value			:	-
// Comments				:
void CRenderer::beginFrame(const COptions *o, CAttributes *a, CXform *x) {
    int i;

    // Record the frame start time
    stats.frameStartTime = osCPUTime();
    frameWallStart = wallSeconds();

    // The frame's index (spec 067): this world block after the ones a frame range left out and the ones already begun
    frameBlocksBegun++;
    frameIndex = frameBlocksBegun + RiSkippedWorldBlocks();
    finishedOutputs.clear();

    // The frame's data files are written until a request to cancel cuts it (spec 067, M1)
    bucketJobsGiven = 0;
    frameCutByCancel = false;
    setDiscardFrameData(false);

    // Create a checkpoint in the global memory
    arenaSave(frameCheckpoint, globalArena);

    // Make a local copy of the options
    copyOptions(o);

    // The lights active at WorldBegin and the attributes it begins with, for the frame's LightFrame (spec 041): released in endFrame() on every path
    lightFrameBegin(a);

    // The emitter registry of the frame's area lights: before any world-block statement runs (spec 057)
    beginEmitterFrame(o);

    // Capture active imager shader for this frame
    imagerShader = shaderInstanceOf(o->imager);
    if (imagerShader)
        log_info("beginFrame: imager shader active");
    else
        log_debug("beginFrame: no imager shader");

    // This is the memory we allocate our junk from (only permenant stuff for the entire frame)
    frameFiles = new CTrie<CFileResource *>;
    framePhotonMaps = new CArray<CPhotonMap *>;
    frameTemporaryFiles = NULL;

    // Save the world xform
    world = x;
    world->attach();
    movmm(fromWorld, x->from);
    movmm(toWorld, x->to);

    // Store camera motion endpoint (shutter close, t=1).
    // If there is no pre-world MotionBegin, both endpoints are identical.
    if (x->next != NULL) {
        movmm(fromWorld1, x->next->from);
        movmm(toWorld1, x->next->to);
        cameraHasMotion = true;

        // Decompose relative motion (cam_t0 -> cam_t1) into rotation quaternion
        // and translation so the rasterizer can do slerp-based arc interpolation.
        // relMotion = (world->cam at t=1) * (cam->world at t=0) = cam_t0->cam_t1
        matrix relMotion;
        mulmm(relMotion, fromWorld1, toWorld);

        relTrans[0] = relMotion[element(0, 3)];
        relTrans[1] = relMotion[element(1, 3)];
        relTrans[2] = relMotion[element(2, 3)];

        // qfromR reads only the top-left 3×3 rotation block, ignoring translation.
        qfromR(relRotQ, relMotion);
        normalizeq(relRotQ);

        // Detect non-trivial rotation: identity quaternion is (0,0,0,1).
        // Compute squared distance from identity in quaternion space.
        const float dq = relRotQ[0] * relRotQ[0] + relRotQ[1] * relRotQ[1] +
                         relRotQ[2] * relRotQ[2] + (relRotQ[3] - 1.0f) * (relRotQ[3] - 1.0f);
        cameraHasRotation = (dq > 1e-8f);

        // Pure rotation (no translation over the shutter): the raster-space
        // motion is a z-independent homography, so the stochastic rasterizer
        // can inverse-rotate each sample once instead of forward-transforming
        // every quad per sample (see stochasticQuad.h fast path).
        cameraRotationOnly = cameraHasRotation &&
                             (fabsf(relTrans[0]) + fabsf(relTrans[1]) + fabsf(relTrans[2]) < 1e-5f);
    }
    else {
        movmm(fromWorld1, x->from);
        movmm(toWorld1, x->to);
        cameraHasMotion = false;
        cameraHasRotation = false;
        cameraRotationOnly = false;
    }

    assert(pixelXsamples > 0);
    assert(pixelYsamples > 0);

    // Compute some stuff
    if (flags & OPTIONS_FLAGS_CUSTOM_FRAMEAR) {
        const float ar = xres * pixelAR / (float)yres;

        // Update the resolution as necessary
        if (frameAR > ar) {
            yres = (int)(xres * pixelAR / frameAR);
        }
        else {
            xres = (int)(frameAR * yres / pixelAR);
        }
    }
    else {
        frameAR = xres * pixelAR / (float)yres;
    }

    if (flags & OPTIONS_FLAGS_CUSTOM_SCREENWINDOW) {
        // The user explicitly entered the screen window, so we don't have to make sure it matches the frame aspect ratio
    }
    else {
        if (frameAR > (float)1.0) {
            screenTop = 1.0f;
            screenBottom = -1.0f;
            screenLeft = -frameAR;
            screenRight = frameAR;
        }
        else {
            screenTop = 1 / frameAR;
            screenBottom = -1 / frameAR;
            screenLeft = -1.0f;
            screenRight = 1.0f;
        }
    }

    // Compute the image plane depth
    if (projection == OPTIONS_PROJECTION_PERSPECTIVE) {
        imagePlane = (float)(1 / tan(radians(fov * 0.5f)));
    }
    else {
        imagePlane = 1;
    }
    invImagePlane = 1 / imagePlane;

    assert(cropLeft < cropRight);
    assert(cropTop < cropBottom);

    // Rendering window in pixels
    renderLeft = (int)ceil(xres * cropLeft);
    renderRight = (int)ceil(xres * cropRight);
    renderTop = (int)ceil(yres * cropTop);
    renderBottom = (int)ceil(yres * cropBottom);

    assert(renderRight > renderLeft);
    assert(renderBottom > renderTop);

    // The resolution of the actual render window
    xPixels = renderRight - renderLeft;
    yPixels = renderBottom - renderTop;

    assert(xPixels >= 0);
    assert(yPixels >= 0);

    // Compute various quantities about the rendering window
    dxdPixel = (screenRight - screenLeft) / (float)(xres);
    dydPixel = (screenBottom - screenTop) / (float)(yres);
    dPixeldx = 1 / dxdPixel;
    dPixeldy = 1 / dydPixel;
    dSampledx = dPixeldx * pixelXsamples;
    dSampledy = dPixeldy * pixelYsamples;
    pixelLeft = (float)(screenLeft + renderLeft * dxdPixel);
    pixelTop = (float)(screenTop + renderTop * dydPixel);
    pixelRight = pixelLeft + dxdPixel * xPixels;
    pixelBottom = pixelTop + dydPixel * yPixels;

    // Compute the inv bucket width and height in samples
    invBucketSampleWidth = 1 / (float)(bucketWidth * pixelXsamples);
    invBucketSampleHeight = 1 / (float)(bucketHeight * pixelYsamples);

    // Number of buckets to render
    xBuckets = (int)ceil(xPixels / (float)bucketWidth);
    yBuckets = (int)ceil(yPixels / (float)bucketHeight);
    xBucketsMinusOne = xBuckets - 1;
    yBucketsMinusOne = yBuckets - 1;

    // Number of meta buckets for net rendering
    metaXBuckets = (int)ceil(xBuckets / (float)netXBuckets);
    metaYBuckets = (int)ceil(yBuckets / (float)netYBuckets);

    // If we have servers, this array will hold the server assignment for each bucket
    jobAssignment = (int *)ralloc(xBuckets * yBuckets * sizeof(int), globalArena);

    // Create the job assignment
    for (i = 0; i < xBuckets * yBuckets; i++)
        jobAssignment[i] = -1;

    // Compute depth of field related stuff
    aperture = focallength / (2 * fstop);
    if (aperture <= C_EPSILON) {
        aperture = 0;
        invFocaldistance = 0;
    }
    else {
        invFocaldistance = 1 / focaldistance;
    }

    // Update the flags if we have depth of field / motion blur
    if (aperture != 0)
        flags |= OPTIONS_FLAGS_FOCALBLUR;
    if (shutterClose != shutterOpen)
        flags |= OPTIONS_FLAGS_MOTIONBLUR;

    shutterTime = shutterClose - shutterOpen;
    if (shutterTime <= 0)
        invShutterTime = 1.0f;
    else
        invShutterTime = 1.0f / shutterTime;

    // Clear samplemotion if we don't have any motionblur
    // If we do, keep the user option to turn it off
    if (!(flags & OPTIONS_FLAGS_MOTIONBLUR))
        flags &= ~OPTIONS_FLAGS_SAMPLEMOTION;

    // lengthA * z + lengthB gives the screen space radius of a unit sphere at depth = z
    if (projection == OPTIONS_PROJECTION_ORTHOGRAPHIC) {
        lengthA = 0;
        lengthB = sqrtf(dxdPixel * dxdPixel + dydPixel * dydPixel);
    }
    else {
        lengthA = sqrtf(dxdPixel * dxdPixel + dydPixel * dydPixel) / imagePlane;
        lengthB = 0;
    }

    // Compute the matrices related to the camera transformation
    if (projection == OPTIONS_PROJECTION_PERSPECTIVE) {
        // NDC
        toNDC[element(0, 0)] = imagePlane / (screenRight - screenLeft);
        toNDC[element(0, 1)] = 0;
        toNDC[element(0, 2)] = -screenLeft / (screenRight - screenLeft);
        toNDC[element(0, 3)] = 0;

        toNDC[element(1, 0)] = 0;
        toNDC[element(1, 1)] = imagePlane / (screenBottom - screenTop);
        toNDC[element(1, 2)] = -screenTop / (screenBottom - screenTop);
        toNDC[element(1, 3)] = 0;

        toNDC[element(2, 0)] = 0;
        toNDC[element(2, 1)] = 0;
        toNDC[element(2, 2)] = 1;
        toNDC[element(2, 3)] = 0;

        toNDC[element(3, 0)] = 0;
        toNDC[element(3, 1)] = 0;
        toNDC[element(3, 2)] = 1;
        toNDC[element(3, 3)] = 0;

        // Screen
        toScreen[element(0, 0)] = imagePlane;
        toScreen[element(0, 1)] = 0;
        toScreen[element(0, 2)] = 0;
        toScreen[element(0, 3)] = 0;

        toScreen[element(1, 0)] = 0;
        toScreen[element(1, 1)] = imagePlane;
        toScreen[element(1, 2)] = 0;
        toScreen[element(1, 3)] = 0;

        toScreen[element(2, 0)] = 0;
        toScreen[element(2, 1)] = 0;
        toScreen[element(2, 2)] = 1;
        toScreen[element(2, 3)] = 0;

        toScreen[element(3, 0)] = 0;
        toScreen[element(3, 1)] = 0;
        toScreen[element(3, 2)] = 1;
        toScreen[element(3, 3)] = 0;
    }
    else {
        // NDC
        toNDC[element(0, 0)] = 1 / (screenRight - screenLeft);
        toNDC[element(0, 1)] = 0;
        toNDC[element(0, 2)] = 0;
        toNDC[element(0, 3)] = -screenLeft / (screenRight - screenLeft);

        toNDC[element(1, 0)] = 0;
        toNDC[element(1, 1)] = 1 / (screenBottom - screenTop);
        toNDC[element(1, 2)] = 0;
        toNDC[element(1, 3)] = -screenTop / (screenBottom - screenTop);

        toNDC[element(2, 0)] = 0;
        toNDC[element(2, 1)] = 0;
        toNDC[element(2, 2)] = 1;
        toNDC[element(2, 3)] = 0;

        toNDC[element(3, 0)] = 0;
        toNDC[element(3, 1)] = 0;
        toNDC[element(3, 2)] = 0;
        toNDC[element(3, 3)] = 1;

        // Screen
        toScreen[element(0, 0)] = 1;
        toScreen[element(0, 1)] = 0;
        toScreen[element(0, 2)] = 0;
        toScreen[element(0, 3)] = 0;

        toScreen[element(1, 0)] = 0;
        toScreen[element(1, 1)] = 1;
        toScreen[element(1, 2)] = 0;
        toScreen[element(1, 3)] = 0;

        toScreen[element(2, 0)] = 0;
        toScreen[element(2, 1)] = 0;
        toScreen[element(2, 2)] = 1;
        toScreen[element(2, 3)] = 0;

        toScreen[element(3, 0)] = 0;
        toScreen[element(3, 1)] = 0;
        toScreen[element(3, 2)] = 0;
        toScreen[element(3, 3)] = 1;
    }

    // The inverse fromNDC is the same for both perspective and orthographic projections
    fromNDC[element(0, 0)] = (screenRight - screenLeft);
    fromNDC[element(0, 1)] = 0;
    fromNDC[element(0, 2)] = 0;
    fromNDC[element(0, 3)] = screenLeft;

    fromNDC[element(1, 0)] = 0;
    fromNDC[element(1, 1)] = (screenBottom - screenTop);
    fromNDC[element(1, 2)] = 0;
    fromNDC[element(1, 3)] = screenTop;

    fromNDC[element(2, 0)] = 0;
    fromNDC[element(2, 1)] = 0;
    fromNDC[element(2, 2)] = 0;
    fromNDC[element(2, 3)] = imagePlane;

    fromNDC[element(3, 0)] = 0;
    fromNDC[element(3, 1)] = 0;
    fromNDC[element(3, 2)] = 0;
    fromNDC[element(3, 3)] = 1;

    // The inverse fromScreen is the same for both perspective and orthographic projections
    fromScreen[element(0, 0)] = 1;
    fromScreen[element(0, 1)] = 0;
    fromScreen[element(0, 2)] = 0;
    fromScreen[element(0, 3)] = 0;

    fromScreen[element(1, 0)] = 0;
    fromScreen[element(1, 1)] = 1;
    fromScreen[element(1, 2)] = 0;
    fromScreen[element(1, 3)] = 0;

    fromScreen[element(2, 0)] = 0;
    fromScreen[element(2, 1)] = 0;
    fromScreen[element(2, 2)] = 0;
    fromScreen[element(2, 3)] = 1;

    fromScreen[element(3, 0)] = 0;
    fromScreen[element(3, 1)] = 0;
    fromScreen[element(3, 2)] = 0;
    fromScreen[element(3, 3)] = 1;

    // Compute the fromRaster / toRaster
    matrix mtmp;

    identitym(mtmp);
    mtmp[element(0, 0)] = (float)xres;
    mtmp[element(1, 1)] = (float)yres;
    mulmm(toRaster, mtmp, toNDC);

    identitym(mtmp);
    mtmp[element(0, 0)] = 1 / (float)xres;
    mtmp[element(1, 1)] = 1 / (float)yres;
    mulmm(fromRaster, fromNDC, mtmp);

    // Compute the world to NDC transform required by the shadow maps
    mulmm(worldToNDC, toNDC, fromWorld);

    // Create a default display if none was specified in the RIB / options
    if (displays == NULL) {
        // Allocate from the frame-global memory and run the CDisplay constructor
        void *displayMem = ralloc(sizeof(COptions::CDisplay), globalArena);
        COptions::CDisplay *defaultDisplay = new (displayMem) COptions::CDisplay();

        defaultDisplay->next = NULL;
        defaultDisplay->outDevice = (char *)RI_FILE;
        defaultDisplay->outName = (char *)"ri.tif";
        defaultDisplay->outSamples = (char *)RI_RGBA;
        // quantizer[0] stays at -1 (from CDisplay ctor) so findParameter("quantize")
        // returns CRenderer::colorQuantizer — same 8-bit path as explicit Display

        displays = defaultDisplay;
    }

    // The sample offsets
    float xOffsetValue = (CRenderer::pixelFilterWidth - 1) * CRenderer::pixelXsamples / 2.0;
    float xOffsetClamped;
    if (0 > xOffsetValue) {
        xOffsetClamped = 0;
    }
    else {
        xOffsetClamped = xOffsetValue;
    }
    xSampleOffset = (int)ceil(xOffsetClamped);
    float yOffsetValue = (CRenderer::pixelFilterHeight - 1) * CRenderer::pixelYsamples / 2.0;
    float yOffsetClamped;
    if (0 > yOffsetValue) {
        yOffsetClamped = 0;
    }
    else {
        yOffsetClamped = yOffsetValue;
    }
    ySampleOffset = (int)ceil(yOffsetClamped);

    // The clipping region we have
    sampleClipLeft = (float)(-xSampleOffset);
    sampleClipRight = (float)(xPixels * pixelXsamples + xSampleOffset);
    sampleClipTop = (float)(-ySampleOffset);
    sampleClipBottom = (float)(yPixels * pixelYsamples + ySampleOffset);

    // Set up the pixel filter kernel
    {
        const int filterWidth = pixelXsamples + 2 * xSampleOffset;
        const int filterHeight = pixelYsamples + 2 * ySampleOffset;
        const float halfFilterWidth = (float)filterWidth * 0.5f;
        const float halfFilterHeight = (float)filterHeight * 0.5f;

        // Allocate the pixel filter (globalArena is checkpointed)
        pixelFilterKernel = (float *)ralloc(filterWidth * filterHeight * sizeof(float), globalArena);

        // Evaluate the pixel filter, ignoring the jitter as it is apperently what other renderers do as well
        float totalWeight = 0;
        int sx, sy;

        // Evaluate the filter
        for (sy = 0; sy < filterHeight; sy++) {
            for (sx = 0; sx < filterWidth; sx++) {
                const float cx = (sx - halfFilterWidth + 0.5f) / (float)pixelXsamples;
                const float cy = (sy - halfFilterHeight + 0.5f) / (float)pixelYsamples;
                const float filterResponse = pixelFilter(cx, cy, pixelFilterWidth, pixelFilterHeight);

                // Record
                pixelFilterKernel[sy * filterWidth + sx] = filterResponse;
                totalWeight += filterResponse;
            }
        }

        // Normalize the filter kernel
        double invWeight = 1 / (double)totalWeight;
        for (i = 0; i < filterWidth * filterHeight; i++) {
            pixelFilterKernel[i] = (float)(pixelFilterKernel[i] * invWeight);
        }
    }

    // The bucket we're rendering
    currentXBucket = 0;
    currentYBucket = 0;
    currentPhoton = 0;

    // Initialize the extend of the world
    initv(worldBmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(worldBmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);

    // These are the flags that objects need to have to be visible to raytracer
    raytracingFlags = ATTRIBUTES_FLAGS_PHOTON_VISIBLE |
                      ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE |
                      ATTRIBUTES_FLAGS_SPECULAR_VISIBLE |
                      ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;

    // Set the root object
    root = new CDummyObject(a, x);

    // Error handling
    offendingObject = NULL;

    // Initialize remote channels
    remoteChannels = new CArray<CRemoteChannel *>;
    declaredRemoteChannels = new CTrie<CRemoteChannel *>;

    // Misc startup
    hiderFlags = 0;

    // Compute the clipping data
    beginClipping();

    if (netClient != INVALID_SOCKET) {
        // for now to keep things working, one thread only in each server
        // FIXME: remove this once the client server networking is threadable
        // problem relates to having multiple server threads comminicating over socket
        // need a single thread in charge of that, so we only get one nack
        numThreads = 1;
    }

    // All of these must be after we determine the number of threads

    // Size the per-thread slots of the shadeop operands before any shading thread exists (FR-011 f)
    shadeops->beginFrame(numThreads);

    // Initialize tesselations
    CTesselationPatch::initTesselations(geoCacheSize, numThreads);

    // Initialize the brickmaps
    CBrickMap::initBrickMap(maxBrickSize);

    // Initialize the texturing (after we worked out how many threads)
    textureResolver = new CSearchPathResolver(texturePath);

    CTextureSystemSettings textureSettings = {};
    textureSettings.numThreads = numThreads;
    textureSettings.maxMemory = maxTextureSize;
    textureSettings.resolver = textureResolver;
    textureSettings.diskCacheEnabled = o->textureCacheEnabled;
    textureSettings.diskCacheDirectory = o->textureCacheDirectory;
    // Graphics State's backend value to Texturing's (spec 048); the two enums must never drift apart.
    static_assert(static_cast<int>(EImageIOBackend::Legacy) == static_cast<int>(EImageBackend::Legacy) &&
                      static_cast<int>(EImageIOBackend::OIIO) == static_cast<int>(EImageBackend::OIIO),
                  "EImageIOBackend and EImageBackend must have the same enumerators and values");
    switch (o->imageBackend) {
    case EImageIOBackend::OIIO:
        textureSettings.imageBackend = EImageBackend::OIIO;
        break;
    case EImageIOBackend::Legacy:
    default:
        textureSettings.imageBackend = EImageBackend::Legacy;
        break;
    }
    movmm(textureSettings.toWorld, toWorld);
    // The texture loads stay serialized with the other resource loads (getCache, getTexture3d, getPhotonMap hold
    // shaderMutex but never reach a texture handle): a plain, non-recursive mutex, so handle() must never be called
    // by code that already holds it
    textureSettings.loadMutex = &shaderMutex;
    textureSystem = createTextureSystem(textureSettings);
    assert(textureSystem != NULL);

    // Resolve the frame's hider and integrator through the registries (spec 030): an unknown name is reported here and the
    // frame goes on with the reyes hider or the classic integrator; a pair that does not fit refuses the frame. What the hider
    // provides becomes the frame's traits, which the display set-up below reads.
    beginFrameTransport(o);

    // Allow the hider to control display setup (a refused frame builds nothing, so the hider is not asked)
    if (!frameTransport().refused && frameTransport().hider->preDisplaySetup != NULL)
        frameTransport().hider->preDisplaySetup();

    // Set up displays
    beginDisplays();

    // The frame observer hears that the frame began, with the displays as they started (spec 067)
    if (IFrameObserver *observer = frameObserver()) {
        std::vector<SFrameDisplay> shown;
        for (i = 0; i < numDisplays; i++)
            shown.push_back({datas[i].displayName != NULL ? datas[i].displayName : "", datas[i].display->outDevice, datas[i].display->outSamples, datas[i].started});
        const OrHiderTable *beginHider = frameTransport().hider;
        const OrIntegratorTable *beginIntegrator = frameTransport().integrator;
        const SFrameBegin begin = {frameIndex,
                                   frame,
                                   xPixels,
                                   yPixels,
                                   numThreads,
                                   beginHider != NULL ? beginHider->name : "",
                                   beginIntegrator != NULL ? beginIntegrator->name : "",
                                   shown.data(),
                                   (int)shown.size()};
        observer->frameBegin(begin);
    }

    // The sampling configuration of the frame (spec 039): immutable, built here
    // from the frame's options and handed to every context below.
    const openrender::sampling::CSamplingConfig samplingConfig{
        o->samplingBackend, o->samplingSeed, (uint32_t)frame, pixelXsamples, pixelYsamples, jitter, renderLeft, renderTop, screenLeft, screenTop};

    // The frame's shutter, raster, lens and camera-motion values, as one immutable value in Graphics
    // State's slot, and the frame's camera (spec 028). Before the contexts exist: no thread reads yet.
    beginFrameParams(samplingConfig, o->cameraHits);

    // The hiders' frame value (spec 063): the early members, final after beginDisplays() and installed before the first hider is built. A refused
    // and an aborted frame install it too, and endFrame() clears it on every path
    beginHiderFrame();

    // The hider host (spec 064): the work, the commit and the ray flags the hiders ask the core for. Installed with the value, before the first hider is built
    beginHiderHost();
    beginShadingTimeFacts(); // spec 054: the facts of the "static for shading" decision, from this frame's world block only

    // Start the contexts: one hider per render thread, built by the resolved hider's table. A refused frame (an unsupported
    // hider and integrator pair, an integrator that could not be configured) builds none: contexts stays NULL, no render
    // thread runs and every reader of contexts is null-safe (research R8).
    numActiveThreads = numThreads;
    contexts = NULL;

    // The frame's closure object (spec 035): the scene mode and the once-per-frame diagnostics. Made before the hider-creation loop, set on
    // every context next to the sampling configuration, deleted in endFrame() on every path (a refused frame has no context to set it on).
    delete s_closureFrame;
    s_closureFrame = new openrender::shading::ClosureFrame(static_cast<openrender::shading::ClosureMode>(o->closureMode));
    // Spec 042: the option's surfacefallback and the world's defaultsurface (the substitute of a Surface the direct integrator refuses); the transport is Classic here and attachFrameTransport() sets Direct when the frame's integrator renders
    s_closureFrame->setSurfaceFallback(o->surfaceFallback);
    s_closureFrame->setDefaultSurface(shaderInstanceOf(context->defaultSurfaceOfWorld()));

    if (!frameTransport().refused) {
        contexts = new CHider *[numThreads];
        for (i = 0; i < numThreads; i++)
            contexts[i] = NULL;

        // The peer group lives in the frame's transport slot, set before the first hider is built: a constructor may read it
        // and the reyes hiders keep a pointer to it until endFrame()
        setFramePeers(contexts, numThreads);

        const OrHiderTable *hiderTable = frameTransport().hider;
        dispatchJob = hiderTable->dispatch == OR_HIDER_DISPATCH_BUCKETS ? dispatchReyes : dispatchPhoton;

        // The world attributes are acquired only by a hider that asks for them (the photon hider), once per thread, as before
        SHiderFrame hiderFrame = {&frameTransport().peers, &frameCamera(), acquireWorldAttributes, context, &hiderFrameValue()};

        for (i = 0; i < numThreads; i++) {
            OrHiderCreateInfo info = {sizeof(OrHiderCreateInfo), i, numThreads, reinterpret_cast<const OrHiderFrame *>(&hiderFrame)};

            contexts[i] = hiderOf(hiderTable->create(&info));
            if (contexts[i] == NULL) {
                // A hider that could not be built aborts the frame (it is not a refusal: the displays have started)
                error(CODE_BUG, "Hider \"%s\" could not create its thread %d context\n", hiderTable->name, i);
                abortFrameTransport();
                break;
            }

            contexts[i]->shadingContext().setSamplingConfig(samplingConfig);
            contexts[i]->shadingContext().setClosureFrame(s_closureFrame);
            contexts[i]->shadingContext().updateState();
        }

        // The integrator hears that the frame is built: after the per-thread hiders exist, before any render thread. The hiders get the integrator
        // first (spec 042, FR-051), so a hider that runs a `render` slot finds it from its first sample
        if (!frameTransport().aborted) {
            attachFrameTransport(contexts, numThreads, s_closureFrame);
            prepareFrameTransport();
        }

        if (frameTransport().aborted) {
            // Everything created for the frame goes at once: the hiders built so far (through the table's destroy), the
            // array and, in abortFrameTransport, the integrator instance (without finish)
            for (i = 0; i < numThreads; i++)
                if (contexts[i] != NULL)
                    hiderTable->destroy(instanceOf(contexts[i]));
            delete[] contexts;
            contexts = NULL;
            hiderFlags |= HIDER_BREAK;
        }
    }

    // The frame limits Geometry reads (spec 031). After the contexts exist: the raytrace and photon hiders OR
    // ATTRIBUTES_FLAGS_PRIMARY_VISIBLE into raytracingFlags in their constructors, so the copy is final only here
    beginGeometryFrame();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	endFrame
// Description			:	Finish the frame
// Return Value			:	-
// Comments				:
void CRenderer::endFrame() {
    int i;

    // No context points at the frame's lights and the frame and the world attributes are released, before anything else goes (spec 041): a refused or aborted frame
    // built none, and this is the one place every path passes
    lightFrameEnd();

    // The test observer reads the emitter registry while the registry and its roots still exist (spec 057)
    notifyEmitterObserver();

    // The integrator hears that the frame is over, before the hiders go (finish only for a frame whose prepare returned OK)
    finishFrameTransport();

    // Delete the contexts, each through the table of the hider that built it, in thread order (for the photon hider the
    // destructor still writes its maps at this point). A refused or aborted frame has none.
    if (contexts != NULL) {
        for (i = 0; i < numThreads; i++) {
            if (contexts[i] != NULL)
                frameTransport().hider->destroy(instanceOf(contexts[i]));
        }
        delete[] contexts;
        contexts = NULL;
    }

    // No context is left to read the frame parameters (specs 026, 028)
    endFrameParams();

    // The hiders' frame value goes with the last hider (spec 063)
    endHiderFrame();

    // The hider host goes with it (spec 064)
    endHiderHost();

    assert(stats.numRasterGrids == 0);
    assert(stats.numRasterObjects == 0);

    // Frame resources (spec 021 solids) let go of the objects they held,
    // before the hierarchy below deletes its own
    if (context != NULL)
        context->endFrameResources();

    // The emitter registry's references to the roots go before the hierarchy does (spec 057, gotcha 17)
    endEmitterFrame();

    // Delete the root object and it's children
    root->destroy();

    // The generators' modules go after the geometry that can still call into them (spec 037, FR-024, FR-034): a
    // generator's Subdivide may have created procedurals whose functions live in its module, and root->destroy()
    // frees them. endFrameResources() above is too early.
    releaseFrameProceduralModules();

    // Terminate the displays
    endDisplays();

    // Ditch the remote channels
    for (int i = 0; i < remoteChannels->numItems; i++) {
        if (remoteChannels->array[i] != NULL)
            delete remoteChannels->array[i];
    }
    delete remoteChannels;
    delete declaredRemoteChannels;
    remoteChannels = NULL;
    declaredRemoteChannels = NULL;

    // Release the photon maps. Each holds a counted reference for the cache
    // (the CPhotonMap ctor attaches it), and any CAttributes render() gave the
    // map to holds another: the world-level attributes let go only in
    // RiWorldEnd's attributeEnd(), after this, and an object definition's not
    // before RiEnd. So take each map out of the cache and drop the cache's
    // reference; the last holder frees it (GitHub #64). The photon hider has
    // already written its maps, in the photon hider's destructor above.
    CPhotonMap *cMap;
    while ((cMap = framePhotonMaps->pop()) != NULL) {
        CFileResource *cached;
        frameFiles->erase(cMap->name, cached);
        cMap->detach();
    }
    delete framePhotonMaps;
    framePhotonMaps = NULL;

    // Unload the files
    frameFiles->destroy();

    // terminate the texturing  (must be after we kill the files)
    delete textureSystem;
    textureSystem = NULL;
    delete textureResolver;
    textureResolver = NULL;

    // Shutdown the texturing system
    CBrickMap::shutdownBrickMap();

    // Cleanup the tesselations
    CTesselationPatch::shutdownTesselations();

    // Nothing in Geometry reads the frame limits from here on (spec 031)
    endGeometryFrame();

    // Release the world
    world->detach();
    world = NULL;

    // Remove end-of-frame temporary files
    if (frameTemporaryFiles != NULL) {
        int i, numTemps = frameTemporaryFiles->numItems;
        const char **tempFiles = frameTemporaryFiles->array;
        for (i = 0; i < numTemps; i++) {
            int removeFile = (*tempFiles)[0];
            const char *fileName = &(*tempFiles)[1];

            // Remove file if needed
            if (removeFile) {
                if (osFileExists(fileName) == TRUE) {
                    osDeleteFile(fileName);
                }
            }

            // Remove temp file mapping if it exists
            if (netFileMappings != NULL) {
                CNetFileMapping *mapping;
                if (netFileMappings->erase(fileName, mapping) == TRUE) {
                    delete mapping;
                }
            }

            tempFiles++;
        }
        frameTemporaryFiles->destroy();
        frameTemporaryFiles = NULL;
    }

    // Receive an end of frame confirmation from the server
    if (netClient != INVALID_SOCKET) {
        T32 netBuffer;

        // Expect the ready message
        rcRecv(netClient, &netBuffer, 1 * sizeof(T32));

        if (netBuffer.integer == NET_READY) {
            // We're proceeding to the next frame
        }
        else {
            fatal(CODE_BADTOKEN, "Invalid net command\n");
        }
    }

    // Clear our cooy of the user options
    CRenderer::userOptions = NULL;

    // Restore the memory to the checkpoint, effectively deallocating everything we allocated for the frame
    arenaRestore(frameCheckpoint, globalArena);

    // Print the stats (before we discard the memory)
    stats.frameTime = osCPUTime() - stats.frameStartTime;

    // Display the stats if applicable
    if (endofframe > 0)
        stats.printStats(endofframe);

    // The frame observer gets the statistics whatever the level and then the end of the frame, with one status (spec 067): the frame has ended in
    // every way that reaches this function, and the displays were finished above
    if (IFrameObserver *observer = frameObserver()) {
        std::vector<SStatsQuantity> quantities;
        stats.forEachQuantity(collectQuantity, &quantities);
        observer->stats(frameIndex, frame, quantities.data(), (int)quantities.size());

        EFrameStatus status = EFrameStatus::Complete;
        if (frameTransport().refused)
            status = EFrameStatus::Refused;
        else if (frameTransport().aborted)
            status = EFrameStatus::Aborted;
        else if (frameCutByCancel)
            status = EFrameStatus::Cancelled;
        else if (numDisplays > 0 && numActiveDisplays == 0)
            status = EFrameStatus::DisplayFailed;

        std::vector<SFrameOutput> outputs;
        for (const SFinishedOutput &output : finishedOutputs)
            outputs.push_back({output.name.c_str(), output.type.c_str(), output.hasPath ? output.name.c_str() : NULL});
        const SFrameEnd end = {frameIndex, frame, status, wallSeconds() - frameWallStart, (double)(osCPUTime() - stats.frameStartTime), outputs.data(), (int)outputs.size()};
        observer->frameEnd(end);
    }

    // The frame's closure object goes with the contexts that read it (null-safe: it is made on every path of beginFrame())
    delete s_closureFrame;
    s_closureFrame = nullptr;

    // The frame's transport slot goes last: nothing reads it any more (spec 030)
    endFrameTransport();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	render
// Description			:	Add an object into the scene
// Return Value			:
// Comments				:
void CRenderer::render(CObject *cObject) {
    CAttributes *cAttributes = cObject->attributes;

    // Assign the photon map is necessary
    if (cAttributes->globalMapName != NULL) {
        if (!cAttributes->globalMap) {
            cAttributes->globalMap = MapRef::retain(getPhotonMap(cAttributes->globalMapName));
        }
    }

    if (cAttributes->causticMapName != NULL) {
        if (!cAttributes->causticMap) {
            cAttributes->causticMap = MapRef::retain(getPhotonMap(cAttributes->causticMapName));
        }
    }

    // Update the world bounding box
    addBox(worldBmin, worldBmax, cObject->bmin);
    addBox(worldBmin, worldBmax, cObject->bmax);

    // If the object is raytraced, add it into our hierarchy
    if (cObject->raytraced()) {
        cObject->attach();
        cObject->sibling = root->children;
        root->children = cObject;
    }

    // Only add to this first context, it will do the culling and add it to the rest of the threads
    // (reyes-family hiders only: drawObject is not part of the CShadingContext
    // contract, and raytrace/photon hiders reach objects via the intersection
    // hierarchy above instead)
    if (cObject->attributes->flags & ATTRIBUTES_FLAGS_PRIMARY_VISIBLE) {
        if (frameTransport().traits.rasterization)
            contexts[0]->drawObject(cObject);
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	dispatcherThread
// Description			:	This thread is responsible for dispatching needed buckets
//							the servers
// Return Value			:
// Comments				:
static TFunPrefix serverDispatchThread(void *w) {
    CRenderer::serverThread(w);

    TFunReturn;
}

///////////////////////////////////////////////////////////////////////
// Function				:	rendererThread
// Description			:	This thread is responsible for rendering
// Return Value			:
// Comments				:
static TFunPrefix rendererDispatchThread(void *w) {
    CRenderer::activeContext = &CRenderer::contexts[(uintptr_t)w]->shadingContext();
    CRenderer::contexts[(uintptr_t)w]->renderingLoop();

    TFunReturn;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	renderFrame
// Description			:	Render the frame
// Return Value			:	-
// Comments				:
void CRenderer::renderFrame() {

    // A refused or aborted frame renders nothing: it has no hiders to hand the hierarchy to or to run
    if (frameTransport().refused || frameTransport().aborted)
        return;

    // A request to cancel (spec 067) that came before this frame started renders nothing, as a refused frame does: endFrame() still finishes
    // every display the frame started, so the file of each one is complete
    if (cancelRequested()) {
        frameCutByCancel = true;
        setDiscardFrameData(true);
        return;
    }

    // Resolve every bound area light once, here on the main thread, before any thread dices or traces (spec 057, plan.md): the
    // sampled leaves stay attached until the frame ends, so no render thread builds a set or creates an object mid-render
    if (CEmitterRegistry *emitters = frameEmitters()) {
        if (contexts != NULL && contexts[0] != NULL) {
            for (int light = 0; light < emitters->numLights(); light++)
                emitters->lightAt(light)->resolve(*contexts[0]);
        }
    }

    // The world bound and the light list are final: the second install of the hiders' frame value (spec 063), on the main thread before any
    // render thread exists
    completeHiderFrame();

    // The frame's "static for shading" decision (spec 054): once, here on the main thread, after the world block is read and before any
    // render thread exists; uninstalled when the threads are joined
    installFrameShadingTime();
    lightFrameBuild(openrender::shading::seamLightProvider()); // spec 041: the frame's lights (the one place the seam provider is asked), on the main thread, before the threads exist
    if (contexts != NULL) {
        for (int c = 0; c < numThreads; c++)
            if (contexts[c] != NULL)
                contexts[c]->prepareToRender();
    }

    // Make sure we have a bounding hierarchy
    movvv(root->bmin, worldBmin);
    movvv(root->bmax, worldBmax);
    root->setChildren(root->children);
    numRenderedBuckets.store(0);

    // Render the frame
    if (netNumServers != 0) {
        int i;
        TThread *threads;

        // Spawn the threads
        threads = (TThread *)alloca(netNumServers * sizeof(TThread));
        for (i = 0; i < netNumServers; i++) {
            threads[i] = osCreateThread(serverDispatchThread, (void *)(intptr_t)i);
        }

        // Go to sleep until we're done
        for (i = 0; i < netNumServers; i++) {
            osWaitThread(threads[i]);
        }

        // Send the ready to the servers to prepare them for the next frame
        for (i = 0; i < netNumServers; i++) {
            T32 netBuffer;
            netBuffer.integer = NET_READY;
            rcSend(netServers[i], &netBuffer, sizeof(T32));
        }
    }
    else {
        int i;
        TThread *threads;

        // Let the client know that we're ready to render
        if (netClient != INVALID_SOCKET) {
            T32 netBuffer;

            netBuffer.integer = NET_READY;
            rcSend(netClient, &netBuffer, 1 * sizeof(T32));
        }

        // Spawn the threads
        threads = (TThread *)alloca(numThreads * sizeof(TThread));
        for (i = 0; i < numThreads; i++) {
            threads[i] = osCreateThread(rendererDispatchThread, (void *)(intptr_t)i);
        }

        // Go to sleep until we're done
        for (i = 0; i < numThreads; i++) {
            osWaitThread(threads[i]);
        }
    }

    // The threads are joined: whether a request to cancel cut the frame is settled, once (M1). The destructors that write the frame's data files
    // and endDisplays() read the answer, and the next frame's beginFrame() clears it
    setDiscardFrameData(frameCutByCancel);

    // No render thread is left to read the frame's lights or its shading times (specs 041, 054)
    lightFrameClearContexts();
    uninstallFrameShadingTime();
}
