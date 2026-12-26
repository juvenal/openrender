/**
 * Project: openRender
 *
 * File: hiderFrameValue.h
 *
 * Description:
 *   The hiders' per-frame value (spec 063, FR-001 to FR-005): the options of the frame, its raster window and bucket grid, and the
 *   scene pointers that the hiders read, as one value that the renderer core installs and the hiders read through
 *   hiderFrameValue() instead of reaching into the renderer core's statics.
 *
 *   The core copies every member from the static of the same meaning and derives nothing, so each member equals today's value bit
 *   for bit (HiderFrame_EqualsCore). It is installed in two steps, as the values become final: the early members in beginFrame(),
 *   after beginDisplays() (the last writer of numSamples, depthFilter and flags) and before the first hider is built; the world
 *   bound and the light list at the start of renderFrame(), before any render thread exists. It is cleared in endFrame(), after
 *   every hider is destroyed. Nothing else writes the slot, and every write happens on the main thread while no render thread
 *   exists, so a read is a plain load.
 *
 *   With nothing installed the accessor returns the default value: every member is zero, null or DEPTH_MIN, so a call outside a
 *   frame reads defined values. The slot is constant-initialised, so no static-initialisation order matters.
 *
 *   The header names no CRenderer member and includes no renderer-core header. It is internal to the renderer: nothing here is
 *   installed or versioned.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef HIDERFRAMEVALUE_H
#define HIDERFRAMEVALUE_H

#include <type_traits>

#include "common/algebra.h"    // vector
#include "common/containers.h" // CArray
#include "common/os.h"         // TMutex
#include "state/options.h"     // EDepthFilter, COptions::CClipPlane (Graphics State)

class CObject;
class CShaderInstance;
class CXform;

struct CHiderFrameValue {
        // The options of the frame and its raster window
        unsigned int flags;
        int numThreads, maxGridSize, maxRayDepth, shootStep, numEmitPhotons;
        int numSamples, numExtraSamples;
        int xSampleOffset, ySampleOffset;
        int xPixels, yPixels;
        float pixelLeft, pixelTop, clipMin, clipMax;
        float sampleClipLeft, sampleClipRight, sampleClipTop, sampleClipBottom;
        vector opacityThreshold, zvisibilityThreshold;
        EDepthFilter depthFilter;

        // The bucket grid
        int xBuckets, yBuckets, xBucketsMinusOne, yBucketsMinusOne;
        int bucketWidth, bucketHeight;
        float invBucketSampleWidth, invBucketSampleHeight;

        // The scene. The pointers do not change during the frame; what they point to is the renderer core's
        COptions::CClipPlane *clipPlanes;
        CObject *root;
        CXform *world;
        TMutex *hierarchyMutex;

        // Set by installHiderFrameScene(), zero and null until then
        vector worldBmin, worldBmax;
        CArray<CShaderInstance *> *allLights;
};

static_assert(std::is_trivially_copyable_v<CHiderFrameValue>, "CHiderFrameValue is a plain aggregate: trivially copyable, its zero value is the default");
static_assert(DEPTH_MIN == 0, "the all-zero value must hold the default depth filter");

// The renderer core only, on the main thread, while no render thread exists
void installHiderFrameValue(const CHiderFrameValue &value);                                                        // beginFrame(): the early members; the late ones stay at their default
void installHiderFrameScene(const float *worldBmin, const float *worldBmax, CArray<CShaderInstance *> *allLights); // renderFrame(): the late members
void uninstallHiderFrameValue();                                                                                   // endFrame(): back to the zero value

namespace detail {
    extern CHiderFrameValue hiderFrameSlot; // written by the three functions above and by nothing else
}

// The frame's value. Never null: all zero outside a frame
inline const CHiderFrameValue &hiderFrameValue() {
    return detail::hiderFrameSlot;
}

#endif
