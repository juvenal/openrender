/**
 * Project: openRender
 *
 * File: trace.cpp
 *
 * Description:
 *   This file implements the functionality for trace.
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
//  File				:	trace.cpp
//  Classes				:	CHider
//  Description			:	This file implements the raytracing of the hiders: the tracer of the shading context a hider owns (spec 029)
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include "cellShading.h"
#include "common/memory.h"
#include "geometryFrame.h"
#include "hider.h"
#include "hiderFrameValue.h"
#include "options.h"
#include "points.h"
#include "shading.h"
#include "state/frameParams.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	traceGroups
// Description			:	Trace/Shade bunch of rays
// Return Value			:	-
// Comments				:	Assume the following fields of CRay have been set:
//							1. from
//							2. dir (must be unit length)
//							3. t
//							4. tmin
//							5. flags
void CHider::traceGroups(CRayBundle *bundle) {
    int i;
    const COptions::CClipPlane *cPlane;
    float t;
    float tt;
    float **varying;

    // Compute some of the ray junk
    CRay **rays = bundle->rays;
    int numRays = bundle->numRays;

    assert(numRays != 0);

    for (i = 0; i < numRays; i++) {
        CRay *ray = rays[i];

        t = ray->t;

        // Check the ray against the clipping planes
        for (cPlane = hiderFrameValue().clipPlanes; cPlane != NULL; cPlane = cPlane->next) {
            tt = -(dotvv(cPlane->normal, ray->from) + cPlane->d) / dotvv(cPlane->normal, ray->dir);

            if ((tt > 0) && (tt < t))
                t = tt;
        }

        ray->t = t;
        traceRayImpl(context, ray);
    }

    // The transparency pass loop
    while (TRUE) {

        // Check if we should shade these rays
        if (bundle->postTraceAction() == FALSE) {
            return;
        }
        else {
            // This struct holds a bunch of rays that can be shaded together
            typedef struct TShadingGroup {
                    CSurface *object;
                    CRay **rays;
                    int numRays;
                    TShadingGroup *next;
            } TShadingGroup;

            TObjectHash *objects = NULL;         // This holds the list of objects to be shaded
            TObjectHash *cHash;                  // The current hash
            TShadingGroup *shadingGroups = NULL; // Holds a list of shading groups

            // Check we have the hash table allocated
            TObjectHash *const traceObjectHash = context.objectHash();
            assert(traceObjectHash != NULL);

            // Hash the rays into the table
            for (i = 0; i < numRays; i++) {
                int key;
                CRay *cRay = rays[i];

                // This is more efficient on 64 bit platforms
                union {
                        CObject *pointer;
                        uintptr_t integer;
                } object;

                // Compute the hash key (fast and easy)
                object.pointer = cRay->object;
                key = (int)((object.integer >> 0) ^
                            (object.integer >> 4) ^
                            (object.integer >> 8) ^
                            (object.integer >> 16)) &
                      (SHADING_OBJECT_CACHE_SIZE - 1);

                cHash = traceObjectHash + key;

                if (cHash->object == cRay->object) {
                    // Hash hit
                }
                else if (cHash->object == (CObject *)&context) {
                    // First entry
                    cHash->object = cRay->object;
                    cHash->numRays = 0;
                    cHash->rays = NULL;
                    cHash->next = NULL;
                    cHash->shadeNext = objects;
                    objects = cHash;
                }
                else {
                    // Search the hash
                    for (; cHash != NULL; cHash = cHash->next) {
                        if (cHash->object == cRay->object)
                            break;
                    }

                    // Did we find it ?
                    if (cHash == NULL) {
                        cHash = (TObjectHash *)ralloc(sizeof(TObjectHash), context.threadMemory);
                        cHash->object = cRay->object;
                        cHash->numRays = 0;
                        cHash->rays = NULL;
                        cHash->next = traceObjectHash[key].next;
                        traceObjectHash[key].next = cHash;
                        cHash->shadeNext = objects;
                        objects = cHash;
                    }
                }

                // Insert the ray into the hash
                cRay->object = (CSurface *)cHash->rays;
                cHash->rays = cRay;
                cHash->numRays++;
            }

            // Reconstruct the shading groups
            rays += numRays;
            while ((cHash = objects) != NULL) {
                CRay *cRay;
                TShadingGroup *cGroup = (TShadingGroup *)ralloc(sizeof(TShadingGroup), context.threadMemory);

                // Put the rays in this bin into an array
                for (cRay = cHash->rays; cRay != NULL; cRay = (CRay *)(cRay->object)) {
                    *(--rays) = cRay; // Save the ray
                }

                // Save the shading group
                objects = cHash->shadeNext;
                cGroup->object = cHash->object;
                cGroup->rays = rays;
                cGroup->numRays = cHash->numRays;
                cHash->object = (CSurface *)&context;
                cGroup->next = shadingGroups;
                shadingGroups = cGroup;
            }

            // Question: Why are we storing the rays from the end to the beginning ?
            // Answer: So that se start shading from the beginning and the bundles
            //         can use the beginning of the rays array to store continuing rays

            // Shade the shading groups
            for (varying = context.currentShadingState->varying; shadingGroups != NULL; shadingGroups = shadingGroups->next) {
                int numShading;
                int chunkIndex = 0; // The index of the maxGridSize chunk within this object's rays in this pass

                while ((numShading = shadingGroups->numRays) > 0) {
                    if (numShading > hiderFrameValue().maxGridSize)
                        numShading = hiderFrameValue().maxGridSize;

                    // Restore the object pointers in the rays for the bundle code
                    for (i = 0; i < numShading; i++) {
                        shadingGroups->rays[i]->object = shadingGroups->object;
                    }

                    if (shadingGroups->object != NULL) {
                        // Ray hits carry their rays' identities (spec 039, R3.4/R3.7): hand
                        // the keys to the shading state before the surface samples itself
                        for (i = 0; i < numShading; i++)
                            context.currentShadingState->pointKeys[i] = shadingGroups->rays[i]->key;
                        context.currentShadingState->batchKey = openrender::sampling::detail::mix(
                            (uint64_t)context.currentXBucket << 32 | (uint32_t)context.currentYBucket,
                            shadingGroups->object->stableId, (uint64_t)context.rayDepth(), (uint64_t)chunkIndex);
                        context.currentShadingState->pointKeysFromRays = TRUE;

                        // The raytrace hider's camera hits are shaded on the REYES grids of the surface (spec 054, contracts/cell-shading.md section 3)
                        // when the frame asks for it; every other bundle and every other frame takes the per-hit path, unchanged.
                        // The cell shading of a frame that samples motion shades the time strata (CCellShader, kCellTimeStrata)
                        if (bundle == cellBundle && cellShader != nullptr && openrender::frameParams().cameraHits == CameraHitShading::Cells)
                            cellShader->shadeHits(*this, shadingGroups->object, numShading, shadingGroups->rays, varying);
                        else if (bundle == cellBundle)
                            shadeCameraHits(shadingGroups->object, numShading, shadingGroups->rays); // the per-hit camera shading: marks a full holdout under an integrator that renders (spec 042)
                        else
                            shadingGroups->object->shade(*this, numShading, shadingGroups->rays);

                        context.currentShadingState->pointKeysFromRays = FALSE;
                        chunkIndex++;
                        bundle->postShade(numShading, shadingGroups->rays, varying);
                    }
                    else {
                        bundle->postShade(numShading, shadingGroups->rays);
                    }

                    shadingGroups->numRays -= numShading;
                    shadingGroups->rays += numShading;
                }
            }

            // Tell the bundle that we're done with the rays
            bundle->post();

            // Are we done ?
            if ((numRays = bundle->numRays) == 0) {
                break;
            }

            // Keep tracing these rays
            assert(rays == bundle->rays);
            for (i = numRays; i > 0; i--) {
                CRay *cRay = *rays++;

                cRay->tmin = cRay->t + C_EPSILON;
                cRay->t = bundle->continuationLimit(cRay);
                traceRayImpl(context, cRay);
            }

            // Increment the traced ray counter
            rays = bundle->rays;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	traceBundle
// Description			:	Trace/Shade bunch of rays one ray level deeper (ITracer; the former CShadingContext::traceEx)
// Return Value			:	-
// Comments				:
void CHider::traceBundle(CShadingContext &ctx, CRayBundle *bundle) {
    assert(&ctx == &context);
    (void)ctx;

    CShadingContext::CRayLevel saved;
    if (context.enterRayLevel(*bundle, hiderFrameValue().maxRayDepth, saved)) {
        traceGroups(bundle);
        context.leaveRayLevel(saved);
    }
    else {
        // GSHTODO: what about postTrace(), post() here??
        // Okan: postShade function (in this form) must take care of the rays that don't hit anything
        bundle->postShade(bundle->numRays, bundle->rays);
    }
}

// This is a temp class to hold the heap
class CTraceObject {
    public:
        float tmin;
        CObject *object;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	occluded
// Description			:	One occlusion probe (ITracer::occluded, spec 057): traceRay() with an area light's own scope excluded
// Return Value			:	TRUE if something blocks the probe
// Comments				:	Same inputs as traceRay (from, dir, t, tmin, flags, time, key, depth)
bool CHider::occluded(CShadingContext &ctx, CRay *ray, const CShaderGroupRefTarget *excludeLight) {
    // The primitives created in the excluded light's scope are skipped by Geometry's ray gates for the length of this trace (spec 057,
    // FR-017); nothing is shaded and no volume step runs (a probe). The answer is the hit test, never ray->t against infinity (#169)
    emitterExclusion = excludeLight;
    traceRay(ctx, ray);
    emitterExclusion = nullptr;
    return ray->object != nullptr;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	probeRefused
// Description			:	Is a single-ray probe made now past the maximum ray depth ?
// Return Value			:	TRUE if the context is at or past Option "trace" "maxdepth"
// Comments				:	The rule enterRayLevel() applies to a bundle (GitHub #288)
bool CHider::probeRefused(const CShadingContext &ctx) { return ctx.rayDepth() >= hiderFrameValue().maxRayDepth; }

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	traceRay
// Description			:	Trace a single ray for Shading (ITracer; the former CShadingContext::trace(CRay *))
// Return Value			:	-
// Comments				:	Past the maximum ray depth the probe is refused: a miss, nothing traced or counted (GitHub #288), as a refused bundle is.
//							The inputs are those of traceRayImpl()
void CHider::traceRay(CShadingContext &ctx, CRay *ray) {
    if (probeRefused(ctx)) {
        ray->object = NULL;
        return;
    }
    traceRayImpl(ctx, ray);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	traceRayImpl
// Description			:	Trace a single ray, with no depth rule
// Return Value			:	-
// Comments				:	Assume the following fields of CRay have been set:
//							1. from
//							2. dir (must be unit length)
//							3. t
//							4. tmin
//							5. flags
void CHider::traceRayImpl(CShadingContext &ctx, CRay *ray) {
    assert(&ctx == &context);
    (void)ctx;

    CTraceObject heapBase[TRACE_HEAP_SIZE + 1];
    CTraceObject *heap = heapBase;
    int numObjects = 1;
    int maxObjects = TRACE_HEAP_SIZE;

    // Compute the inverse of the ray direction first
    ray->invDir[0] = 1.0 / (double)ray->dir[0];
    ray->invDir[1] = 1.0 / (double)ray->dir[1];
    ray->invDir[2] = 1.0 / (double)ray->dir[2];

    // Compute the first entry in the heap
    heap[1].tmin = nearestBox(hiderFrameValue().root->bmin, hiderFrameValue().root->bmax, ray->from, ray->invDir, ray->tmin, ray->t);
    heap[1].object = hiderFrameValue().root;
    // A primary ray under the new samplers already carries its camera importance;
    // every other ray draws one.
    if (!ray->cameraImportance)
        ray->jimp = context.rayImportance(ray->key, ray->depth);
    ray->object = NULL;

    context.countTracedRay();

    // While we have objects in the heap, pop the object and process it
    while ((numObjects > 0) && (heap[1].tmin < ray->t)) {
        CObject *object = heap[1].object;

        // Remove the topmost item from da heap
        int parent = 1;
        int child = 2;
        const float tmin = heap[numObjects].tmin;
        while (child < numObjects) {
            if (((child + 1) < numObjects) && (heap[child].tmin > heap[child + 1].tmin))
                child++;

            if (tmin < heap[child].tmin)
                break;

            heap[parent] = heap[child];
            parent = child;
            child = child + child;
        }
        heap[parent] = heap[numObjects];
        numObjects--;

        // If this is a real object, intersect it with the ray
        if ((object->flags & OBJECT_DUMMY) == 0) {
            object->intersect(*this, ray);
        }

        // Is the object hierarchy ready ?
        if ((object->flags & OBJECT_HIERARCHY_READY) == 0) {

            // Lock the thing
            // IDEA: This mutex can be per object, but it would increase the dummy object overhead
            osLock(*hiderFrameValue().hierarchyMutex);
            if ((object->flags & OBJECT_HIERARCHY_READY) == 0) {

                // Do the clustering
                object->cluster(*this);

                // Mark the object as ready
                object->flags |= OBJECT_HIERARCHY_READY;
            }
            osUnlock(*hiderFrameValue().hierarchyMutex);
        }

        // Insert the children objects into the queue
        CObject *cChild;
        for (cChild = object->children; cChild != NULL; cChild = cChild->sibling) {

            // Allocate more heap space if we need it (very unlikely)
            if (numObjects == maxObjects) {
                maxObjects *= 2;
                CTraceObject *newHeap = (CTraceObject *)ralloc((maxObjects + 1) * sizeof(CTraceObject), context.threadMemory);
                memcpy(newHeap, heap, (numObjects + 1) * sizeof(CTraceObject));
                heap = newHeap;
            }

            // Insert the child into the heap
            const float tmin = nearestBox(cChild->bmin, cChild->bmax, ray->from, ray->invDir, ray->tmin, ray->t);

            if (tmin < ray->t) {
                // Maintain the heap
                int child = ++numObjects;
                int parent = child >> 1;
                while ((child > 1) && (tmin < heap[parent].tmin)) {
                    heap[child] = heap[parent];
                    child = parent;
                    parent = parent >> 1;
                }
                heap[child].tmin = tmin;
                heap[child].object = cChild;
            }
        }
    }
}
