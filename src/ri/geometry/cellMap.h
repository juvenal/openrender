/**
 * Project: openRender
 *
 * File: cellMap.h
 *
 * Description:
 *   The cell layout and the hit-to-cell mapping (spec 054, contracts/cell-mapping.md; FR-011, FR-013, FR-014, FR-063). A layout is the list of
 *   the grids ("leaves") a surface's REYES dicing produces, in parameter space; locate() answers, for a (u, v) in the domain sample() reads,
 *   which leaf and quad hold it, the local coordinates and the four bilinear weights. It is Geometry's so that a consumer outside the hiders
 *   (spec 042's integrator) may use it. Includes no Hiders, Shading or renderer-core header.
 *
 *   Rules (contracts/cell-mapping.md): (u, v) is clamped to [0, 1] and a NaN is 0; at each split's midpoint (min + max) * 0.5f, the same
 *   expression CPatch::splitToChildren uses, u < mid goes low and u >= mid goes high (the same for v), so a tie goes to the upper/right leaf;
 *   inside the leaf, i is the largest index with gridParam(i) <= u (u = 1 stays in the last quad). locate() is pure: the same layout and
 *   (u, v) give the same answer on every thread, run and platform.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CELLMAP_H
#define CELLMAP_H

#include <vector>

class CSurface;

///////////////////////////////////////////////////////////////////////
// Class				:	CCellLeaf
// Description			:	One REYES grid: its parametric range and divisions
// Comments				:	The ranges are dyadic sub-ranges of [0,1]^2 that do not overlap; udiv, vdiv >= 1
struct CCellLeaf {
        float umin = 0, umax = 1, vmin = 0, vmax = 1;
        int udiv = 1, vdiv = 1;
        int index = 0; // the position in CCellLayout::leaves() (the cell cache's entry index)
        CSurface *surface = nullptr; // the surface piece whose dice() drew the grid (the cell shader shades the leaf with it, as REYES's grid does); null in a hand-built layout
};

///////////////////////////////////////////////////////////////////////
// Class				:	CCellHit
// Description			:	Where a (u, v) lies in a layout: the leaf, the quad, the local coordinates and the bilinear weights
// Comments				:	The corner indices are the leaf grid's vertices, row-major with udiv + 1 per row: (i, j), (i+1, j), (i, j+1), (i+1, j+1)
struct CCellHit {
        int leaf;
        int i, j;
        int corner[4];
        float weight[4]; // (1-s)(1-r), s(1-r), (1-s)r, s r
        float s, r;
}; // a plain aggregate (no initializers): locate() fills every member of a hit it returns, and leaves the others alone

// The coherence hint of a run of lookups (Q10, spec 054 Phase 7): the node and the quad of the previous hit. Owned by the caller, one per call or
// per thread (never shared): locate() tests the hinted node's rectangle and quad with the comparisons its descent and its binary searches make,
// so a hinted lookup answers exactly what an unhinted one answers, on a cell boundary too
struct CCellHint {
        int node = -1;
        int i = -1, j = -1;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CCellLayout
// Description			:	The leaves of one surface and the lookup over them
// Comments				:	add() and finish() are single-threaded (the build); after finish() the layout is read-only and any thread may call
//							locate() without a lock (the caller publishes it, for instance with std::call_once)
class CCellLayout {
    public:
        // Append one grid in recording order
        void add(const CCellLeaf &leaf) { leafList.push_back(leaf); }

        // Build the lookup from the leaves' ranges
        void finish();

        // Fill `out` and return true when (u, v) lies in a leaf; false (and `out` untouched) for a node REYES culled
        bool locate(float u, float v, CCellHit &out) const;

        // The same answer, starting from the previous lookup's node and quad when (u, v) still lies in them; updates the hint
        bool locate(float u, float v, CCellHit &out, CCellHint &hint) const;

        const std::vector<CCellLeaf> &leaves() const { return leafList; }

    private:
        // A node of the dyadic lookup tree: a leaf, a hole, or a midpoint split along u (axis 0) or v (axis 1). A node whose leaves the midpoints
        // cannot separate (a layout CPatch never produces) keeps its leaf indices in `list` and is scanned
        struct SNode {
                int axis = -1; // 0: split in u, 1: split in v, -1: not a split
                float mid = 0; // the split's midpoint
                int low = -1;  // child index (axis >= 0)
                int high = -1; // child index (axis >= 0)
                int leaf = -1; // the leaf (axis < 0 and list empty); -1 a hole
                float u0 = 0, u1 = 1, v0 = 0, v1 = 1; // the node's rectangle: the descent reaches it for u0 <= u < u1 (u1 = 1 includes 1), the same in v
                std::vector<int> list;
        };

        int build(const std::vector<int> &indices, float umin, float umax, float vmin, float vmax);

        std::vector<CCellLeaf> leafList;
        std::vector<SNode> nodes;
        int root = -1;
};

#endif
