/**
 * Project: openRender
 *
 * File: cellMap.cpp
 *
 * Description:
 *   See cellMap.h. The layout's lookup is a binary tree over the unit square built from the leaves' ranges: every split is at the midpoint
 *   (min + max) * 0.5f of the node's range along an axis no leaf straddles, which is how CPatch's dyadic splitting produced the leaves.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "cellMap.h"

#include <cmath>

#include "patchLayout.h" // gridParam

///////////////////////////////////////////////////////////////////////
// Class				:	CCellLayout
// Method				:	finish
// Description			:	Build the lookup tree from the leaves
// Return Value			:	-
// Comments				:
void CCellLayout::finish() {
    nodes.clear();
    std::vector<int> all(leafList.size());
    for (size_t k = 0; k < all.size(); ++k) {
        all[k] = (int)k;
        leafList[k].index = (int)k;
    }
    root = all.empty() ? -1 : build(all, 0.0f, 1.0f, 0.0f, 1.0f);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellLayout
// Method				:	build
// Description			:	The node over the rectangle [umin, umax] x [vmin, vmax] that holds the given leaves
// Return Value			:	The node's index, -1 for a rectangle no leaf touches (a hole)
// Comments				:
int CCellLayout::build(const std::vector<int> &indices, float umin, float umax, float vmin, float vmax) {
    if (indices.empty())
        return -1;

    const int self = (int)nodes.size();
    nodes.emplace_back();

    if (indices.size() == 1) {
        const CCellLeaf &l = leafList[indices[0]];
        if (l.umin == umin && l.umax == umax && l.vmin == vmin && l.vmax == vmax) {
            nodes[self].leaf = indices[0];
            return self;
        }
    }

    // The midpoints, the same expression CPatch::splitToChildren uses
    const float um = (umin + umax) * 0.5f;
    const float vm = (vmin + vmax) * 0.5f;

    auto straddles = [&](int axis, float mid) {
        for (int k : indices) {
            const CCellLeaf &l = leafList[k];
            const float lo = axis == 0 ? l.umin : l.vmin;
            const float hi = axis == 0 ? l.umax : l.vmax;
            if (lo < mid && hi > mid)
                return true;
        }
        return false;
    };

    int axis = -1;
    float mid = 0;
    if (!straddles(0, um) && um > umin && um < umax) {
        axis = 0;
        mid = um;
    }
    else if (!straddles(1, vm) && vm > vmin && vm < vmax) {
        axis = 1;
        mid = vm;
    }

    if (axis < 0) {
        // Not a dyadic layout: keep the leaves of this rectangle in a list and scan it
        nodes[self].list = indices;
        return self;
    }

    std::vector<int> lowSet, highSet;
    for (int k : indices) {
        const CCellLeaf &l = leafList[k];
        const float lo = axis == 0 ? l.umin : l.vmin;
        (lo < mid ? lowSet : highSet).push_back(k);
    }
    int low, high;
    if (axis == 0) {
        low = build(lowSet, umin, mid, vmin, vmax);
        high = build(highSet, mid, umax, vmin, vmax);
    }
    else {
        low = build(lowSet, umin, umax, vmin, mid);
        high = build(highSet, umin, umax, mid, vmax);
    }
    nodes[self].axis = axis;
    nodes[self].mid = mid;
    nodes[self].low = low;
    nodes[self].high = high;
    return self;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellLayout
// Method				:	locate
// Description			:	The leaf, quad, local coordinates and weights of (u, v)
// Return Value			:	TRUE when (u, v) lies in a leaf
// Comments				:	Pure: reads the finished layout only
bool CCellLayout::locate(float u, float v, CCellHit &out) const {
    if (root < 0)
        return false;

    // A NaN is 0; the rest is clamped to [0, 1]
    if (!(u > 0.0f))
        u = 0.0f;
    else if (u > 1.0f)
        u = 1.0f;
    if (!(v > 0.0f))
        v = 0.0f;
    else if (v > 1.0f)
        v = 1.0f;

    // The descent: u < mid goes low, u >= mid goes high
    int node = root;
    int leaf = -1;
    while (node >= 0) {
        const SNode &n = nodes[node];
        if (n.axis >= 0) {
            node = ((n.axis == 0 ? u : v) < n.mid) ? n.low : n.high;
        }
        else if (!n.list.empty()) {
            for (int k : n.list) {
                const CCellLeaf &l = leafList[k];
                const bool inU = (u >= l.umin && u < l.umax) || (u == 1.0f && l.umax == 1.0f);
                const bool inV = (v >= l.vmin && v < l.vmax) || (v == 1.0f && l.vmax == 1.0f);
                if (inU && inV) {
                    leaf = k;
                    break;
                }
            }
            break;
        }
        else {
            leaf = n.leaf;
            break;
        }
    }
    if (leaf < 0)
        return false;

    const CCellLeaf &l = leafList[leaf];

    // The quad: the largest index whose vertex parameter is <= u (binary search over the grid's vertex parameters)
    int i = 0, hi = l.udiv - 1;
    while (i < hi) {
        const int m = (i + hi + 1) / 2;
        if (gridParam(l.umin, l.umax, l.udiv, m) <= u)
            i = m;
        else
            hi = m - 1;
    }
    int j = 0;
    hi = l.vdiv - 1;
    while (j < hi) {
        const int m = (j + hi + 1) / 2;
        if (gridParam(l.vmin, l.vmax, l.vdiv, m) <= v)
            j = m;
        else
            hi = m - 1;
    }

    const float u0 = gridParam(l.umin, l.umax, l.udiv, i), u1 = gridParam(l.umin, l.umax, l.udiv, i + 1);
    const float v0 = gridParam(l.vmin, l.vmax, l.vdiv, j), v1 = gridParam(l.vmin, l.vmax, l.vdiv, j + 1);
    float s = (u - u0) / (u1 - u0);
    float r = (v - v0) / (v1 - v0);
    s = s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
    r = r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);

    out.leaf = l.index;
    out.i = i;
    out.j = j;
    const int base = j * (l.udiv + 1) + i;
    out.corner[0] = base;
    out.corner[1] = base + 1;
    out.corner[2] = base + (l.udiv + 1);
    out.corner[3] = base + (l.udiv + 2);
    out.weight[0] = (1.0f - s) * (1.0f - r);
    out.weight[1] = s * (1.0f - r);
    out.weight[2] = (1.0f - s) * r;
    out.weight[3] = s * r;
    out.s = s;
    out.r = r;
    return true;
}
