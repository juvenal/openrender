/**
 * Project: openRender
 *
 * File: rendererFrame.h
 *
 * Description:
 *   The renderer core's side of the frame parameters (spec 028, FR-001 to FR-003): builds the
 *   FrameParams of a frame from the values CRenderer::beginFrame has computed, installs it in
 *   Graphics State's slot and builds the frame's camera; uninstalls both when the frame ends.
 *
 *   Called only by CRenderer: beginFrameParams right after the frame's sampling configuration is
 *   built and before the hider contexts are created, endFrameParams in endFrame after they are
 *   deleted, so no render thread exists while the slot is written. The value and the camera live
 *   in rendererFrame.cpp for the length of the frame.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERERFRAME_H
#define RENDERERFRAME_H

#include "camera.h"
#include "common/sampling.h"
#include "stateVocabulary.h" // CameraHitShading

class CObject;

// Copies the frame's shutter, raster, lens and camera-motion values from the renderer core, installs
// the FrameParams (with the given sampling configuration embedded) and builds the camera
void beginFrameParams(const openrender::sampling::CSamplingConfig &samplingConfig, CameraHitShading cameraHits);

// Uninstalls the FrameParams and deletes the camera
void endFrameParams();

// The hiders' frame value (spec 063, hiders/hiderFrameValue.h). beginHiderFrame() copies the early members from the statics and installs them,
// directly after beginFrameParams() (after beginDisplays(), the last writer of numSamples, depthFilter and flags, and before the first hider);
// completeHiderFrame() installs the world bound and the light list at the start of renderFrame(), before any render thread exists;
// endHiderFrame() clears the slot directly after endFrameParams(), after every hider is destroyed. beginHiderFrame() runs for a refused and for an
// aborted frame too, and endHiderFrame() on every path of endFrame().
void beginHiderFrame();
void completeHiderFrame();
void endHiderFrame();

// The camera of the current frame (valid between beginFrameParams and endFrameParams)
const openrender::ICamera &frameCamera();

// The per-frame "static for shading" value (spec 054, state/frameShadingTime.h). The core gathers its facts while the world block is read
// (noteShadingTimeObject, from addObject), decides ONCE at render start (installFrameShadingTime, renderFrame(), before any render thread
// exists) and uninstalls when the threads are joined. The facts are cleared at each frame's begin, so a multi-frame RIB cannot inherit an
// earlier frame's "moving" flag.
void beginShadingTimeFacts();
void noteShadingTimeObject(const CObject *o);
void installFrameShadingTime();
void uninstallFrameShadingTime();

// Copies the frame limits Geometry reads (spec 031) from the renderer core's statics and installs them. Called in
// beginFrame() after the hiders' contexts exist: their constructors still add to CRenderer::raytracingFlags
void beginGeometryFrame();

// Uninstalls the geometry frame; the last thing endFrame() does about it
void endGeometryFrame();

// The frame's emitter registry (spec 057). beginFrame() creates it from the options' scene-level area-light controls before any
// world-block statement and installs it; endFrame() calls the test observer (null in production) first, then releases it,
// detaching every root it recorded, before the hierarchy is destroyed.
class COptions;
class CEmitterRegistry;
void beginEmitterFrame(const COptions *options);
void notifyEmitterObserver();
void endEmitterFrame();

// The registry the core fills during the world block: nullptr outside a frame (an AreaLightSource before WorldBegin binds nothing)
CEmitterRegistry *frameEmitters();

#endif
