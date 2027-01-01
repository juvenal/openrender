/**
 * Project: openRender
 *
 * File: reyes.cpp
 *
 * Description:
 *   This file implements the functionality for reyes.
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
//  File				:	reyes.cpp
//  Classes				:	CReyes
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include "common/diagnostics.h"
#include "common/memory.h"
#include "motion.h"
#include "hiderFrameValue.h"
#include "hiderHost.h"
#include "reyes.h"
#include "reyesLensBounds.h"
#include "state/frameParams.h"
#include "state/frameShadingTime.h"
#include "treeField.h"

#include <algorithm>
#include <climits>
#include "common/riVocabulary.h"
#include "ri_config.h"
#include "sampler.h"
#include "common/stats.h"
#include "patchLayout.h"

/////////////////////////////////////////////////////////////////////////////////////////
// Some misc macros
/////////////////////////////////////////////////////////////////////////////////////////

#define __logPushRight(__object, __x, __y)
#define __logPushDown(__object, __x, __y)
#define __logPushDiscard(__object, __x, __y)
#define __logObjectDequeue(__object, __x, __y)
#define __logObjectRasterizeDice(_object, __x, __y)
#define __logObjectOpacityCull(__object, __x, __y)
#define __logBucketStart(__x, __Y)
#define __logBucketTerminate(__x, __y)
#define __logBucketSkip(__x, __y)
#define __logObjectSkip(__object, __x, __y)
#define __logObjectDelete(__object, __x, __y)
#define __logObjectInsert(__object, __x, __y, __thread, __queue)

#define __recordObjectInsert(__object, __ref)
#define __recordObjectDelete(__object)

// Returns the bucket numbers
#define xbucket(__x) (int)floor((__x - hiderFrameValue().xSampleOffset) * hiderFrameValue().invBucketSampleWidth);
#define ybucket(__y) (int)floor((__y - hiderFrameValue().ySampleOffset) * hiderFrameValue().invBucketSampleHeight);

#define xbucketNext(__x) (int)ceil((__x - hiderFrameValue().xSampleOffset) * hiderFrameValue().invBucketSampleWidth);
#define ybucketNext(__y) (int)ceil((__y - hiderFrameValue().ySampleOffset) * hiderFrameValue().invBucketSampleHeight);

// Insert an object into a bucket (buckets must be locked)
#define objectExplicitInsert(__o, __bx, __by) \
    {                                         \
        CBucket *cBucket;                     \
                                              \
        cBucket = buckets[__by][__bx];        \
        __o->next[context.thread] = cBucket->objects; \
        cBucket->objects = __o;               \
    }

// Defer the object to the next bucket that'll need it (buckets must be locked)
#define objectDefer(__cObject)                                                                            \
    if ((__cObject->xbound[1] >= tbucketRight) && (context.currentXBucket < hiderFrameValue().xBucketsMinusOne)) { \
        assert(buckets[context.currentYBucket][context.currentXBucket + 1] != NULL);                                      \
                                                                                                          \
        objectExplicitInsert(__cObject, context.currentXBucket + 1, context.currentYBucket);                              \
        __logPushRight(__cObject, context.currentXBucket + 1, context.currentYBucket);                                    \
    }                                                                                                     \
    else if ((__cObject->ybound[1] >= tbucketBottom) && (context.currentYBucket < hiderFrameValue().yBucketsMinusOne)) { \
        int xb = xbucket(__cObject->xbound[0]);                                                           \
        if (xb < 0)                                                                                       \
            xb = 0;                                                                                       \
        assert(xb < (int)hiderFrameValue().xBuckets);                                                     \
        assert(buckets[context.currentYBucket + 1][xb] != NULL);                                                  \
                                                                                                          \
        objectExplicitInsert(__cObject, xb, context.currentYBucket + 1);                                          \
        __logPushDown(__cObject, xb, context.currentYBucket + 1);                                                 \
    }                                                                                                     \
    else {                                                                                                \
        __logPushDiscard(__cObject, context.currentXBucket, context.currentYBucket);                                      \
        __cObject->next[context.thread] = objectsToDelete;                                                        \
        objectsToDelete = __cObject;                                                                      \
    }

#define flushObjects(__objects)                  \
    {                                            \
        CRasterObject *cObject;                  \
        while ((cObject = __objects) != NULL) {  \
            __objects = __objects->next[context.thread]; \
            osLock(cObject->mutex);              \
            cObject->refCount--;                 \
            if (cObject->refCount == 0) {        \
                deleteObject(cObject);           \
            }                                    \
            else {                               \
                osUnlock(cObject->mutex);        \
            }                                    \
        }                                        \
    }

//////////////////////////////////////////////////////////////
// Some static variables for the CReyes class
int CReyes::extraPrimitiveFlags;
int CReyes::numVertexSamples;
bool CReyes::strataFrame = false;

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes::CBucket
// Method				:	CBucket
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CReyes::CBucket::CBucket() {
    objects = NULL;
    queue = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes::CBucket
// Method				:	~CBucket
// Description			:	Dtor
// Return Value			:	-
// Comments				:6
CReyes::CBucket::~CBucket() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	CReyes
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CReyes::CReyes(int thread, const CHiderPeers &peerGroup) : CHider(thread), peers(&peerGroup) {
    const openrender::FrameParams &fp = openrender::frameParams();
    int cx, cy;

    // Allocate the buckets
    osCreateMutex(bucketMutex);
    buckets = new CBucket **[hiderFrameValue().yBuckets];
    for (cy = 0; cy < hiderFrameValue().yBuckets; cy++) {
        buckets[cy] = new CBucket *[hiderFrameValue().xBuckets];

        for (cx = 0; cx < hiderFrameValue().xBuckets; cx++) {
            buckets[cy][cx] = new CBucket;
        }
    }

    // The length of a raster vertex
    if (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION)
        numVertexSamples = (hiderFrameValue().numExtraSamples + 10) * 2;
    else
        numVertexSamples = (hiderFrameValue().numExtraSamples + 10);

    extraPrimitiveFlags = 0;
    if (hiderFrameValue().numExtraSamples > 0)
        extraPrimitiveFlags |= RASTER_EXTRASAMPLES;
    if (fp.aperture != 0)
        extraPrimitiveFlags |= RASTER_FOCALBLUR;

    // Init the stats
    numGridsRendered = 0;
    numQuadsRendered = 0;
    numGridsShaded = 0;
    numGridsCreated = 0;
    numVerticesCreated = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	prepareToRender
// Description			:	Size the vertex records for the frame's time strata
// Return Value			:	-
// Comments				:	Spec 054, Phase 5. Called once per frame on the main thread, after the frame's "static for shading" value is installed and before
//							any render thread starts or any grid exists. A frame that is not static for shading, with cells, on a rasterizer that shades over the
//							shutter, keeps 15 inner strata of Ci, Oi and extra samples after the two stages of every vertex (stage 0 is t = 0, stage 1 is t = 1: the
//							17 strata are those two and the 15 between); every other frame keeps the record the constructor sized, byte for byte.
void CReyes::prepareToRender() {
    strataFrame = shadesOverShutter() && (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) && openrender::frameParams().cameraHits == CameraHitShading::Cells &&
                  !openrender::frameShadingTime().staticForShading;

    const int stage = hiderFrameValue().numExtraSamples + 10;
    numVertexSamples = (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) ? stage * 2 : stage;
    if (strataFrame)
        numVertexSamples += (openrender::kFrameTimeStrata - 1) * (hiderFrameValue().numExtraSamples + 6);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	pinGrid
// Description			:	Hold a grid with deferred references until the bucket's resolve has run (spec 042, research R3.4)
// Return Value			:	-
// Comments				:	One more reference under the grid's own mutex, the lock and counter flushObjects uses; the grid has at least this bucket's reference when this is called
void CReyes::pinGrid(CRasterGrid *grid) {
    osLock(grid->mutex);
    grid->refCount++;
    osUnlock(grid->mutex);
    pinnedGrids.push_back(grid);
    deferredReport.pinsTaken++;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	releasePinnedGrids
// Description			:	Let go of the grids the bucket pinned
// Return Value			:	-
// Comments				:	flushObjects' own step for each grid: the reference goes under the mutex and the last one deletes the grid
void CReyes::releasePinnedGrids() {
    for (CRasterObject *pinned : pinnedGrids) {
        osLock(pinned->mutex);
        pinned->refCount--;
        deferredReport.pinsReleased++;
        if (pinned->refCount == 0) {
            deferredReport.pinsLastRef++;
            deleteObject(pinned);
        }
        else {
            osUnlock(pinned->mutex);
        }
    }
    pinnedGrids.clear();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	settleTreeField
// Description			:	Decide what a grid's tree field means once the grid has been shaded (spec 042, D20)
// Return Value			:	The flag bits to publish with the shading
// Comments				:	A field no Bxdf batch wrote (a Surface's grid) is dropped; a grid every vertex of which is a full holdout takes the matte path (M7: nothing to light); any
//							other Bxdf's grid is lit at the bucket's end
int CReyes::settleTreeField(CRasterGrid *grid, int numVertices) {
    CTreeField *field = grid->treeField;
    if (field == NULL)
        return 0;

    bool fullHoldout = field->hasKey(0);
    for (int key = 0; fullHoldout && key < field->numKeys(); ++key)
        for (int vertex = 0; fullHoldout && vertex < numVertices; ++vertex)
            if (!field->hasKey(key) || !(field->holdout(key, vertex) >= 1.0f))
                fullHoldout = false;
    if (!field->hasKey(0) || fullHoldout) {
        delete field;
        grid->treeField = NULL;
        return fullHoldout ? RASTER_MATTE : 0;
    }
    return RASTER_DEFERRED_LIGHTING;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	~CReyes
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CReyes::~CReyes() {
    int x, y;
    CBucket *cBucket;

    for (CDeferredRef *block : deferredBlocks)
        delete[] block;

    osLock(bucketMutex);

    // Ditch the buckets
    for (y = 0; y < hiderFrameValue().yBuckets; y++) {
        for (x = 0; x < hiderFrameValue().xBuckets; x++) {
            if ((cBucket = buckets[y][x]) != NULL) {
                CRasterObject *allObjects = cBucket->objects;

                flushObjects(allObjects);

                delete buckets[y][x];
            }
        }
        delete[] buckets[y];
    }
    delete[] buckets;

    // Get rid of the bucket mutex
    osUnlock(bucketMutex);      // Unlock the mutex
    osDeleteMutex(bucketMutex); // Destroy the _unlocked_ mutex

    // Update the global stats
    stats.numRasterGridsCreated += numGridsCreated;
    stats.numRasterVerticesCreated += numVerticesCreated;
    stats.numRasterGridsShaded += numGridsShaded;
    stats.numRasterGridsRendered += numGridsRendered;
    stats.numRasterQuadsRendered += numQuadsRendered;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	renderingLoop
// Description			:	This is the rendering loop for the thread
// Return Value			:	-
// Comments				:
void CReyes::renderingLoop() {
    SHiderWorkUnit job;
    const openrender::FrameParams &fp = openrender::frameParams();

#define computeExtends                                                                                         \
    bucketPixelLeft = context.currentXBucket * hiderFrameValue().bucketWidth;                                  \
    bucketPixelTop = context.currentYBucket * hiderFrameValue().bucketHeight;                                  \
    int availableWidth = hiderFrameValue().xPixels - bucketPixelLeft;                                          \
    if (hiderFrameValue().bucketWidth < availableWidth) {                                                      \
        bucketPixelWidth = hiderFrameValue().bucketWidth;                                                      \
    }                                                                                                          \
    else {                                                                                                     \
        bucketPixelWidth = availableWidth;                                                                     \
    }                                                                                                          \
    int availableHeight = hiderFrameValue().yPixels - bucketPixelTop;                                          \
    if (hiderFrameValue().bucketHeight < availableHeight) {                                                    \
        bucketPixelHeight = hiderFrameValue().bucketHeight;                                                    \
    }                                                                                                          \
    else {                                                                                                     \
        bucketPixelHeight = availableHeight;                                                                   \
    }                                                                                                          \
    tbucketLeft = bucketPixelLeft * fp.sampling.nx - hiderFrameValue().xSampleOffset;                          \
    tbucketTop = bucketPixelTop * fp.sampling.ny - hiderFrameValue().ySampleOffset;                            \
    tbucketRight = (bucketPixelLeft + bucketPixelWidth) * fp.sampling.nx - hiderFrameValue().xSampleOffset;    \
    tbucketBottom = (bucketPixelTop + bucketPixelHeight) * fp.sampling.ny - hiderFrameValue().ySampleOffset;

    // This is da loop
    while (TRUE) {

        // Get the job from the renderer
        job = hiderHost().nextWork(context.thread);

        // Process the job
        if (job.kind == SHiderWorkUnit::End) {

            // End the context, cleanup of incomplete buckets
            // is in the destructor
            break;
        }
        else if (job.kind == SHiderWorkUnit::Bucket) {
            const int x = job.xBucket;
            const int y = job.yBucket;

            assert(x < hiderFrameValue().xBuckets);
            assert(y < hiderFrameValue().yBuckets);

            // Skip the buckets reach the bucket we want
            while ((context.currentXBucket != x) || (context.currentYBucket != y)) {
                computeExtends;
                skip();
            }

            // Render the bucket
            computeExtends;
            render();
        }
        else {
            error(CODE_BUG, "Invalid job for the hider\n");
            break;
        }
    }

#undef computeExtends
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	render
// Description			:	Render the current bucket
// Return Value			:	-
// Comments				:
void CReyes::render() {
    CRasterObject *cObject;
    CPqueue objectQueue;

    __logBucketStart(currentXBucket, currentYBucket);

    // Initialize the opaque depths
    maxDepth = C_INFINITY;

    // Insert the objects into the queue
    osLock(bucketMutex);
    CBucket *cBucket = buckets[context.currentYBucket][context.currentXBucket];
    int nullBucket = (cBucket->objects == NULL);
    int noObjects = TRUE;
    cBucket->queue = &objectQueue;
    while ((cObject = cBucket->objects) != NULL) {
        __logObjectDequeue(cObject, currentXBucket, currentYBucket);
        cBucket->objects = cObject->next[context.thread];
        objectQueue.insert(cObject);
    }
    osUnlock(bucketMutex);

    // Spec 042: the bucket's report for the test seam (deferredReport.h)
    deferredReport = SDeferredReport();

    // Init the rasterizer
    rasterBegin(bucketPixelWidth,
                bucketPixelHeight,
                tbucketLeft,
                tbucketTop,
                nullBucket);

    // Process the objects and patches
    while ((cObject = objectQueue.get(bucketMutex)) != NULL) {

        // Is the object behind the maximum opaque depth ? An object whose nearest depth equals
        // it exactly can still win a tie (rasterTie.h), so only a strictly farther one is culled
        if (cObject->zmin <= maxDepth) {

            __logObjectRasterizeDice(cObject, currentXBucket, currentYBucket);

            // Is this a grid ?
            if (cObject->grid) {
                CRasterGrid *grid = (CRasterGrid *)cObject;

                // Update the stats
                numGridsRendered++;
                numQuadsRendered += grid->udiv * grid->vdiv;

                // Render the grid
                rasterDrawPrimitives(grid);

                // A grid whose colour is lit at the bucket's end is held until the resolve has run: the draw above may have written references to it, and the deferral below
                // would otherwise delete it in the last bucket that draws it (research R3.4)
                if (grid->flags & RASTER_DEFERRED_LIGHTING)
                    pinGrid(grid);

                // Defer the object
                CRasterObject *objectsToDelete = NULL;
                osLock(bucketMutex);
                objectDefer(cObject);
                osUnlock(bucketMutex);

                // Delete the objects we do not need
                flushObjects(objectsToDelete);

                // We rendered objects
                noObjects = FALSE;

                continue;
            }
            else {
                // Dice the object
                osLock(cObject->mutex);

                // Did we dice this object before ?
                if (cObject->diced == FALSE) {
                    if (probeArea(cObject->xbound, cObject->ybound,
                                  tbucketRight - tbucketLeft + 2 * hiderFrameValue().xSampleOffset,
                                  tbucketBottom - tbucketTop + 2 * hiderFrameValue().ySampleOffset,
                                  tbucketLeft,
                                  tbucketTop,
                                  cObject->zmin)) {

                        cObject->object->dice(*this);
                        cObject->diced = TRUE;
                    }
                    else {
                        // We have discovered that the object is occluded
                        // defer it
                        CRasterObject *objectsToDelete = NULL;
                        osUnlock(cObject->mutex);
                        osLock(bucketMutex);
                        objectDefer(cObject);
                        osUnlock(bucketMutex);
                        flushObjects(objectsToDelete);
                        continue;
                    }
                }

                cObject->refCount--;
                if (cObject->refCount == 0) {
                    // Get rid of the object
                    deleteObject(cObject);
                }
                else {
                    // Unlock the object
                    osUnlock(cObject->mutex);
                }

                // Keep going
                continue;
            }
        }
        else {
            osLock(bucketMutex);

            CRasterObject **allObjects = objectQueue.allItems + 1;
            int i = objectQueue.numItems - 1;
            CRasterObject *objectsToDelete = NULL;

            // We killed this bucket
            buckets[context.currentYBucket][context.currentXBucket] = NULL;

            // Defer the current object
            __logObjectOpacityCull(cObject, currentXBucket, currentYBucket);
            objectDefer(cObject);

            // Defer the rest of the objects
            for (; i > 0; i--) {
                cObject = *allObjects++;
                __logObjectOpacityCull(cObject, currentXBucket, currentYBucket);
                objectDefer(cObject);
            }

            objectQueue.numItems = 1;
            buckets[context.currentYBucket][context.currentXBucket] = NULL;

            osUnlock(bucketMutex);

            // Delete the objects we do not need
            flushObjects(objectsToDelete);

            osLock(bucketMutex);

            break;
        }
    }

    __logBucketTerminate(currentXBucket, currentYBucket);

    // All objects must be processed
    buckets[context.currentYBucket][context.currentXBucket] = NULL;
    assert(cBucket->objects == NULL);
    assert(cBucket->queue->numItems == 1);

    osUnlock(bucketMutex);

    // Begin a new memory page
    memBegin(context.threadMemory);

    // Allocate the framebuffer area (from the thread memory)
    float *pixelBuffer = (float *)ralloc(hiderFrameValue().bucketWidth * hiderFrameValue().bucketHeight * hiderFrameValue().numSamples * sizeof(float), context.threadMemory);

    // Get the framebuffer
    rasterEnd(pixelBuffer, noObjects);

    // The resolve (if any) has run: let go of the grids it needed
    releasePinnedGrids();
    if (const DeferredObserver observer = deferredObserver()) {
        observer(deferredReport);
    }

    // Flush the data to the out devices
    // (and, for a netrender, the bucket's data channels: the host does both, in this order)
    hiderHost().commitBucket({bucketPixelLeft, bucketPixelTop, bucketPixelWidth, bucketPixelHeight, pixelBuffer, context.currentXBucket, context.currentYBucket});

    // Restore the memory
    memEnd(context.threadMemory);

    // Lock the bucket one more time
    osLock(bucketMutex);

    // Just have rendered this bucket, so deallocate it
    assert(cBucket->objects == NULL);
    delete cBucket;

    // Advance the bucket
    context.currentXBucket++;
    if (context.currentXBucket == hiderFrameValue().xBuckets) {
        context.currentXBucket = 0;
        context.currentYBucket++;
    }

    // Unlock the bucket
    osUnlock(bucketMutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	skip
// Description			:	Skip the current bucket
// Return Value			:
// Comments				:
void CReyes::skip() {
    CRasterObject *cObject;
    CBucket *cBucket;
    CRasterObject *objectsToDelete = NULL;

    // Defer the objects
    osLock(bucketMutex);
    cBucket = buckets[context.currentYBucket][context.currentXBucket];

    __logBucketSkip(currentXBucket, currentBucket);

    while ((cObject = cBucket->objects) != NULL) {
        cBucket->objects = cObject->next[context.thread];
        __logObjectSkip(cObject, currentXBucket, currentBucket);
        objectDefer(cObject);
    }

    // Just have rendered this bucket, so deallocate it
    delete cBucket;
    buckets[context.currentYBucket][context.currentXBucket] = NULL;

    // Advance the bucket
    context.currentXBucket++;
    if (context.currentXBucket == hiderFrameValue().xBuckets) {
        context.currentXBucket = 0;
        context.currentYBucket++;
    }
    osUnlock(bucketMutex);

    // Delete the objects we do not need
    flushObjects(objectsToDelete);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	inFrustum
// Description			:	IDicer: is the camera-space box in the frustrum?
// Return Value			:	TRUE if it may be visible
// Comments				:	Geometry's inFrustum over the frame's plane equations (spec 054, plan Q18): the same expression
//							as CRenderer::inFrustrum, so the reference to the renderer core is gone from this file
int CReyes::inFrustum(const float *bmin, const float *bmax) {
    return ::inFrustum(geometryFrame(), bmin, bmax);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	drawObject
// Description			:	Draw an object
// Return Value			:	-
// Comments				:	Thread safe
void CReyes::drawObject(CObject *object) {
    const openrender::FrameParams &fp = openrender::frameParams();
    float xmin, xmax, ymin, ymax;
    float x[4], y[4];
    int i;
    const float *bmin = object->bmin;
    const float *bmax = object->bmax;

    // Trivial reject
    if (bmax[COMP_Z] < hiderFrameValue().clipMin) {
        return;
    }
    if (bmin[COMP_Z] > hiderFrameValue().clipMax) {
        return;
    }

    // Clamp da bounding box
    float zmin;
    if (hiderFrameValue().clipMin > bmin[COMP_Z]) {
        zmin = hiderFrameValue().clipMin;
    }
    else {
        zmin = bmin[COMP_Z];
    }
    float zmax;
    if (hiderFrameValue().clipMax < bmax[COMP_Z]) {
        zmax = hiderFrameValue().clipMax;
    }
    else {
        zmax = bmax[COMP_Z];
    }

    assert(zmin <= zmax);

    // Compute the projected extend of the bound in the pixel space
    if (fp.projection == OPTIONS_PROJECTION_PERSPECTIVE) {
        if (zmin < C_EPSILON) {                      // Spanning the eye plane ?
            if (CReyes::inFrustum(bmin, bmax)) { // Are we in the frustrum ?
                                                     // If we can not make the perspective divide
                                                     // Go ahead and process the object now
                object->dice(*this);
            }

            return;
        }

        // Do the perspective divide and figure put the extend on the screen
        const double invMin = fp.imagePlane / (double)zmin;
        const double invMax = fp.imagePlane / (double)zmax;

        x[0] = (float)(bmin[COMP_X] * invMin);
        x[1] = (float)(bmin[COMP_X] * invMax);
        x[2] = (float)(bmax[COMP_X] * invMin);
        x[3] = (float)(bmax[COMP_X] * invMax);
        y[0] = (float)(bmin[COMP_Y] * invMin);
        y[1] = (float)(bmin[COMP_Y] * invMax);
        y[2] = (float)(bmax[COMP_Y] * invMin);
        y[3] = (float)(bmax[COMP_Y] * invMax);

        xmin = xmax = x[0];
        ymin = ymax = y[0];
        for (i = 1; i < 4; i++) {
            if (x[i] < xmin)
                xmin = x[i];
            else if (x[i] > xmax)
                xmax = x[i];

            if (y[i] < ymin)
                ymin = y[i];
            else if (y[i] > ymax)
                ymax = y[i];
        }
    }
    else {
        xmin = bmin[COMP_X];
        ymin = bmin[COMP_Y];
        xmax = bmax[COMP_X];
        ymax = bmax[COMP_Y];
    }

    xmin -= hiderFrameValue().pixelLeft;
    xmax -= hiderFrameValue().pixelLeft;
    ymin -= hiderFrameValue().pixelTop;
    ymax -= hiderFrameValue().pixelTop;

    // Convert to samples, widened by the depth of field (reyesLensBounds.h: the largest scatter of
    // the lens over [zmin, zmax])
    {
        float sampleBound[4] = {xmin, xmax, ymin, ymax};
        reyes_lens::expandBucketBounds(openrender::LensModel::fromFrame(fp), zmin, zmax, fp.dSampledx, fp.dSampledy, sampleBound);
        xmin = sampleBound[0];
        xmax = sampleBound[1];
        ymin = sampleBound[2];
        ymax = sampleBound[3];
    }

    // Trivial reject
    if (xmin > hiderFrameValue().sampleClipRight)
        return;
    if (ymin > hiderFrameValue().sampleClipBottom)
        return;
    if (xmax < hiderFrameValue().sampleClipLeft)
        return;
    if (ymax < hiderFrameValue().sampleClipTop)
        return;

    if (0 > xmin) {
        xmin = 0;
    }
    if (0 > ymin) {
        ymin = 0;
    }
    if (hiderFrameValue().sampleClipRight < xmax) {
        xmax = hiderFrameValue().sampleClipRight;
    }
    if (hiderFrameValue().sampleClipBottom < ymax) {
        ymax = hiderFrameValue().sampleClipBottom;
    }

    // Record the object
    CRasterObject *cObject = newObject(object);
    cObject->xbound[0] = (int)floor(xmin); // Save the bound of the object for future reference
    cObject->xbound[1] = (int)floor(xmax);
    cObject->ybound[0] = (int)floor(ymin);
    cObject->ybound[1] = (int)floor(ymax);

    // disable gross opacity culling for objects which need hidden surfaces shaded
    // this is only OK because cObject->zmin is not used to update the max opaque depth
    if (object->attributes->flags & ATTRIBUTES_FLAGS_SHADE_HIDDEN)
        cObject->zmin = -C_INFINITY;
    else
        cObject->zmin = zmin;

    // Insert the object into the bucket its in
    insertObject(cObject);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	drawGrid
// Description			:	Draw a grid
// Return Value			:	-
// Comments				:	Thread safe
void CReyes::drawGrid(CSurface *object, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, const CGridSnap *snap) {
    // Create a grid on the surface
    CRasterGrid *nGrid;

    // Initialize the grid
    nGrid = newGrid(object, FALSE, (udiv + 1), (vdiv + 1));
    nGrid->dim = SHADING_2D_GRID;
    nGrid->umin = umin;
    nGrid->umax = umax;
    nGrid->vmin = vmin;
    nGrid->vmax = vmax;
    nGrid->udiv = udiv;
    nGrid->vdiv = vdiv;

    // The boundary vertices drawn on a neighbouring grid's boundary
    if (snap != NULL && !snap->index.empty()) {
        const int n = (int)snap->index.size();
        nGrid->numSnaps = n;
        nGrid->snapIndex = new int[n];
        nGrid->snapTermStart = new int[n + 1];
        nGrid->snapTerms = new float[snap->terms.size()];
        nGrid->snapP = new float[n * 3 * 2];
        memcpy(nGrid->snapIndex, snap->index.data(), n * sizeof(int));
        memcpy(nGrid->snapTermStart, snap->termStart.data(), (n + 1) * sizeof(int));
        memcpy(nGrid->snapTerms, snap->terms.data(), snap->terms.size() * sizeof(float));
    }

    // Sample the grid
    shadeGrid(nGrid, TRUE); // Just the position

    // Insert the grid into the buckets
    insertGrid(nGrid, 0);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	drawPoints
// Description			:	Draw bunch of points
// Return Value			:	-
// Comments				:	Thread safe
void CReyes::drawPoints(CSurface *object, int numPoints) {
    // Create a grid on the surface
    CRasterGrid *nGrid;
    // Create the grid
    nGrid = newGrid(object, TRUE, numPoints, 1);
    nGrid->dim = SHADING_0D;
    nGrid->umin = 0;
    nGrid->umax = 0;
    nGrid->vmin = 0;
    nGrid->vmax = 0;
    nGrid->udiv = 1;
    nGrid->vdiv = numPoints;

    // Sample the grid
    shadeGrid(nGrid, TRUE); // Just the position

    // Dispatch the lines to the renderer
    insertGrid(nGrid, RASTER_POINT);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	snapGrid
// Description			:	Evaluate the surface points a grid's snapped
//							boundary vertices are drawn at (GitHub #51)
// Return Value			:	-
// Comments				:	The points are vertices of neighbouring grids,
//							evaluated at the same (u, v) and projected the same
//							way, so they land bit-identically on those grids'
//							vertices. Only undisplaced surfaces snap.
void CReyes::snapGrid(CRasterGrid *grid, int moving) {
    float **varying = context.currentShadingState->varying;
    CSurface *object = (CSurface *)(grid->object);
    const int n = grid->numSnaps;
    const int numTerms = grid->snapTermStart[n];
    const int chunk = context.currentShadingState->services->maxGridSize(); // The varyings hold a grid
    float *points = new float[numTerms * 3];

    for (int sample = 0; sample <= moving; sample++) {

        // The surface points, at most a grid at a time
        for (int first = 0; first < numTerms; first += chunk) {
            const int count = std::min(chunk, numTerms - first);
            float *u = varying[VARIABLE_U];
            float *v = varying[VARIABLE_V];
            float *time = varying[VARIABLE_TIME];
            for (int t = 0; t < count; t++) {
                u[t] = grid->snapTerms[(first + t) * 3];
                v[t] = grid->snapTerms[(first + t) * 3 + 1];
                time[t] = (float)sample;
            }

            shadeSurface(object, count, 1, SHADING_0D, (sample ? PARAMETER_END_SAMPLE : PARAMETER_BEGIN_SAMPLE) | PARAMETER_P, TRUE, libshader::BatchOrigin::Displacement);
            camera2samples(count, varying[VARIABLE_P]);
            memcpy(points + first * 3, varying[VARIABLE_P], count * 3 * sizeof(float));
        }

        // Each position, summed in the order the terms were built, so grids
        // sharing a vertex compute it identically
        float *P = grid->snapP + sample * n * 3;
        for (int i = 0; i < n; i++, P += 3) {
            initv(P, 0);
            for (int t = grid->snapTermStart[i]; t < grid->snapTermStart[i + 1]; t++) {
                const float w = grid->snapTerms[t * 3 + 2];
                P[0] += w * points[t * 3];
                P[1] += w * points[t * 3 + 1];
                P[2] += w * points[t * 3 + 2];
            }
        }
    }

    delete[] points;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	applySnaps
// Description			:	Move a grid's snapped boundary vertices onto the
//							points snapGrid() evaluated
// Return Value			:	-
// Comments				:	P is projected; sample 0 is shutter open, 1 close
void CReyes::applySnaps(const CRasterGrid *grid, float *P, int sample) {
    const float *src = grid->snapP + sample * grid->numSnaps * 3;
    for (int i = 0; i < grid->numSnaps; i++, src += 3)
        movvv(P + grid->snapIndex[i] * 3, src);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	shadeGrid
// Description			:	Shade a grid
// Return Value			:	-
// Comments				:
void CReyes::shadeGrid(CRasterGrid *grid, int Ponly) {
    // The flags shading decides (RASTER_TRANSPARENT, RASTER_MATTE, RASTER_LOD): published with the RASTER_UNSHADED clear, never one by one (GitHub #112)
    int shadedBits = 0;


    // Make sure we shade a grid only once
    if (Ponly == FALSE) {
        osLock(grid->mutex);

        if (!(grid->flags & RASTER_UNSHADED)) {
            osUnlock(grid->mutex);
            return;
        }
    }

    if (grid->dim == SHADING_0D) {
        // This is a 0 dimensional point cloud
        int i;
        float **varying = context.currentShadingState->varying;
        int numPoints = grid->vdiv;
        float *sizeArray;
        CSurface *object = (CSurface *)(grid->object);
        const CAttributes *attributes = object->attributes;
        float *sizes;

        if (Ponly) {
            // Set the flags
            grid->flags = extraPrimitiveFlags | RASTER_POINT | RASTER_UNSHADED;
            if (attributes->flags & ATTRIBUTES_FLAGS_SHADE_HIDDEN)
                grid->flags |= RASTER_UNDERCULL | RASTER_SHADE_HIDDEN;
            if (attributes->flags & ATTRIBUTES_FLAGS_SHADE_BACKFACE)
                grid->flags |= RASTER_UNDERCULL | RASTER_SHADE_BACKFACE;

            // Do we have motion blur?
            if ((hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) && (object->moving()))
                grid->flags |= RASTER_MOVING;

            // Reset the size variable
            varying[VARIABLE_WIDTH][0] = -C_INFINITY;
            varying[VARIABLE_CONSTANTWIDTH][0] = -C_INFINITY;

            // Shade the points
            shadeSurface(object, numPoints, 1, SHADING_0D, PARAMETER_BEGIN_SAMPLE | PARAMETER_P, TRUE, libshader::BatchOrigin::Displacement);

            // Figure out the size of the ribbon
            sizeArray = varying[VARIABLE_WIDTH];
            if (varying[VARIABLE_WIDTH][0] == -C_INFINITY) {
                if (varying[VARIABLE_CONSTANTWIDTH][0] == -C_INFINITY) {
                    // So width is set
                    for (i = 0; i < numPoints; i++)
                        sizeArray[i] = 1;
                }
                else {
                    const float tmp = varying[VARIABLE_CONSTANTWIDTH][0];

                    for (i = 0; i < numPoints; i++)
                        sizeArray[i] = tmp;
                }
            }

            // Project the points
            distance2samples(numPoints, sizeArray, varying[VARIABLE_P]);
            camera2samples(numPoints, varying[VARIABLE_P]);

            // Copy the point samples
            copyPoints(numPoints, varying, grid->vertices, 0);

            // Make sure we record the point sizes
            for (sizes = grid->sizes, i = numPoints; i > 0; i--, sizes += 2) {
                sizes[0] = (*sizeArray++ * 0.5f);
            }
        }
        else {
            float *Oi;

            // Sanity check
            numGridsShaded++;

            // Spec 042 (D20): a point set's Bxdf trees are captured per point, one key per sample time, and its colour is lit at the bucket's end like a grid's
            CTreeField *field = NULL;
            if (integratorRenders())
                field = new CTreeField(numPoints, CTreeField::numKeysFor(false, (grid->flags & RASTER_MOVING) != 0));
            grid->treeField = field;

            // Shade the points
            {
                CHider::DeferredCapture capture(*this, field, 0);
                shadeSurface(object, numPoints, 1, SHADING_0D, PARAMETER_BEGIN_SAMPLE | PARAMETER_P, FALSE, libshader::BatchOrigin::CameraVisibility);
            }

            // Copy the point samples
            copySamples(numPoints, varying, grid->vertices, 0);

            // Check if we're opaque
            for (Oi = varying[VARIABLE_OI], i = numPoints; i > 0; i--, Oi += 3) {
                if ((int)(Oi[0] < hiderFrameValue().opacityThreshold[0]) | (Oi[1] < hiderFrameValue().opacityThreshold[1]) | (Oi[2] < hiderFrameValue().opacityThreshold[2])) {
                    shadedBits |= RASTER_TRANSPARENT;
                    break;
                }
            }

            // We require matte and LOD flagged grids to have been shaded / displaced
            if (attributes->flags & ATTRIBUTES_FLAGS_MATTE)
                shadedBits |= RASTER_MATTE;
            if (attributes->flags & ATTRIBUTES_FLAGS_LOD)
                shadedBits |= RASTER_LOD;
        }

        // Do we have motion ?
        if (grid->flags & RASTER_MOVING) {

            if (Ponly) {
                // Reset the size variable
                varying[VARIABLE_WIDTH][0] = -C_INFINITY;
                varying[VARIABLE_CONSTANTWIDTH][0] = -C_INFINITY;

                // Shade the points
                shadeSurface(object, numPoints, 1, SHADING_0D, PARAMETER_END_SAMPLE | PARAMETER_P, TRUE, libshader::BatchOrigin::Displacement);

                // Figure out the size of the points
                sizeArray = varying[VARIABLE_WIDTH];
                if (varying[VARIABLE_WIDTH][0] == -C_INFINITY) {
                    if (varying[VARIABLE_CONSTANTWIDTH][0] == -C_INFINITY) {
                        // So width is set
                        for (i = 0; i < numPoints; i++)
                            sizeArray[i] = 1;
                    }
                    else {
                        const float tmp = varying[VARIABLE_CONSTANTWIDTH][0];

                        for (i = 0; i < numPoints; i++)
                            sizeArray[i] = tmp;
                    }
                }

                // Project the points
                distance2samples(numPoints, sizeArray, varying[VARIABLE_P]);
                camera2samples(numPoints, varying[VARIABLE_P]);

                // Copy the point samples
                copyPoints(numPoints, varying, grid->vertices, 1);

                // Make sure we record the point sizes
                for (sizes = grid->sizes, i = numPoints; i > 0; i--, sizes += 2) {
                    sizes[1] = (*sizeArray++) * 0.5f;
                }
            }
            else {
                // Shade the points
                {
                    CHider::DeferredCapture capture(*this, grid->treeField, 1);
                    shadeSurface(object, numPoints, 1, SHADING_0D, PARAMETER_END_SAMPLE | PARAMETER_P, FALSE, libshader::BatchOrigin::CameraVisibility);
                }

                // Copy the point samples
                copySamples(numPoints, varying, grid->vertices, 1);
            }
        }

        if (!Ponly)
            shadedBits |= settleTreeField(grid, numPoints);
    }
    else {
        assert(grid->dim == SHADING_2D_GRID);

        // This is a 2 dimensional surface
        int k;
        float **varying = context.currentShadingState->varying;
        CSurface *object = (CSurface *)(grid->object);
        const CAttributes *attributes = object->attributes;
        const int udiv = grid->udiv;
        const int vdiv = grid->vdiv;
        float *Oi;

        const int numVertices = (udiv + 1) * (vdiv + 1); // The number of vertices to shade

        assert(numVertices <= (int)hiderFrameValue().maxGridSize);

        // Evaluate where the snapped boundary vertices are drawn, before the
        // grid's own vertices take the varyings
        if (Ponly && grid->numSnaps > 0)
            snapGrid(grid, (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) && object->moving());

        // Shade the points in the patch: the vertex parameters and the shading are CHider::shadeGridVertices (spec 054), shared with the
        // raytrace cell shader; the stores and the call are the ones this function made inline before
        if (Ponly) {

            // The flags and the coverage mask are set between the parameters being written and the displacement, as before
            shadeGridVertices(object, udiv, vdiv, grid->umin, grid->umax, grid->vmin, grid->vmax, 0, PARAMETER_BEGIN_SAMPLE | PARAMETER_P, TRUE, [&]() {
                // Set the flags
                if (attributes->flags & ATTRIBUTES_FLAGS_DOUBLE_SIDED) {
                    grid->flags = RASTER_DRAW_FRONT | RASTER_DRAW_BACK | RASTER_UNSHADED | extraPrimitiveFlags;
                }
                else {
                    if (attributes->flags & ATTRIBUTES_FLAGS_INSIDE) { // Flip
                        grid->flags = RASTER_DRAW_FRONT | RASTER_UNSHADED | extraPrimitiveFlags;
                    }
                    else {
                        grid->flags = RASTER_DRAW_BACK | RASTER_UNSHADED | extraPrimitiveFlags;
                    }
                }
                if (attributes->flags & ATTRIBUTES_FLAGS_SHADE_HIDDEN)
                    grid->flags |= RASTER_UNDERCULL | RASTER_SHADE_HIDDEN;
                if (attributes->flags & ATTRIBUTES_FLAGS_SHADE_BACKFACE)
                    grid->flags |= RASTER_UNDERCULL | RASTER_SHADE_BACKFACE;
                if (attributes->flags & ATTRIBUTES_FLAGS_CONSTANT_SHADING)
                    grid->flags |= RASTER_CONSTANT_SHADING;

                // Do we have motion blur ? A grid of a frame that shades over the shutter always draws through the moving path, its positions equal at
                // the two ends when it does not move (NQ4): its colour changes over the shutter even when it does not
                if ((hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) && (object->moving()))
                    grid->flags |= RASTER_MOVING;
                else if (strataFrame)
                    grid->flags |= RASTER_MOVING;
                grid->hasStrata = strataFrame;

                // Which micropolygons exist: the object's region (a spatial trim)
                // decides from its undisplaced surface, so ask before displacing
                if (object->region != NULL && grid->coverage == NULL) {
                    grid->coverage = new unsigned char[udiv * vdiv];
                    memset(grid->coverage, 1, udiv * vdiv);
                    object->regionCoverage(this, udiv, vdiv, varying[VARIABLE_U], varying[VARIABLE_V], grid->coverage);
                }
            });

            // Project the P into samples
            camera2samples(numVertices, varying[VARIABLE_P]);
            applySnaps(grid, varying[VARIABLE_P], 0);

            // Save the vertex data
            copyPoints(numVertices, varying, grid->vertices, 0);
        }
        else {
            // Sanity check
            numGridsShaded++;

            // Spec 042 (D20): in a direct frame the Bxdf's trees are captured at each time key the grid is shaded at, and its colour is lit at the bucket's end
            CTreeField *field = NULL;
            if (integratorRenders())
                field = new CTreeField(numVertices, CTreeField::numKeysFor(grid->hasStrata, (grid->flags & RASTER_MOVING) != 0));
            grid->treeField = field;

            // Shade the sucker
            {
                CHider::DeferredCapture capture(*this, field, 0);
                shadeGridVertices(object, udiv, vdiv, grid->umin, grid->umax, grid->vmin, grid->vmax, 0, PARAMETER_BEGIN_SAMPLE | PARAMETER_P, FALSE);
            }

            // Save the vertex data. An output variable named P is the shader's P (camera space): the vertices' own P is
            // the P-only pass's, so nothing here projects it (GitHub #230)
            copySamples(numVertices, varying, grid->vertices, 0);

            // Check the transparency
            Oi = varying[VARIABLE_OI];
            for (k = numVertices; k > 0; k--, Oi += 3) {
                if ((int)(Oi[0] < hiderFrameValue().opacityThreshold[0]) | (Oi[1] < hiderFrameValue().opacityThreshold[1]) | (Oi[2] < hiderFrameValue().opacityThreshold[2])) {
                    shadedBits |= RASTER_TRANSPARENT;
                    break;
                }
            }

            // We require matte and LOD flagged grids to have been shaded / displaced
            if (attributes->flags & ATTRIBUTES_FLAGS_MATTE)
                shadedBits |= RASTER_MATTE;
            if (attributes->flags & ATTRIBUTES_FLAGS_LOD)
                shadedBits |= RASTER_LOD;
        }

        // Do we have motion blur ?
        if (grid->flags & RASTER_MOVING) {
            if (Ponly) {
                if ((hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) && object->moving()) {
                    // Shade the sucker
                    shadeGridVertices(object, udiv, vdiv, grid->umin, grid->umax, grid->vmin, grid->vmax, 1, PARAMETER_END_SAMPLE | PARAMETER_P, TRUE);

                    // Project the P into samples
                    camera2samples(numVertices, varying[VARIABLE_P]);
                    applySnaps(grid, varying[VARIABLE_P], 1);
                }

                // Copy the vertex data (a grid that does not move, in a frame that shades over the shutter, keeps the positions it has: they are
                // the samples-space ones the first stage just copied, the snapped boundary vertices included)
                copyPoints(numVertices, varying, grid->vertices, 1);
            }
            else if (grid->hasStrata) {
                // The 15 inner strata and the last one (Phase 5)
                shadedBits |= shadeStrata(grid);
            }
            else {
                // Shade the sucker
                {
                    CHider::DeferredCapture capture(*this, grid->treeField, 1);
                    shadeGridVertices(object, udiv, vdiv, grid->umin, grid->umax, grid->vmin, grid->vmax, 1, PARAMETER_END_SAMPLE | PARAMETER_P, FALSE);
                }

                // Copy the vertex data (no projection: see the first stage)
                copySamples(numVertices, varying, grid->vertices, 1);
            }
        }

        if (!Ponly)
            shadedBits |= settleTreeField(grid, numVertices);
    }

    // If we've been shading, reset the flags and unlock the mutex
    if (Ponly == FALSE) {
        assert(grid->flags & RASTER_UNSHADED);
        // Publish the shaded vertex data: a thread that reads the flags unlocked (rasterDrawPrimitives) and sees
        // RASTER_UNSHADED cleared sees everything written above (GitHub #127)
        grid->publishShaded(shadedBits);

        osUnlock(grid->mutex);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	copyPoints
// Description			:	Copy the point data
// Return Value			:	-
// Comments				:
void CReyes::copyPoints(int numVertices, float **varying, float *vertices, int stage) {
    const openrender::FrameParams &fp = openrender::frameParams();
    const float *P = varying[VARIABLE_P];
    const int disp = (hiderFrameValue().numExtraSamples + 10) * stage;
    int i;

    // Copy the samples
    vertices += disp;
    for (i = numVertices; i > 0; i--, P += 3, vertices += numVertexSamples) {
        movvv(vertices, P);
    }

    // If we have depth of field, compute that
    if ((fp.aperture != 0) && (stage == 0)) {

        assert(disp == 0);

        // Roll back to the beginning
        vertices -= numVertices * numVertexSamples;

        // Compute the circle of confusion: the signed screen-space radius of the lens model, which only the
        // scatter reads as it is; every bound takes its magnitude (reyesLensBounds.h)
        const openrender::LensModel lens = openrender::LensModel::fromFrame(fp);
        for (i = numVertices; i > 0; i--, vertices += numVertexSamples) {
            const float z = vertices[COMP_Z];

            vertices[9] = lens.circleOfConfusion(z);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	copySamples
// Description			:	Copy the shading data over
// Return Value			:	-
// Comments				:	Thread safe
void CReyes::copySamples(int numVertices, float **varying, float *vertices, int stage) {
    const int disp = (hiderFrameValue().numExtraSamples + 10) * stage;
    copySamplesTo(numVertices, varying, vertices, disp + 3, disp + 6, disp + 10);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	copySamplesTo
// Description			:	Copy the shading data to a vertex record's offsets of Ci, Oi and the extra samples
// Return Value			:	-
// Comments				:	Thread safe. The two stages keep Ci at +3, Oi at +6 and the extra samples at +10 (after the position and the circle of confusion);
//							an inner stratum (Phase 5) has no position: Ci at +0, Oi at +3 and the extra samples at +6 of its slot
void CReyes::copySamplesTo(int numVertices, float **varying, float *vertices, int ciOffset, int oiOffset, int extraOffset) {
    const float *C = varying[VARIABLE_CI];
    const float *O = varying[VARIABLE_OI];
    int i, j, k, l;
    const OrFilmLayout &layout = *hiderFilm().layout;
    const int *cOrder = layout.sampleOrder;
    const float *s;
    float *d;

    // Copy the color and opacity
    for (i = numVertices, d = vertices; i > 0; i--, C += 3, O += 3, d += numVertexSamples) {
        movvv(d + ciOffset, C);
        movvv(d + oiOffset, O);
    }

    // Do the extra samples
    k = extraOffset;
    for (i = 0; i < layout.numExtraChannels; i++) {
        const int outType = *cOrder++;
        const int channelSamples = *cOrder++;

        // This is the source
        s = varying[outType];

        // This is where we want to save it
        d = vertices + k;

        switch (channelSamples) {
            case 0:
                break;
            case 1:
                for (j = 0; j < numVertices; j++, d += numVertexSamples) {
                    d[0] = *s++;
                }
                k++;
                break;
            case 2:
                for (j = 0; j < numVertices; j++, d += numVertexSamples) {
                    d[0] = *s++;
                    d[1] = *s++;
                }
                k += 2;
                break;
            case 3:
                for (j = 0; j < numVertices; j++, d += numVertexSamples) {
                    d[0] = *s++;
                    d[1] = *s++;
                    d[2] = *s++;
                }
                k += 3;
                break;
            case 4:
                for (j = 0; j < numVertices; j++, d += numVertexSamples) {
                    d[0] = *s++;
                    d[1] = *s++;
                    d[2] = *s++;
                    d[3] = *s++;
                }
                k += 4;
                break;
            default:
                for (j = 0; j < numVertices; j++, d += numVertexSamples) {
                    for (l = 0; l < channelSamples; l++)
                        d[l] = *s++;
                }
                k += channelSamples;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	shadeStrata
// Description			:	Shade a grid at the 15 inner time strata and at the last one (Phase 5)
// Return Value			:	-
// Comments				:	Stage 0 (t = 0) was shaded by the caller. The strata go through the hider's shadeGridStratum, the function the raytrace cell shader
//							shades through, so a stratum has the same parameters, samples and keys on both. Stratum 16 is the second stage; stratum k (1 to 15) is
//							the slot k after the two stages. The grid is transparent when any stratum is.
int CReyes::shadeStrata(CRasterGrid *grid) {
    int bits = 0; // The result flags of the shading, published by shadeGrid with the RASTER_UNSHADED clear
    float **varying = context.currentShadingState->varying;
    CSurface *object = (CSurface *)(grid->object);
    const int numVertices = (grid->udiv + 1) * (grid->vdiv + 1);
    const int stage = hiderFrameValue().numExtraSamples + 10;
    const int slot = hiderFrameValue().numExtraSamples + 6;
    const bool moves = (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLEMOTION) != 0 && object->moving();

    for (int k = 1; k <= openrender::kFrameTimeStrata; k++) {
        {
            CHider::DeferredCapture capture(*this, grid->treeField, k);
            shadeGridStratum(object, grid->udiv, grid->vdiv, grid->umin, grid->umax, grid->vmin, grid->vmax, k, moves);
        }
        if (k == openrender::kFrameTimeStrata) {
            copySamples(numVertices, varying, grid->vertices, 1);
        }
        else {
            const int base = 2 * stage + (k - 1) * slot;
            copySamplesTo(numVertices, varying, grid->vertices, base, base + 3, base + 6);
        }

        // The grid is transparent when any stratum is
        const float *Oi = varying[VARIABLE_OI];
        for (int j = numVertices; j > 0; j--, Oi += 3) {
            if ((int)(Oi[0] < hiderFrameValue().opacityThreshold[0]) | (Oi[1] < hiderFrameValue().opacityThreshold[1]) | (Oi[2] < hiderFrameValue().opacityThreshold[2])) {
                bits |= RASTER_TRANSPARENT;
                break;
            }
        }
    }
    return bits;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	newObject
// Description			:	Allocate a new raster object
// Return Value			:	-
// Comments				:	Thread safe
CReyes::CRasterObject *CReyes::newObject(CObject *cObject) {
    CRasterObject *nObject;

    nObject = new CRasterObject;
    nObject->next = new CRasterObject *[hiderFrameValue().numThreads];
    nObject->object = cObject;
    nObject->diced = FALSE; // FIXME: Can combine diced and grid into one integer
    nObject->grid = FALSE;
    nObject->refCount = 0;
    osCreateMutex(nObject->mutex);

    cObject->attach();

    atomicIncrement(stats.numRasterObjects);

    return nObject;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	newGrid
// Description			:	Initialize a grid by copying the points
// Return Value			:	-
// Comments				:	Thread safe
CReyes::CRasterGrid *CReyes::newGrid(CSurface *object, int points, int numVerticesU, int numVerticesV) {
    CRasterGrid *grid;

    const int numVertices = numVerticesU * numVerticesV;

    grid = new CRasterGrid;
    grid->next = new CRasterObject *[hiderFrameValue().numThreads];
    grid->object = object;
    grid->diced = TRUE;
    grid->grid = TRUE;
    grid->refCount = 0;
    osCreateMutex(grid->mutex);

    // Allocate grid specific fields
    grid->numVertices = numVertices;
    grid->vertices = new float[numVertices * numVertexSamples];
    if (points) {
        grid->bounds = new int[numVertices * 4];
        grid->sizes = new float[numVertices * 2];
    }
    else {
        grid->bounds = new int[(numVerticesU - 1) * (numVerticesV - 1) * 4];
        grid->sizes = NULL;
    }
    grid->hasStrata = false; // Set by shadeGrid() for a 2-D grid of a frame that shades over the shutter (Phase 5)
    grid->treeField = NULL;  // Allocated by shadeGrid() for a Bxdf's grid in a direct frame (spec 042)
    grid->quadStratumBounds = NULL; // Allocated in insertGrid for moving quad grids
    grid->timeStrata = 0;
    grid->coverage = NULL; // Allocated by shadeGrid() when the object has a region
    grid->numSnaps = 0; // Set by drawGrid() when the grid snaps its boundary
    grid->snapIndex = NULL;
    grid->snapTermStart = NULL;
    grid->snapTerms = NULL;
    grid->snapP = NULL;

    object->attach();

    atomicIncrement(stats.numRasterGrids);
    numGridsCreated++;
    numVerticesCreated += numVertices;

    return grid;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	deleteObject
// Description			:	Delete a raster object
// Return Value			:	-
// Comments				:	detach is not thread safe. dObject->mutex must be locked
void CReyes::deleteObject(CRasterObject *dObject) {

    assert(dObject->refCount == 0);

    // Detach from the object
    dObject->object->detach();

    __logObjectDelete(dObject, currentXBucket, currentYBucket);
    __recordObjectDelete(dObject);

    if (dObject->grid) {
        CRasterGrid *grid = (CRasterGrid *)dObject;

        // Decrement the active grid counter
        atomicDecrement(stats.numRasterGrids);

        // Delete the grid data
        osUnlock(dObject->mutex);      // Unlock the mutex
        osDeleteMutex(dObject->mutex); // Destroy the _unlocked_ mutex
        delete[] dObject->next;
        delete[] grid->vertices;
        delete[] grid->bounds;
        if (grid->quadStratumBounds != NULL)
            delete[] grid->quadStratumBounds;
        if (grid->coverage != NULL)
            delete[] grid->coverage;
        if (grid->numSnaps > 0) {
            delete[] grid->snapIndex;
            delete[] grid->snapTermStart;
            delete[] grid->snapTerms;
            delete[] grid->snapP;
        }
        if (grid->sizes != NULL)
            delete[] grid->sizes;
        delete grid->treeField;
        delete grid;
    }
    else {

        // Decrement the active object counter
        atomicDecrement(stats.numRasterObjects);

        // Delete the object data
        osUnlock(dObject->mutex);      // Unlock the mutex
        osDeleteMutex(dObject->mutex); // Destroy the _unlocked_ mutex
        delete[] dObject->next;
        delete dObject;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	insertGrid
// Description			:	Compute the grid bound and insert the grid into the correct bucket
// Return Value			:	-
// Comments				:	Thread safe
void CReyes::insertGrid(CRasterGrid *grid, int flags) {
    const openrender::FrameParams &fp = openrender::frameParams();
    // Compute the grid bound and insert it
    int i;
    const float *cVertex;

    // Compute the bound of the grid
    float xmin = C_INFINITY;
    float ymin = C_INFINITY;
    float zmin = C_INFINITY;
    float xmax = -C_INFINITY;
    float ymax = -C_INFINITY;
    float zmax = -C_INFINITY;
    for (cVertex = grid->vertices, i = grid->numVertices; i > 0; i--, cVertex += numVertexSamples) {
        if (cVertex[0] < xmin)
            xmin = cVertex[0];
        if (cVertex[1] < ymin)
            ymin = cVertex[1];
        if (cVertex[2] < zmin)
            zmin = cVertex[2];
        if (cVertex[0] > xmax)
            xmax = cVertex[0];
        if (cVertex[1] > ymax)
            ymax = cVertex[1];
        if (cVertex[2] > zmax)
            zmax = cVertex[2];
    }

    // Account for the motion if applicable
    if (grid->flags & RASTER_MOVING) {

        for (cVertex = grid->vertices + hiderFrameValue().numExtraSamples + 10, i = grid->numVertices; i > 0; i--, cVertex += numVertexSamples) {
            if (cVertex[0] < xmin)
                xmin = cVertex[0];
            if (cVertex[1] < ymin)
                ymin = cVertex[1];
            if (cVertex[2] < zmin)
                zmin = cVertex[2];
            if (cVertex[0] > xmax)
                xmax = cVertex[0];
            if (cVertex[1] > ymax)
                ymax = cVertex[1];
            if (cVertex[2] > zmax)
                zmax = cVertex[2];
        }

        // For camera rotation, the arc between t=0 and t=1 raster-space positions
        // can bulge outside the chord-based bounding box. Sample intermediate times
        // and expand the grid-level bounds to cover the full arc.
        if (fp.camera.hasRotation) {
            static const float kArcTimes[] = {0.25f, 0.5f, 0.75f};
            for (int ti = 0; ti < 3; ti++) {
                const float jt = kArcTimes[ti];
                matrix Mjt;
                openrender::motion::cameraRotationAt(Mjt, fp.camera.relRotQ, jt);
                const float tx = jt * fp.camera.relTrans[0];
                const float ty_t = jt * fp.camera.relTrans[1];
                const float tz = jt * fp.camera.relTrans[2];
                for (cVertex = grid->vertices, i = grid->numVertices; i > 0; i--, cVertex += numVertexSamples) {
                    const float _z = cVertex[COMP_Z];
                    // vertex buffer is in sample space; un-project to screen then camera
                    const float _sx = cVertex[COMP_X] / fp.dSampledx + hiderFrameValue().pixelLeft;
                    const float _sy = cVertex[COMP_Y] / fp.dSampledy + hiderFrameValue().pixelTop;
                    float _cp[3] = {_sx * _z * fp.invImagePlane, _sy * _z * fp.invImagePlane, _z};
                    float _rp[3];
                    mulmp(_rp, Mjt, _cp);
                    _rp[0] += tx;
                    _rp[1] += ty_t;
                    _rp[2] += tz;
                    if (_rp[2] > C_EPSILON) {
                        const float rxjt = (fp.imagePlane * _rp[0] / _rp[2] - hiderFrameValue().pixelLeft) * fp.dSampledx;
                        const float ryjt = (fp.imagePlane * _rp[1] / _rp[2] - hiderFrameValue().pixelTop) * fp.dSampledy;
                        if (rxjt < xmin)
                            xmin = rxjt;
                        if (rxjt > xmax)
                            xmax = rxjt;
                        if (ryjt < ymin)
                            ymin = ryjt;
                        if (ryjt > ymax)
                            ymax = ryjt;
                    }
                }
            }
        }
    }

    if (fp.aperture != 0) {
        // Expand the bound by the maximum focal blur amount
        const reyes_lens::SampleExpansion e =
            reyes_lens::expansion(reyes_lens::maxAbsCoc(openrender::LensModel::fromFrame(fp), zmin, zmax), fp.dSampledx, fp.dSampledy);

        xmin -= e.x;
        xmax += e.x;
        ymin -= e.y;
        ymax += e.y;
    }

    // Trivial reject
    if ((xmin > hiderFrameValue().sampleClipRight) || (ymin > hiderFrameValue().sampleClipBottom) || (xmax < hiderFrameValue().sampleClipLeft) || (ymax < hiderFrameValue().sampleClipTop)) {
        deleteObject(grid);
        return;
    }

    // Compute the primitive bounds
    if (flags & RASTER_POINT) {
        int i;
        float maxmaxSize = -C_INFINITY;
        const float *sizes = grid->sizes;
        const float *vertices = grid->vertices;
        int *bounds = grid->bounds;

        // Compute the bounds for every point
        for (i = grid->numVertices; i > 0; i--, vertices += numVertexSamples, sizes += 2, bounds += 4) {
            float xbound[2];
            float ybound[2];
            const float *P = vertices;

            xbound[0] = P[0];
            xbound[1] = P[0];
            ybound[0] = P[1];
            ybound[1] = P[1];

            if (grid->flags & RASTER_MOVING) {
                P += hiderFrameValue().numExtraSamples + 10;

                if (P[0] < xbound[0]) {
                    xbound[0] = P[0];
                }
                if (P[0] > xbound[1]) {
                    xbound[1] = P[0];
                }
                if (P[1] < ybound[0]) {
                    ybound[0] = P[1];
                }
                if (P[1] > ybound[1]) {
                    ybound[1] = P[1];
                }

                float maxSize;
                if (sizes[1] > sizes[0]) {
                    maxSize = sizes[1];
                }
                else {
                    maxSize = sizes[0];
                }

                xbound[0] -= maxSize;
                ybound[0] -= maxSize;
                xbound[1] += maxSize;
                ybound[1] += maxSize;

                if (maxSize > maxmaxSize)
                    maxmaxSize = maxSize;
            }
            else {
                xbound[0] -= sizes[0];
                ybound[0] -= sizes[0];
                xbound[1] += sizes[0];
                ybound[1] += sizes[0];

                if (sizes[0] > maxmaxSize)
                    maxmaxSize = sizes[0];
            }

            // Expand the bound by the focal blur amount
            if (fp.aperture != 0) {
                const reyes_lens::SampleExpansion e = reyes_lens::expansion(vertices[9], fp.dSampledx, fp.dSampledy);

                xbound[0] -= e.x;
                xbound[1] += e.x;
                ybound[0] -= e.y;
                ybound[1] += e.y;
            }

            bounds[0] = (int)floor(xbound[0]); // xmin
            bounds[1] = (int)floor(xbound[1]); // xmax
            bounds[2] = (int)floor(ybound[0]); // ymin
            bounds[3] = (int)floor(ybound[1]); // ymax
        }

        xmin -= maxmaxSize;
        ymin -= maxmaxSize;
        xmax += maxmaxSize;
        ymax += maxmaxSize;
    }
    else {
        int i, j;
        const int udiv = grid->udiv;
        const int vdiv = grid->vdiv;
        const float *vertices = grid->vertices;
        int *bounds = grid->bounds;
        float originalArea = 0; // This is the total area of the grid without mb/dof
        float expandedArea = 0; // This is the total area of the grid with mb/dof

        // For moving quad grids, sample the vertex raster positions across the
        // shutter once (each stratum's endpoints plus its midpoint). The samples
        // feed the per-quad and grid-level per-time-stratum bounds below, which
        // let the rasterizer skip (sample, quad) pairs whose times cannot match.
        const int numStrata = (grid->flags & RASTER_MOVING) ? rasterTimeStrata(fp) : 0;
        const int numTimeSamples = 2 * numStrata + 1;
        float *timePos = NULL;
        if (numStrata > 0) {
            grid->timeStrata = numStrata;
            grid->quadStratumBounds = new int[udiv * vdiv * numStrata * 4];
            timePos = new float[numTimeSamples * grid->numVertices * 2];

            const int t1offset = hiderFrameValue().numExtraSamples + 10;
            float *dst = timePos;
            for (int ti = 0; ti < numTimeSamples; ti++) {
                const float jt = (float)ti / (float)(2 * numStrata);

                if (fp.camera.hasRotation && (ti > 0)) {
                    // Arc positions — the same transform the rasterizer applies
                    matrix Mjt;
                    openrender::motion::cameraRotationAt(Mjt, fp.camera.relRotQ, jt);
                    const float tx = jt * fp.camera.relTrans[0];
                    const float ty = jt * fp.camera.relTrans[1];
                    const float tz = jt * fp.camera.relTrans[2];

                    const float *cv = grid->vertices;
                    for (int v = grid->numVertices; v > 0; v--, cv += numVertexSamples, dst += 2) {
                        float rz;
                        if (!rasterCameraMotionTransform(dst, dst + 1, &rz, cv, Mjt, tx, ty, tz, fp)) {
                            // Behind the eye plane: fall back to the raster-space chord
                            dst[0] = cv[COMP_X] * (1 - jt) + cv[t1offset + COMP_X] * jt;
                            dst[1] = cv[COMP_Y] * (1 - jt) + cv[t1offset + COMP_Y] * jt;
                        }
                    }
                }
                else {
                    // Raster-space chord (matches the rasterizer's interpolatev);
                    // ti == 0 degenerates to a copy of the t=0 positions
                    const float *cv = grid->vertices;
                    for (int v = grid->numVertices; v > 0; v--, cv += numVertexSamples, dst += 2) {
                        dst[0] = cv[COMP_X] * (1 - jt) + cv[t1offset + COMP_X] * jt;
                        dst[1] = cv[COMP_Y] * (1 - jt) + cv[t1offset + COMP_Y] * jt;
                    }
                }
            }
        }

        // Precompute arc-time rotation matrices for per-quad arc bounds expansion.
        // Reusing the same 3 sample times as the grid-level arc loop (t=0.25,0.5,0.75).
        matrix arcMjt[3];
        float arcTx[3], arcTy[3], arcTz[3];
        const bool doArcBounds = fp.camera.hasRotation && (grid->flags & RASTER_MOVING);
        if (doArcBounds) {
            static const float kArcTimes[] = {0.25f, 0.5f, 0.75f};
            for (int ti = 0; ti < 3; ti++) {
                openrender::motion::cameraRotationAt(arcMjt[ti], fp.camera.relRotQ, kArcTimes[ti]);
                arcTx[ti] = kArcTimes[ti] * fp.camera.relTrans[0];
                arcTy[ti] = kArcTimes[ti] * fp.camera.relTrans[1];
                arcTz[ti] = kArcTimes[ti] * fp.camera.relTrans[2];
            }
        }

        // Bound every quad
        for (j = 0; j < vdiv; j++) {
            for (i = 0; i < udiv; i++, bounds += 4) {
                float xbound[2];
                float ybound[2];
                reyes_lens::SampleExpansion quadCoc = {0, 0};                              // The focal blur expansion applied to this quad's bounds
                const float *cVertex = vertices + (j * (udiv + 1) + i) * numVertexSamples; // The top left vertex
                const float *P;

                // Compute the primitive bounds
                P = cVertex;
                xbound[1] = xbound[0] = P[COMP_X];
                ybound[1] = ybound[0] = P[COMP_Y];

                P += numVertexSamples;
                if (P[COMP_X] < xbound[0])
                    xbound[0] = P[COMP_X];
                else if (P[COMP_X] > xbound[1])
                    xbound[1] = P[COMP_X];
                if (P[COMP_Y] < ybound[0])
                    ybound[0] = P[COMP_Y];
                else if (P[COMP_Y] > ybound[1])
                    ybound[1] = P[COMP_Y];

                P += udiv * numVertexSamples;
                if (P[COMP_X] < xbound[0])
                    xbound[0] = P[COMP_X];
                else if (P[COMP_X] > xbound[1])
                    xbound[1] = P[COMP_X];
                if (P[COMP_Y] < ybound[0])
                    ybound[0] = P[COMP_Y];
                else if (P[COMP_Y] > ybound[1])
                    ybound[1] = P[COMP_Y];

                P += numVertexSamples;
                if (P[COMP_X] < xbound[0])
                    xbound[0] = P[COMP_X];
                else if (P[COMP_X] > xbound[1])
                    xbound[1] = P[COMP_X];
                if (P[COMP_Y] < ybound[0])
                    ybound[0] = P[COMP_Y];
                else if (P[COMP_Y] > ybound[1])
                    ybound[1] = P[COMP_Y];

                originalArea += (xbound[1] - xbound[0]) * (ybound[1] - ybound[0]);

                if (grid->flags & RASTER_MOVING) {
                    P = cVertex + hiderFrameValue().numExtraSamples + 10;
                    if (P[COMP_X] < xbound[0])
                        xbound[0] = P[COMP_X];
                    else if (P[COMP_X] > xbound[1])
                        xbound[1] = P[COMP_X];
                    if (P[COMP_Y] < ybound[0])
                        ybound[0] = P[COMP_Y];
                    else if (P[COMP_Y] > ybound[1])
                        ybound[1] = P[COMP_Y];

                    P += numVertexSamples;
                    if (P[COMP_X] < xbound[0])
                        xbound[0] = P[COMP_X];
                    else if (P[COMP_X] > xbound[1])
                        xbound[1] = P[COMP_X];
                    if (P[COMP_Y] < ybound[0])
                        ybound[0] = P[COMP_Y];
                    else if (P[COMP_Y] > ybound[1])
                        ybound[1] = P[COMP_Y];

                    P += udiv * numVertexSamples;
                    if (P[COMP_X] < xbound[0])
                        xbound[0] = P[COMP_X];
                    else if (P[COMP_X] > xbound[1])
                        xbound[1] = P[COMP_X];
                    if (P[COMP_Y] < ybound[0])
                        ybound[0] = P[COMP_Y];
                    else if (P[COMP_Y] > ybound[1])
                        ybound[1] = P[COMP_Y];

                    P += numVertexSamples;
                    if (P[COMP_X] < xbound[0])
                        xbound[0] = P[COMP_X];
                    else if (P[COMP_X] > xbound[1])
                        xbound[1] = P[COMP_X];
                    if (P[COMP_Y] < ybound[0])
                        ybound[0] = P[COMP_Y];
                    else if (P[COMP_Y] > ybound[1])
                        ybound[1] = P[COMP_Y];
                }

                if (fp.aperture != 0) {
                    // Expand the bound by the maximum focal blur amount: the largest magnitude of the four
                    // corners' circles of confusion (the scatter alone reads them signed)
                    const float c1 = absf(cVertex[9]);
                    const float c2 = absf(cVertex[9 + numVertexSamples]);
                    const float c3 = absf(cVertex[9 + numVertexSamples * (udiv + 1)]);
                    const float c4 = absf(cVertex[9 + numVertexSamples * (udiv + 2)]);
                    float mcoc = c1;
                    if (c2 > mcoc)
                        mcoc = c2;
                    if (c3 > mcoc)
                        mcoc = c3;
                    if (c4 > mcoc)
                        mcoc = c4;

                    quadCoc = reyes_lens::expansion(mcoc, fp.dSampledx, fp.dSampledy);

                    xbound[0] -= quadCoc.x;
                    xbound[1] += quadCoc.x;
                    ybound[0] -= quadCoc.y;
                    ybound[1] += quadCoc.y;
                }

                // Expand per-quad bounds to cover the full arc for camera rotation.
                // Sample the 4 quad vertices at t=0.25, 0.5, 0.75 and include those
                // projected positions in xbound/ybound. This makes bounds[0..3] arc-correct
                // so SLOW_RASTER can cull properly without a full-bucket fallback.
                if (doArcBounds) {
                    const float *qv[4] = {
                        cVertex,
                        cVertex + numVertexSamples,
                        cVertex + numVertexSamples * (udiv + 1),
                        cVertex + numVertexSamples * (udiv + 2)};
                    for (int ti = 0; ti < 3; ti++) {
                        for (int vi = 0; vi < 4; vi++) {
                            const float _z = qv[vi][COMP_Z];
                            if (_z <= C_EPSILON)
                                continue;
                            const float _sx = qv[vi][COMP_X] / fp.dSampledx + hiderFrameValue().pixelLeft;
                            const float _sy = qv[vi][COMP_Y] / fp.dSampledy + hiderFrameValue().pixelTop;
                            float _cp[3] = {_sx * _z * fp.invImagePlane,
                                            _sy * _z * fp.invImagePlane, _z};
                            float _rp[3];
                            mulmp(_rp, arcMjt[ti], _cp);
                            _rp[0] += arcTx[ti];
                            _rp[1] += arcTy[ti];
                            _rp[2] += arcTz[ti];
                            if (_rp[2] > C_EPSILON) {
                                const float rxjt = (fp.imagePlane * _rp[0] / _rp[2] - hiderFrameValue().pixelLeft) * fp.dSampledx;
                                const float ryjt = (fp.imagePlane * _rp[1] / _rp[2] - hiderFrameValue().pixelTop) * fp.dSampledy;
                                if (rxjt < xbound[0])
                                    xbound[0] = rxjt;
                                if (rxjt > xbound[1])
                                    xbound[1] = rxjt;
                                if (ryjt < ybound[0])
                                    ybound[0] = ryjt;
                                if (ryjt > ybound[1])
                                    ybound[1] = ryjt;
                            }
                        }
                    }
                }

                expandedArea += (xbound[1] - xbound[0]) * (ybound[1] - ybound[0]);

                bounds[0] = (int)floor(xbound[0]); // xmin
                bounds[1] = (int)floor(xbound[1]); // xmax
                bounds[2] = (int)floor(ybound[0]); // ymin
                bounds[3] = (int)floor(ybound[1]); // ymax

                // Per-time-stratum bounds: bound the quad over each shutter
                // sub-interval (endpoints + midpoint samples from timePos) so the
                // rasterizer only tests samples whose own time stratum can
                // intersect the quad
                if (timePos != NULL) {
                    const int v00 = j * (udiv + 1) + i;
                    const int vIdx[4] = {v00, v00 + 1, v00 + udiv + 1, v00 + udiv + 2};
                    int *qsb = grid->quadStratumBounds + (j * udiv + i) * numStrata * 4;

                    for (int k = 0; k < numStrata; k++, qsb += 4) {
                        float sxmin = C_INFINITY, sxmax = -C_INFINITY;
                        float symin = C_INFINITY, symax = -C_INFINITY;

                        for (int ti = 2 * k; ti <= 2 * k + 2; ti++) {
                            const float *tp = timePos + ti * grid->numVertices * 2;

                            for (int vi = 0; vi < 4; vi++) {
                                const float px = tp[vIdx[vi] * 2];
                                const float py = tp[vIdx[vi] * 2 + 1];
                                if (px < sxmin)
                                    sxmin = px;
                                if (px > sxmax)
                                    sxmax = px;
                                if (py < symin)
                                    symin = py;
                                if (py > symax)
                                    symax = py;
                            }
                        }

                        // +/- 2 samples of slack: the time jitter can spill a hair
                        // past the stratum edge, and the midpoint-sampled polyline
                        // slightly under-bounds the true arc
                        qsb[0] = (int)floor(sxmin - quadCoc.x) - 2;
                        qsb[1] = (int)floor(sxmax + quadCoc.x) + 2;
                        qsb[2] = (int)floor(symin - quadCoc.y) - 2;
                        qsb[3] = (int)floor(symax + quadCoc.y) + 2;
                    }
                }

                // An absent quad (coverage mask) gets an empty bound, which every
                // rasterizer's first trivial reject skips -- including the
                // motion-blurred path, which culls by the stratum bounds alone
                if (grid->coverage != NULL && !grid->coverage[j * udiv + i]) {
                    bounds[0] = INT_MAX;
                    bounds[1] = INT_MIN;
                    bounds[2] = INT_MAX;
                    bounds[3] = INT_MIN;
                    if (timePos != NULL) {
                        int *qsb = grid->quadStratumBounds + (j * udiv + i) * numStrata * 4;
                        for (int k = 0; k < numStrata; k++, qsb += 4) {
                            qsb[0] = INT_MAX;
                            qsb[1] = INT_MIN;
                            qsb[2] = INT_MAX;
                            qsb[3] = INT_MIN;
                        }
                    }
                }
            }
        }

        // Grid-level per-time-stratum bounds: the union over all vertices of the
        // sampled positions inside each stratum. The rasterizer checks these
        // before touching the grid's quads for a given sample.
        if (timePos != NULL) {
            reyes_lens::SampleExpansion gridCoc = {0, 0};
            if (fp.aperture != 0)
                gridCoc = reyes_lens::expansion(reyes_lens::maxAbsCoc(openrender::LensModel::fromFrame(fp), zmin, zmax), fp.dSampledx, fp.dSampledy);

            for (int k = 0; k < numStrata; k++) {
                float sxmin = C_INFINITY, sxmax = -C_INFINITY;
                float symin = C_INFINITY, symax = -C_INFINITY;

                // Samples 2k .. 2k+2 are contiguous in timePos
                const float *tp = timePos + 2 * k * grid->numVertices * 2;
                for (int n = 3 * grid->numVertices; n > 0; n--, tp += 2) {
                    if (tp[0] < sxmin)
                        sxmin = tp[0];
                    if (tp[0] > sxmax)
                        sxmax = tp[0];
                    if (tp[1] < symin)
                        symin = tp[1];
                    if (tp[1] > symax)
                        symax = tp[1];
                }

                grid->stratumBounds[k][0] = (int)floor(sxmin - gridCoc.x) - 2;
                grid->stratumBounds[k][1] = (int)floor(sxmax + gridCoc.x) + 2;
                grid->stratumBounds[k][2] = (int)floor(symin - gridCoc.y) - 2;
                grid->stratumBounds[k][3] = (int)floor(symax + gridCoc.y) + 2;
            }

            delete[] timePos;
        }

        // Check if we have xtreme mb/dof.
        // For camera rotation, arc-correct per-quad bounds (expanded above) allow
        // XTREME's bounds culling to work correctly. XTREME is preferred here because
        // it computes SLERP+qtoR once per pixel (outer loop), while SLOW_RASTER would
        // recompute it per (quad x pixel).
        if ((expandedArea / originalArea) > 10.0f) {
            grid->flags |= RASTER_XTREME;
        }
    }

    if (0 > xmin) {
        xmin = 0;
    }
    if (0 > ymin) {
        ymin = 0;
    }

    // Save the bound of the grid
    grid->xbound[0] = (int)floor(xmin);
    grid->xbound[1] = (int)floor(xmax);
    grid->ybound[0] = (int)floor(ymin);
    grid->ybound[1] = (int)floor(ymax);

    // disable gross opacity culling for objects which need hidden surfaces shaded
    // this is only OK because cObject->zmin is not used to update the max opaque depth
    if (grid->flags & RASTER_SHADE_HIDDEN)
        grid->zmin = -C_INFINITY;
    else
        grid->zmin = zmin;

    // Insert the object into the bucket its in
    insertObject(grid);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Method				:	insertObject
// Description			:	Insert an object into all hiders
// Return Value			:
// Comments				:	* Called from parse thread *
void CReyes::insertObject(CRasterObject *object) {

    // For every thread
    int sx = xbucket(object->xbound[0]);
    int sy = ybucket(object->ybound[0]);
    const int ex = xbucketNext(object->xbound[1]);
    const int ey = ybucketNext(object->ybound[1]);

    // Trivial reject check
    if ((sx >= hiderFrameValue().xBuckets) ||
        (sy >= hiderFrameValue().yBuckets) ||
        (ex < 0) ||
        (ey < 0)) {

        // Delete and return
        deleteObject(object);
        return;
    }

    // Guard
    if (0 > sx) {
        sx = 0;
    }
    if (0 > sy) {
        sy = 0;
    }

    int i;
    int refCount = 0;

    // A fake refcount to prevent other threads from deallocating this object
    object->refCount = hiderFrameValue().numThreads + 1;

    // Insert the the object into every thread
    for (i = 0; i < hiderFrameValue().numThreads; i++) {
        CReyes *hider = static_cast<CReyes *>(peers->members[i]);
        int bx = sx;
        int by = sy;
        int killObj = FALSE;
        CBucket *cBucket;

        // Secure the area
        osLock(hider->bucketMutex);

        // Determine the bucket
        if (by <= hider->context.currentYBucket) {
            by = hider->context.currentYBucket;
            if (ey < hider->context.currentYBucket) {
                // This must have been caused by dicing an
                // object which was previously occluded, resulting
                // in objects in previous buckets, so we will
                // cause a deletion
                killObj = TRUE;
            }
            if (bx < hider->context.currentXBucket) {
                bx = hider->context.currentXBucket;
                if (ey == hider->context.currentYBucket && ex < hider->context.currentXBucket) {
                    // This must have been caused by dicing an
                    // object which was previously occluded, resulting
                    // in objects in previous buckets, so we will
                    // cause a deletion
                    killObj = TRUE;
                }
            }
        }
        else {
            if (bx < 0)
                bx = 0;
        }

        // We must be in bounds
        if (!killObj && (bx < hiderFrameValue().xBuckets) && (by < hiderFrameValue().yBuckets)) {

            // Normally, this bucket must almost exist
            // But because there is a mutex release between the time we set the bucket to NULL
            // and increment the bucket index, buckets[currentYBucket][currentXBucket] may be NULL
            // ---We can actually eliminate this while loop pretty easily---
            int cx = bx, cy = by;
            while ((cBucket = hider->buckets[cy][cx]) == NULL) {
                cx++;
                if (cx == hiderFrameValue().xBuckets || cx > ex) {
                    // push down _only_
                    cx = sx;
                    if (cx < 0)
                        cx = 0;
                    cy++;
                    if (cy == hiderFrameValue().yBuckets || cy > ey) {
                        break;
                    }
                }
            }

            if (cBucket != NULL) {
                // Insert the object
                refCount++;

                __logObjectInsert(cObject, cx, cy, i, cBucket->queue != NULL);

                if (cBucket->queue == NULL) {
                    // The thread has not processed this bucket yet
                    object->next[i] = cBucket->objects;
                    cBucket->objects = object;
                }
                else {
                    // The thread is processing this bucket
                    cBucket->queue->insert(object);
                }
            }
        }

        // Release the mutex
        osUnlock(hider->bucketMutex);
    }

    // Check if we need to delete this object
    osLock(object->mutex);

    __recordObjectInsert(object, refCount);

    // Compute the reference count
    refCount = refCount + object->refCount - (hiderFrameValue().numThreads + 1);
    assert(refCount >= 0);
    assert(refCount <= hiderFrameValue().numThreads);

    // Did we kill the object ?
    if (refCount == 0) {
        object->refCount = 0; // restore a null reference count before deletion
        deleteObject(object);
    }
    else {
        object->refCount = refCount;
        osUnlock(object->mutex);
    }
}
