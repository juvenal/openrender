/**
 * Project: openRender
 *
 * File: rendererFrame.cpp
 *
 * Description:
 *   See rendererFrame.h. beginFrameParams copies every field from the CRenderer static of the same
 *   meaning and computes nothing, so each field equals today's value bit for bit; the shutter
 *   scale is the stored reciprocal.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "rendererFrame.h"

#include "delayed.h"
#include "frameParams.h"
#include "frameShadingTime.h"
#include "emitterRegistry.h"
#include "geometryFrame.h"
#include "hiderFrameValue.h"
#include "object.h"
#include "renderer.h"

namespace {

    openrender::FrameParams frameValue;               // the installed value
    openrender::CFrameCamera *frameCameraObject = NULL; // the frame's camera
    CGeometryFrame geometryFrameValue = CGeometryFrame(); // the installed geometry frame (spec 031)
    CEmitterRegistry *emitterRegistryValue = NULL;        // the frame's emitter registry (spec 057)

    // The facts behind the frame's "static for shading" decision (spec 054, data-model.md section 10), gathered while the world block is read
    struct ShadingTimeFacts {
            bool moving;     // an object (or a transformation) with motion keys
            bool timeShader; // a bound shader that reads time, dtime or dPdtime as a global (CAttributes::timeGlobals, spec 060)
            bool procedural; // a procedural that is not expanded yet (its expansion may hold anything)
    };
    ShadingTimeFacts shadingTimeFacts = {false, false, false};
    openrender::FrameShadingTime shadingTimeValue = {true, 1}; // the installed value

    // One object, and what it holds: an instance holds the objects of its definition (recorded at ObjectBegin), looked at through it
    void noteObject(const CObject *o) {
        // The time bits a shader reads as the globals themselves (spec 060): shadow(), environment(), transmission() and visibility() set
        // the bits in usedParameters for their rays' time and leave a frame that only calls them still
        if (o->attributes != NULL && o->attributes->timeGlobals != 0)
            shadingTimeFacts.timeShader = true;
        if (o->xform != NULL && o->xform->next != NULL)
            shadingTimeFacts.moving = true;
        if (o->moving()) // a surface's keys, or a mesh's (a CObject that holds its primitives' vertex keys: the Phase 7 FINDING, a deforming patch mesh decided static)
            shadingTimeFacts.moving = true;
        else if (dynamic_cast<const CDelayedObject *>(o) != NULL) {
            shadingTimeFacts.procedural = true;
        }
        else if (const CDelayedInstance *delayedInstance = dynamic_cast<const CDelayedInstance *>(o)) {
            for (const CObject *c = delayedInstance->instance; c != NULL; c = c->sibling)
                noteObject(c);
        }
    }

} // namespace

void beginShadingTimeFacts() {
    shadingTimeFacts = {false, false, false};
}

void noteShadingTimeObject(const CObject *o) {
    noteObject(o);
}

// Decided once per frame, by the renderer core, after the world block is read and before the render threads start. A closed shutter clears
// OPTIONS_FLAGS_SAMPLEMOTION (CRenderer::beginFrame), so the one test covers "the shutter is closed" and "motion sampling is off".
void installFrameShadingTime() {
    const bool sampleMotion = (CRenderer::flags & OPTIONS_FLAGS_SAMPLEMOTION) != 0;
    const bool staticFrame = !sampleMotion || (!CRenderer::cameraHasMotion && !shadingTimeFacts.moving && !shadingTimeFacts.timeShader && !shadingTimeFacts.procedural);
    shadingTimeValue.staticForShading = staticFrame;
    shadingTimeValue.numTimes = staticFrame ? 1 : openrender::kFrameTimeStrata + 1;
    openrender::installFrameShadingTime(&shadingTimeValue);
}

void uninstallFrameShadingTime() {
    openrender::installFrameShadingTime(NULL);
}

void beginFrameParams(const openrender::sampling::CSamplingConfig &samplingConfig, CameraHitShading cameraHits) {
    openrender::FrameParams &f = frameValue;

    f.sampling = samplingConfig;

    f.shutterOpen = CRenderer::shutterOpen;
    f.shutterClose = CRenderer::shutterClose;
    f.shutterTime = CRenderer::shutterTime;
    f.invShutterTime = CRenderer::invShutterTime;

    f.projection = (int)CRenderer::projection;
    f.imagePlane = CRenderer::imagePlane;
    f.invImagePlane = CRenderer::invImagePlane;
    f.dxdPixel = CRenderer::dxdPixel;
    f.dydPixel = CRenderer::dydPixel;
    f.dSampledx = CRenderer::dSampledx;
    f.dSampledy = CRenderer::dSampledy;

    f.aperture = CRenderer::aperture;
    f.focaldistance = CRenderer::focaldistance;
    f.invFocaldistance = CRenderer::invFocaldistance;
    f.focallength = CRenderer::focallength;
    f.fstop = CRenderer::fstop;

    movmm(f.camera.fromWorld, CRenderer::fromWorld);
    movmm(f.camera.toWorld, CRenderer::toWorld);
    movmm(f.camera.fromWorld1, CRenderer::fromWorld1);
    movmm(f.camera.toWorld1, CRenderer::toWorld1);
    movqq(f.camera.relRotQ, CRenderer::relRotQ);
    movvv(f.camera.relTrans, CRenderer::relTrans);
    f.camera.hasMotion = CRenderer::cameraHasMotion;
    f.camera.hasRotation = CRenderer::cameraHasRotation;
    f.camera.rotationOnly = CRenderer::cameraRotationOnly;

    f.cameraHits = cameraHits; // Option "shadingrate" "camerahits" at RiWorldBegin (spec 054)

    openrender::installFrameParams(&frameValue);

    delete frameCameraObject;
    frameCameraObject = new openrender::CFrameCamera(frameValue);
}

void beginHiderFrame() {
    CHiderFrameValue v = CHiderFrameValue();

    v.flags = CRenderer::flags;
    v.numThreads = CRenderer::numThreads; // after the network server's line that forces 1
    v.maxGridSize = CRenderer::maxGridSize;
    v.maxRayDepth = CRenderer::maxRayDepth;
    v.shootStep = CRenderer::shootStep;
    v.numEmitPhotons = CRenderer::numEmitPhotons;
    v.numSamples = CRenderer::numSamples;
    v.numExtraSamples = CRenderer::numExtraSamples;
    v.xSampleOffset = CRenderer::xSampleOffset;
    v.ySampleOffset = CRenderer::ySampleOffset;
    v.xPixels = CRenderer::xPixels;
    v.yPixels = CRenderer::yPixels;
    v.pixelLeft = CRenderer::pixelLeft;
    v.pixelTop = CRenderer::pixelTop;
    v.clipMin = CRenderer::clipMin;
    v.clipMax = CRenderer::clipMax;
    v.sampleClipLeft = CRenderer::sampleClipLeft;
    v.sampleClipRight = CRenderer::sampleClipRight;
    v.sampleClipTop = CRenderer::sampleClipTop;
    v.sampleClipBottom = CRenderer::sampleClipBottom;
    movvv(v.opacityThreshold, CRenderer::opacityThreshold);
    movvv(v.zvisibilityThreshold, CRenderer::zvisibilityThreshold);
    v.depthFilter = CRenderer::depthFilter;

    v.xBuckets = CRenderer::xBuckets;
    v.yBuckets = CRenderer::yBuckets;
    v.xBucketsMinusOne = CRenderer::xBucketsMinusOne;
    v.yBucketsMinusOne = CRenderer::yBucketsMinusOne;
    v.bucketWidth = CRenderer::bucketWidth;
    v.bucketHeight = CRenderer::bucketHeight;
    v.invBucketSampleWidth = CRenderer::invBucketSampleWidth;
    v.invBucketSampleHeight = CRenderer::invBucketSampleHeight;

    v.clipPlanes = CRenderer::clipPlanes;
    v.root = CRenderer::root;
    v.world = CRenderer::world;
    v.hierarchyMutex = &CRenderer::hierarchyMutex;

    installHiderFrameValue(v);
}

void completeHiderFrame() {
    installHiderFrameScene(CRenderer::worldBmin, CRenderer::worldBmax, CRenderer::allLights);
}

void endHiderFrame() {
    uninstallHiderFrameValue();
}

void beginGeometryFrame() {
    CGeometryFrame &g = geometryFrameValue;

    g.numThreads = CRenderer::numThreads;
    g.maxGridSize = CRenderer::maxGridSize;
    g.maxEyeSplits = CRenderer::maxEyeSplits;
    g.flags = CRenderer::flags;
    g.raytracingFlags = CRenderer::raytracingFlags;
    g.projection = (int)CRenderer::projection;
    g.imagePlane = CRenderer::imagePlane;
    g.dPixeldx = CRenderer::dPixeldx;
    g.dPixeldy = CRenderer::dPixeldy;
    g.pixelLeft = CRenderer::pixelLeft;
    g.pixelTop = CRenderer::pixelTop;
    g.clipMin = CRenderer::clipMin;
    g.lens.projection = (int)CRenderer::projection;
    g.lens.imagePlane = CRenderer::imagePlane;
    g.lens.aperture = CRenderer::aperture;
    g.lens.focaldistance = CRenderer::focaldistance;
    g.lens.invFocaldistance = CRenderer::invFocaldistance;
    g.lens.focallength = CRenderer::focallength;
    g.lens.fstop = CRenderer::fstop;

    // The viewing frustum's side planes (spec 054), as beginClipping() left them
    g.leftX = CRenderer::leftX;
    g.leftZ = CRenderer::leftZ;
    g.leftD = CRenderer::leftD;
    g.rightX = CRenderer::rightX;
    g.rightZ = CRenderer::rightZ;
    g.rightD = CRenderer::rightD;
    g.topY = CRenderer::topY;
    g.topZ = CRenderer::topZ;
    g.topD = CRenderer::topD;
    g.bottomY = CRenderer::bottomY;
    g.bottomZ = CRenderer::bottomZ;
    g.bottomD = CRenderer::bottomD;

    installGeometryFrame(&geometryFrameValue);
}

void endGeometryFrame() {
    installGeometryFrame(NULL);
}

void endFrameParams() {
    openrender::installFrameParams(NULL);

    delete frameCameraObject;
    frameCameraObject = NULL;
}

const openrender::ICamera &frameCamera() {
    assert(frameCameraObject != NULL);
    return *frameCameraObject;
}

void beginEmitterFrame(const COptions *options) {
    delete emitterRegistryValue; // a frame that never ended (an aborted one) leaves nothing behind
    emitterRegistryValue = new CEmitterRegistry(options->areaLightSamples, options->areaLightMode);
    installEmitterRegistry(emitterRegistryValue);
}

void notifyEmitterObserver() {
    EmitterRegistryObserver observer = emitterRegistryObserver();
    if (observer != NULL && emitterRegistryValue != NULL)
        observer(*emitterRegistryValue);
}

void endEmitterFrame() {
    installEmitterRegistry(NULL);
    delete emitterRegistryValue; // detaches every recorded root
    emitterRegistryValue = NULL;
}

CEmitterRegistry *frameEmitters() {
    return emitterRegistryValue;
}
