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

#include "frameParams.h"
#include "emitterRegistry.h"
#include "geometryFrame.h"
#include "renderer.h"

namespace {

    openrender::FrameParams frameValue;               // the installed value
    openrender::CFrameCamera *frameCameraObject = NULL; // the frame's camera
    CGeometryFrame geometryFrameValue = CGeometryFrame(); // the installed geometry frame (spec 031)
    CEmitterRegistry *emitterRegistryValue = NULL;        // the frame's emitter registry (spec 057)

} // namespace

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
