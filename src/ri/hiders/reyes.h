/**
 * Project: openRender
 *
 * File: reyes.h
 *
 * Description:
 *   This file defines the interface for reyes.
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
//  File				:	reyes.h
//  Classes				:	CReyes
//  Description			:	The rasterizer class
//
////////////////////////////////////////////////////////////////////////
#ifndef REYES_H
#define REYES_H

#include <atomic>
#include <vector>

#include "common/sampling.h"
#include "deferredReport.h"

#include "common/global.h"
#include "dicer.h"
#include "hider.h"
#include "hiderFrameValue.h"
#include "hiderPeers.h"
#include "object.h"
#include "rasterFlags.h"
#include "state/frameParams.h"
#include "renderer.h"
#include "ri_config.h"
#include "shading.h"

struct CGridSnap;
class CTreeField;

const unsigned int RASTER_DRAW_FRONT = 1 << 10;     // Draw the front of the primitive
const unsigned int RASTER_DRAW_BACK = 1 << 11;      // Draw the back of the primitive
const unsigned int RASTER_SHADE_HIDDEN = 1 << 12;   // Shade the primitive even if occluded
const unsigned int RASTER_SHADE_BACKFACE = 1 << 13; // Shade the primitive even if backfacing

// Sample times are stratified by sub-pixel index (see CStochastic::rasterBegin),
// so every sample's time falls in exactly one of pixelXsamples*pixelYsamples
// shutter sub-intervals. Moving grids carry raster bounds per time stratum,
// letting the stochastic rasterizer reject a (sample, quad) pair whose times
// can never match instead of testing every sample in the full-shutter sweep.
// The stratum count is capped to bound the per-quad memory; when the cap is
// hit, adjacent sample-time strata share a (slightly wider) bound.
const int RASTER_MAX_TIME_STRATA = 16;

inline int rasterTimeStrata(const openrender::FrameParams &fp) {
    const int n = fp.sampling.nx * fp.sampling.ny;
    return (n < RASTER_MAX_TIME_STRATA) ? n : RASTER_MAX_TIME_STRATA;
}

// Transform a t=0 raster-space vertex (sample coordinates) to its raster
// position at shutter time jt under the relative camera motion (Mjt/t* from
// slerp(identity, camera.relRotQ, jt) and jt*camera.relTrans, the frame's values).
// Shared by bound computation (CReyes::insertGrid) and the stochastic
// rasterizer (stochasticQuad.h). Returns FALSE when the transformed point
// lands at/behind the eye plane, in which case the outputs are not written.
inline int rasterCameraMotionTransform(float *xOut, float *yOut, float *zOut, const float *vIn, const float *Mjt, const float tx, const float ty, const float tz, const openrender::FrameParams &fp) {
    const float z = vIn[COMP_Z];
    const float sx = vIn[COMP_X] / fp.dSampledx + hiderFrameValue().pixelLeft;
    const float sy = vIn[COMP_Y] / fp.dSampledy + hiderFrameValue().pixelTop;
    const float cp[3] = {sx * z * fp.invImagePlane, sy * z * fp.invImagePlane, z};
    float rp[3];
    mulmp(rp, Mjt, cp);
    rp[0] += tx;
    rp[1] += ty;
    rp[2] += tz;
    if (rp[2] <= C_EPSILON) {
        return FALSE;
    }
    *xOut = (fp.imagePlane * rp[0] / rp[2] - hiderFrameValue().pixelLeft) * fp.dSampledx;
    *yOut = (fp.imagePlane * rp[1] / rp[2] - hiderFrameValue().pixelTop) * fp.dSampledy;
    *zOut = rp[2];
    return TRUE;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CReyes
// Description			:	This class is implementes a REYES like scan
//							line renderer
// Comments				:
class CReyes : public CHider, public IDicer {
    protected:
        ///////////////////////////////////////////////////////////////////////
        // Class				:	CRasterPatch
        // Description			:	Holds an object associated with a bucket
        // Comments				:	The same instance of this class may be associated with multiple buckets in multiple threads
        class CRasterObject {
            public:
                CObject *object;      // The object
                CRasterObject **next; // The next object (one for each thread)
                int refCount;         // The number of threads working on this object
                int diced;            // TRUE if this object has already been diced
                int grid;             // TRUE if this is a grid
                int cached;           // TRUE if this is a cached object

                int xbound[2], ybound[2]; // The bound of the object on the screen, in samples
                float zmin;               // The minimum z coordinate of the object (used for occlusion culling)
                TMutex mutex;             // To secure the object
        };

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CRasterGrid
        // Description			:	This class encapsulates a shading grid
        //							line renderer
        // Comments				:
        class CRasterGrid : public CRasterObject {
            public:
                float *vertices;                              // Array of vertices
                bool hasStrata;                               // The vertices carry the inner time strata (spec 054, Phase 5): 15 more Ci, Oi and extra-sample slots per vertex
                int *bounds;                                  // The bound of the primitive (4 numbers per primitive)
                int *quadStratumBounds;                       // Per-quad bounds per time stratum (4*timeStrata numbers per quad; NULL unless a moving quad grid)
                int stratumBounds[RASTER_MAX_TIME_STRATA][4]; // Grid-level bounds per time stratum (moving quad grids only)
                int timeStrata;                               // Number of time strata in the stratum bounds (0 when absent)
                unsigned char *coverage;                      // Per-quad: 0 = absent (the object's region rejects it); NULL = all present
                int numSnaps;                                 // Boundary vertices drawn on a neighbour's boundary (GitHub #51)
                int *snapIndex;                               // Their vertex indices
                int *snapTermStart;                           // First term of each (numSnaps + 1 entries)
                float *snapTerms;                             // (u, v, weight) terms: each position is a weighted sum of surface points
                float *snapP;                                 // The positions in sample space, at shutter open then close
                float *sizes;                                 // The size of the primitive (only makes sense for points)
                CTreeField *treeField;                        // Spec 042 (D20): the trees a Bxdf's shading left at the vertices (NULL: the grid is a Surface's or the frame is classic); freed with the grid
                EShadingDim dim;                              // Dimensionality (0,1 or 2)
                float umin, umax, vmin, vmax;                 // The parametric range
                int udiv, vdiv;                               // The number of division
                int numVertices;                              // The number of vertices
                // The primitive flags. A grid is drawn by every bucket it overlaps, on different threads: the thread
                // that shades it clears RASTER_UNSHADED with a release (shadeGrid) and the others read the flags
                // unlocked, with an acquire, to pick their draw function, so they see the shaded vertex data (GitHub #127)
                std::atomic<int> flags;

                // Publish the result of shading (GitHub #112): the bits shading decided (RASTER_TRANSPARENT, RASTER_MATTE, RASTER_LOD)
                // arrive with the clear of RASTER_UNSHADED and its companions in ONE release store. The draw switch
                // (stochasticPrimitives.h) has no function for RASTER_UNSHADED together with any of those bits, so a reader that loaded
                // an intermediate value would draw nothing. The flags are only written like this by the thread holding the grid's mutex.
                void publishShaded(int shadedBits) {
                    int old = flags.load(std::memory_order_relaxed);
                    int desired;
                    do {
                        desired = (old & ~(int)(RASTER_UNSHADED | RASTER_SHADE_HIDDEN | RASTER_SHADE_BACKFACE | RASTER_UNDERCULL)) | shadedBits;
                    } while (!flags.compare_exchange_weak(old, desired, std::memory_order_release, std::memory_order_relaxed));
                }
        };

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CPqueue
        // Description			:	Priority queue specifically written for CRasterObject
        // Comments				:	I could have used the template in containers.h, but this one allows me to defer objects directly
        class CPqueue {
            public:
                CPqueue(int ss = 100) {
                    stepSize = ss;
                    maxItems = stepSize;
                    numItems = 1;
                    allItems = new CRasterObject *[maxItems];
                }

                ~CPqueue() {
                    delete[] allItems;
                }

                void insert(CRasterObject *cObject) {
                    int i, j;

                    // Expand the buffer
                    if (numItems >= maxItems) {
                        CRasterObject **newItems;
                        maxItems += stepSize;
                        newItems = new CRasterObject *[maxItems + 1];
                        memcpy(newItems, allItems, numItems * sizeof(CRasterObject *));
                        delete[] allItems;
                        allItems = newItems;
                        stepSize *= 2;
                    }

                    // Insert the item
                    i = numItems++;
                    j = i >> 1;
                    while ((i > 1) && (cObject->zmin < allItems[j]->zmin)) {
                        allItems[i] = allItems[j];
                        i = j;
                        j = i >> 1;
                    }

                    allItems[i] = cObject;
                }

                CRasterObject *get(TMutex &mutex) {
                    int i = 1, j;
                    CRasterObject *lItem, *cItem;

                    osLock(mutex);

                    if (numItems <= 1) {
                        cItem = NULL;
                    }
                    else {
                        cItem = allItems[1];

                        numItems--;
                        lItem = allItems[numItems];

                        while (i <= numItems / 2) {
                            j = 2 * i;
                            if (j >= numItems)
                                break;

                            if ((j < (numItems - 1)) && (allItems[j]->zmin > allItems[j + 1]->zmin))
                                j++;

                            if (allItems[j]->zmin > lItem->zmin)
                                break;

                            allItems[i] = allItems[j];
                            i = j;
                        }
                        allItems[i] = lItem;
                    }

                    if (cItem != NULL)
                        osUnlock(mutex);

                    return cItem;
                }

                CRasterObject **allItems;         // Array of the heap
                int numItems, maxItems, stepSize; // Misc junk
        };

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CBucket
        // Description			:	Holds a bucket
        // Comments				:
        class CBucket {
            public:
                CBucket();
                ~CBucket();

                CRasterObject *objects; // The list of objects waiting to be rendered
                CPqueue *queue;         // If this is not null, we're currently rendering this bucket
        };

    public:
        CReyes(int thread, const CHiderPeers &peers);
        ~CReyes();

        // This function is called to to render
        void renderingLoop() override;
        bool rasterizes() const override { return true; }

        // Spec 054, Phase 5: sizes the vertex records for the frame's time strata (called once per frame, before the render threads start)
        void prepareToRender() override;

        // The following functions must be overriden by the child rasterizer
        virtual void rasterBegin(int, int, int, int, int) = 0;
        virtual void rasterDrawPrimitives(CRasterGrid *) = 0;
        virtual void rasterEnd(float *, int) = 0;

        // IDicer (geometry/dicer.h, spec 031): what a surface's dice() asks of this hider, the way to insert an object into the scene
        IRayContext &rayContext() override { return *this; }
        void drawObject(CObject *) override;                                                       // Draw an object
        void drawGrid(CSurface *, int, int, float, float, float, float, const CGridSnap *) override; // Draw a grid (the snap may be NULL)
        void drawPoints(CSurface *, int) override;                                                 // Draw points (RiPoints)
        void probe(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) override { shadeSurface(surface, u, v, dim, up, 3, libshader::BatchOrigin::Displacement); }
        int inFrustum(const float *bmin, const float *bmax) override; // Defined in reyes.cpp, where the DB-011 line for it is

        // Some stats
        int numGridsRendered;
        int numQuadsRendered;
        int numGridsShaded;
        int numGridsCreated;
        int numVerticesCreated;

    protected:
        float maxDepth; // The maximum opaque depth in the current bucket

        // Spec 042 (D20, contracts/visibility-samples.md): lighting per visibility sample by deferral at the bucket's end. In a direct frame the rasterizers write, for every drawn
        // sample, a material reference (CDeferredRef: the grid, the quad's v0 vertex, the interpolation weights and the sample's time) instead of a lit colour; rasterEnd resolves
        // them (CHider::resolveVisibilitySamples) before compositing. A direct frame is a frame whose integrator renders, outside a deep shadow render.
        struct CDeferredRef {
                CRasterGrid *grid;
                int vertex;     // the index of the quad's v0 vertex (a point's index for a point grid)
                float cu, cv;   // the interpolation weights of the quad (the flatUV() values: 0 under ShadingInterpolation "constant")
                float t;        // the sample's shutter fraction (the pixel's jt before strataSetup(); 0 on the z-buffer)
        };
        // Spec 042 (D20): the bucket-local state of the deferred lighting, allocated only in a direct frame. The references of the bucket come from a pool of fixed blocks that the
        // rasterizer's begin rewinds; the sample key of every sample position of the bucket is kept for the resolve (the same cameraSample() call that sets a stochastic jitter returns it)
        bool directBucket = false;                               // this bucket writes material references (a direct frame)
        std::vector<CDeferredRef *> deferredBlocks;              // blocks of kDeferredBlock references, kept for the hider's life
        size_t deferredUsed = 0;                                 // references handed out in this bucket
        std::vector<openrender::sampling::SampleKey> sampleKeys; // the rasterizer's total width x total height, row-major (direct frames only)
        static constexpr size_t kDeferredBlock = 4096;
        CDeferredRef *newDeferredRef(CRasterGrid *grid, int vertex, float cu, float cv, float t) {
            const size_t block = deferredUsed / kDeferredBlock;
            if (block == deferredBlocks.size())
                deferredBlocks.push_back(new CDeferredRef[kDeferredBlock]);
            CDeferredRef *ref = deferredBlocks[block] + deferredUsed % kDeferredBlock;
            deferredUsed++;
            ref->grid = grid;
            ref->vertex = vertex;
            ref->cu = cu;
            ref->cv = cv;
            ref->t = t;
            return ref;
        }
        // The grids the current bucket drew that hold deferred references, each held by one extra reference until the bucket's resolve has run (research R3.4)
        std::vector<CRasterObject *> pinnedGrids;
        void pinGrid(CRasterGrid *grid);
        void releasePinnedGrids();
        // The bucket's report for the test seam (deferredReport.h): reset before rasterBegin, filled by rasterEnd, completed and handed to the observer after the pins are released
        SDeferredReport deferredReport;
        // The end of the shading of a grid with a tree field: drops a field no Bxdf batch wrote, takes the matte path for a grid every vertex of which is a full holdout, marks the
        // others as lit at the bucket's end. Returns the flag bits to publish with the shading.
        int settleTreeField(CRasterGrid *grid, int numVertices);

        static int extraPrimitiveFlags; // These are the extra primitive flags
        static int numVertexSamples;    // The number of samples per pixel
        static bool strataFrame;        // The frame shades its grids at the 17 time strata (Phase 5): the vertex records hold the 15 inner ones

        // TRUE for the rasterizers that shade over the shutter (reyes, stochastic); zbuffer keeps shading at time 0 in every frame (RQ5)
        virtual bool shadesOverShutter() const { return true; }

        void shadeGrid(CRasterGrid *, int); // Called by the child to force the shading of a grid

        virtual int probeArea(int * /*xbound*/, int * /*ybound*/, int /*bw*/, int /*bh*/, int /*bl*/, int /*bt*/, float /*zmin*/) {
            return TRUE;
        }

    private:
        void snapGrid(CRasterGrid *, int);              // Evaluate the points a grid's snapped vertices are drawn at
        static void applySnaps(const CRasterGrid *, float *, int); // Draw a grid's snapped vertices there
        void copyPoints(int, float **, float *, int);  // Data movement (copy P only)
        void copySamples(int, float **, float *, int); // Data movement (copy the color + opacity + extra samples)
        void copySamplesTo(int, float **, float *, int, int, int); // The same to a vertex record's offsets of Ci, Oi and the extra samples
        int shadeStrata(CRasterGrid *grid);            // Shade a strata grid at the 15 inner strata and the last one

        void insertObject(CRasterObject *object); // Add an object into the system
        void insertGrid(CRasterGrid *, int);      // Insert a grid into the correct bucket

        CRasterObject *newObject(CObject *);             // Create a new object
        CRasterGrid *newGrid(CSurface *, int, int, int); // Create a new grid
        void deleteObject(CRasterObject *);              // Delete an object (the object can also be a grid)

        void render(); // Render the current bucket
        void skip();   // Skip the current bucket

        CBucket ***buckets; // All buckets
        const CHiderPeers *peers; // The frame's per-thread hiders (the sibling loop of insertObject); the frame transport slot owns them
        TMutex bucketMutex; // Controls the accesses to the buckets

        int bucketPixelLeft;   // Left of the current bucket in pixels
        int bucketPixelTop;    // Top of the current bucket in pixels
        int bucketPixelWidth;  // Width of the current bucket in pixels
        int bucketPixelHeight; // Height of the current bucket in pixels
        int tbucketLeft;       // Left of the current bucket in samples
        int tbucketTop;        // Right of the current bucket in samples
        int tbucketRight;
        int tbucketBottom;

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CReyes
        // Method				:	distance2samples
        // Description			:	Project distances into the sample space
        // Return Value			:
        // Comments				:	(inline for speed)
        inline void distance2samples(int n, float *dist, float *P) {
            const openrender::FrameParams &fp = openrender::frameParams();
            if (fp.projection == OPTIONS_PROJECTION_PERSPECTIVE) {
                for (; n > 0; n--, P += 3, dist++) {
                    *dist = fp.dSampledx * fp.imagePlane * dist[0] / P[COMP_Z];
                }
            }
            else {
                for (; n > 0; n--, P += 3, dist++) {
                    *dist = fp.dSampledx * dist[0];
                }
            }
        }

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CReyes
        // Method				:	camera2samples
        // Description			:	Project from camera space into the sample space
        // Return Value			:
        // Comments				:	(inline for speed)
        inline void camera2samples(int n, float *P) {
            const openrender::FrameParams &fp = openrender::frameParams();
            if (fp.projection == OPTIONS_PROJECTION_PERSPECTIVE) {
                for (; n > 0; n--, P += 3) {
                    P[COMP_X] = (fp.imagePlane * P[COMP_X] / P[COMP_Z] - hiderFrameValue().pixelLeft) * fp.dSampledx;
                    P[COMP_Y] = (fp.imagePlane * P[COMP_Y] / P[COMP_Z] - hiderFrameValue().pixelTop) * fp.dSampledy;
                }
            }
            else {
                for (; n > 0; n--, P += 3) {
                    P[COMP_X] = (P[COMP_X] - hiderFrameValue().pixelLeft) * fp.dSampledx;
                    P[COMP_Y] = (P[COMP_Y] - hiderFrameValue().pixelTop) * fp.dSampledy;
                }
            }
        }

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CReyes
        // Method				:	camera2samples
        // Description			:	Project from camera space into the sample space
        // Return Value			:
        // Comments				:	(inline for speed)
        inline void camera2samples(float *P) {
            const openrender::FrameParams &fp = openrender::frameParams();
            if (fp.projection == OPTIONS_PROJECTION_PERSPECTIVE) {
                P[COMP_X] = fp.imagePlane * P[COMP_X] / P[COMP_Z];
                P[COMP_Y] = fp.imagePlane * P[COMP_Y] / P[COMP_Z];
            }

            P[COMP_X] = (P[COMP_X] - hiderFrameValue().pixelLeft) * fp.dSampledx;
            P[COMP_Y] = (P[COMP_Y] - hiderFrameValue().pixelTop) * fp.dSampledy;
        }
};

#endif
