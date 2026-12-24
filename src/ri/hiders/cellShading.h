/**
 * Project: openRender
 *
 * File: cellShading.h
 *
 * Description:
 *   Cell shading for the raytrace hider's camera hits (spec 054, contracts/cell-shading.md, data-model.md section 5; FR-001, FR-010 to FR-014,
 *   FR-063). A camera hit is shaded on the REYES grids ("cells") of the surface it hit and the colour, opacity and channels are interpolated
 *   bilinearly at the hit's parameters, instead of being shaded per hit. CCellDicer is the capture dicer: a surface's dice() runs against it once
 *   per frame and records the grids REYES would draw (no rasterization). CCellShader is the frame's cache: one per frame, shared by every raytrace
 *   thread; a grid is shaded once per frame (an entry turns Ready with a release store and readers acquire it).
 *   References no CRenderer symbol: the channel layout and every frame value come in from the caller.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CELLSHADING_H
#define CELLSHADING_H

#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "cellMap.h"
#include "dicer.h"
#include "frameShadingTime.h"
#include "treeField.h"

class CHider;
class CRay;
class CSurface;

///////////////////////////////////////////////////////////////////////
// Class				:	CCellDicer
// Description			:	The capture dicer: records the grids of a surface's dice() into a layout (contracts/cell-shading.md section 2)
// Comments				:	Lives on the stack of the thread that builds the layout. A piece the dicing creates and records is attach()ed: the layout's owner
//							detaches it. The surface being diced (`root`) belongs to the scene's hierarchy, which frees it, and is never attach()ed.
class CCellDicer : public IDicer {
    public:
        CCellDicer(CHider &hider, CCellLayout &layout, std::vector<CSurface *> &held, const CSurface *root);

        IRayContext &rayContext() override;
        void drawObject(CObject *object) override;
        void drawGrid(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, const CGridSnap *snap) override;
        void drawPoints(CSurface *points, int numPoints) override;
        void probe(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) override;
        int inFrustum(const float *bmin, const float *bmax) override;

    private:
        CHider &hider;
        CCellLayout &layout;
        std::vector<CSurface *> &held;
        const CSurface *root;
};

// The time strata of a frame that is not static for shading (frameShadingTime.h; research R4, data-model.md section 6): a grid is shaded at t_k = k / kCellTimeStrata, k = 0 to kCellTimeStrata
// (kCellTimeStrata + 1 shadings), and a hit at time t blends the two strata that bound it. A frame that is static for shading shades each grid once, at time 0.
constexpr int kCellTimeStrata = openrender::kFrameTimeStrata;

// GitHub #279: a camera hit's cell is shaded with rays traced from the corners of the hit's quad and the vertices within kMaskHalo of them (a shader that takes the derivative of a
// traced value reads its neighbours); an entry takes at most kMaxReshades larger masks before it shades the whole grid.
constexpr int kMaskHalo = 0;
constexpr int kMaxReshades = 4;

// A test seam (spec 054, Phase 3): called once per per-hit fallback shade call of a camera hit with the scale the fallback applies to the rays' differentials
// (1: none) and the number of hits shaded. Null in production; only tests install one.
typedef void (*CellFallbackScaleObserver)(float scale, int numHits);
void setCellFallbackScaleObserver(CellFallbackScaleObserver observer);

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Description			:	The frame's cell cache, shared by every raytrace thread
// Comments				:	Created before the render threads start; destroyed after they are joined (and before the surfaces)
class CCellShader {
    public:
        // One extra channel the primary bundle composites: the varying slot it is written to and its samples per vertex
        struct SChannel {
                int outType;
                int chanSamples;
        };

        CCellShader();
        ~CCellShader();

        // The channel layout (CPrimaryBundle's compositing and non-compositing channels), set once before any hit is shaded
        void setChannels(const std::vector<SChannel> &channels);

        // Shade `numHits` camera hits on `object` (contracts/cell-shading.md section 3): writes Ci, Oi and every channel at each hit's index
        // of `varying`. Hits the cells cannot serve are shaded per hit.
        void shadeHits(CHider &hider, CSurface *object, int numHits, CRay **rays, float **varying);

    private:
        // What one shading of a (leaf, time stratum) left (GitHub #279). `mask` flags the vertices whose rays were traced: a vertex outside it holds values nobody may read
        // (its rays were suppressed). `complete`: every vertex holds the values a shading of the whole grid gives (the mask is all ones, or nothing was suppressed). An
        // object is immutable once published and is never freed before the frame ends, so a reader keeps the pointer it was given.
        struct Shaded {
                std::vector<float> data;         // (udiv + 1) (vdiv + 1) vertices of stride floats: Ci, Oi, then the channels
                std::vector<unsigned char> mask; // one flag per vertex: 1 = its rays were traced
                bool complete = false;
        };

        struct Entry {
                std::mutex lock;
                std::atomic<const Shaded *> current{nullptr}; // the latest shading (release store, acquire load); null: not shaded yet
                std::vector<std::unique_ptr<Shaded>> generations; // every shading of the entry, in order (guarded by `lock`)
        };

        struct SurfaceCells {
                std::once_flag built;
                CCellLayout layout;
                bool dicable = false;
                std::atomic<bool> maskSensitive{false};      // GitHub #279: the surface's shader takes a derivative after a ray, so its grids are shaded whole
                int numTimes = 1;                            // 1 (a frame static for shading) or kCellTimeStrata + 1
                std::vector<std::unique_ptr<Entry>> entries; // leaf * numTimes + time index
                std::vector<CSurface *> held;                // the surfaces the capture attach()ed
                std::vector<std::unique_ptr<CTreeField>> fields; // per leaf, only in a frame whose integrator renders (spec 042): what a Bxdf's shading left at the leaf's vertices, one key per time index
        };

        SurfaceCells *cellsOf(CHider &hider, CSurface *object);
        // The shading of (leaf, timeIndex) that holds the values of `corners` (vertex indices of the leaf's grid): the entry's current shading if it does, else
        // a new one whose mask is the old mask plus those corners and their neighbourhood (GitHub #279). A vertex outside the mask traces no ray.
        const Shaded *ensure(CHider &hider, CSurface *object, SurfaceCells &cells, int leaf, int timeIndex, const std::vector<int> &corners);
        // Spec 042 (D20, T074): the camera hits whose leaf holds a Bxdf's trees at both of their keys are lit at the hit, through the integrator, over the cell's reconstructed
        // sample; returns the hits' staged colour and opacity (3 floats per entry of `direct`, in its order) after the atmosphere
        void renderDirectHits(CHider &hider, CSurface *object, SurfaceCells &cells, bool constant, const std::vector<int> &direct, const std::vector<CCellHit> &hits, const std::vector<int> &stratum,
                              const std::vector<float> &weight, CRay **rays, std::vector<float> &colour, std::vector<float> &opacity);

        static const int kShards = 64;
        struct Shard {
                std::mutex lock;
                std::unordered_map<const CSurface *, std::unique_ptr<SurfaceCells>> map;
        };
        Shard shards[kShards];

        std::vector<SChannel> channels;
        int stride = 6; // floats per vertex of an entry
};

#endif
