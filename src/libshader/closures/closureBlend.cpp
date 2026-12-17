/**
 * Project: openRender
 *
 * File: closureBlend.cpp
 *
 * Description:
 *   closureTreeBlend (spec 042, FR-031, research R9): see closureBlend.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "closureBlend.h"

#include <stdint.h>
#include <string.h>

#include <cmath>

#include "closureRegistry.h"

namespace openrender::shading {

    namespace {

        constexpr int kMaxCorners = 8;

        // The corners that count: weight above zero (a corner of weight zero adds nothing and never decides a pick)
        struct Corners {
                int m;
                const float *w;
                int heaviest; // the corner of greatest weight, a tie: the lowest index
                int active;   // how many corners have a positive weight
                int firstActive;
        };

        Corners cornersOf(int m, const float *weights) {
            Corners c{m, weights, 0, 0, 0};
            float best = -1.0f;
            for (int k = 0; k < m; ++k) {
                if (weights[k] > best) {
                    best = weights[k];
                    c.heaviest = k;
                }
                if (weights[k] > 0.0f) {
                    if (c.active == 0)
                        c.firstActive = k;
                    ++c.active;
                }
            }
            return c;
        }

        // The same node structure at every corner: ids equal, a mul under a mul, an add over an add, a component with a descriptor; a null at one corner needs a null at all of them
        bool sameShape(int m, const OrClosureNode *const *nodes) {
            bool anyNull = false, allNull = true;
            for (int k = 0; k < m; ++k) {
                if (nodes[k] == nullptr)
                    anyNull = true;
                else
                    allNull = false;
            }
            if (allNull)
                return true;
            if (anyNull)
                return false;
            const int32_t id = nodes[0]->id;
            for (int k = 1; k < m; ++k)
                if (nodes[k]->id != id)
                    return false;
            if (id == OR_CLOSURE_MUL) {
                const OrClosureNode *child[kMaxCorners];
                for (int k = 0; k < m; ++k)
                    child[k] = ((const OrClosureMul *)nodes[k])->closure;
                return sameShape(m, child);
            }
            if (id == OR_CLOSURE_ADD) {
                const OrClosureNode *a[kMaxCorners], *b[kMaxCorners];
                for (int k = 0; k < m; ++k) {
                    a[k] = ((const OrClosureAdd *)nodes[k])->closureA;
                    b[k] = ((const OrClosureAdd *)nodes[k])->closureB;
                }
                return sameShape(m, a) && sameShape(m, b);
            }
            return closureBlendDescriptor(id) != nullptr;
        }

        // n floats blended: the single positive-weight corner or corners that all hold the same bits give those bits unchanged; otherwise the weighted sum in double, rounded once
        void blendFloats(const Corners &c, const float *const *src, int n, float *out) {
            bool same = true;
            for (int k = 0; k < c.m && same; ++k)
                same = memcmp(src[k], src[c.firstActive], sizeof(float) * (size_t)n) == 0 || c.w[k] <= 0.0f;
            if (c.active <= 1 || same) {
                memcpy(out, src[c.firstActive], sizeof(float) * (size_t)n);
                return;
            }
            for (int i = 0; i < n; ++i) {
                double sum = 0.0;
                for (int k = 0; k < c.m; ++k)
                    sum += (double)c.w[k] * (double)src[k][i];
                out[i] = (float)sum;
            }
        }

        void blendNormal(const Corners &c, const float *const *src, float *out) {
            float lerped[3];
            blendFloats(c, src, 3, lerped);
            bool same = true;
            for (int k = 0; k < c.m && same; ++k)
                same = memcmp(src[k], src[c.firstActive], 12) == 0 || c.w[k] <= 0.0f;
            if (c.active <= 1 || same) { // the bits of the corner, never renormalised again
                memcpy(out, lerped, 12);
                return;
            }
            const double len = std::sqrt((double)lerped[0] * lerped[0] + (double)lerped[1] * lerped[1] + (double)lerped[2] * lerped[2]);
            if (!(len > 1e-12) || !std::isfinite(len)) { // the normals cancel: the corner of greatest weight
                memcpy(out, src[c.heaviest], 12);
                return;
            }
            for (int i = 0; i < 3; ++i)
                out[i] = (float)((double)lerped[i] / len);
        }

        // The size of a node as the copy of closureTreeCopy sizes it
        size_t componentBytes(int32_t id) {
            const ClosureBlendDescriptor *d = closureBlendDescriptor(id);
            const size_t size = sizeof(OrClosureComponent) + (d != nullptr ? d->blockSize : 0);
            return (size + 15) & ~(size_t)15;
        }

        const OrClosureNode *blendNodes(const Corners &c, const OrClosureNode *const *nodes, CMemPage *&arena) {
            if (nodes[0] == nullptr)
                return nullptr;
            const int m = c.m;
            const int32_t id = nodes[0]->id;
            if (id == OR_CLOSURE_MUL) {
                OrClosureMul *out = (OrClosureMul *)ralloc((int)sizeof(OrClosureMul), arena);
                const float *src[kMaxCorners];
                const OrClosureNode *child[kMaxCorners];
                for (int k = 0; k < m; ++k) {
                    src[k] = ((const OrClosureMul *)nodes[k])->weight;
                    child[k] = ((const OrClosureMul *)nodes[k])->closure;
                }
                out->id = OR_CLOSURE_MUL;
                blendFloats(c, src, 3, out->weight);
                out->closure = blendNodes(c, child, arena);
                return (const OrClosureNode *)out;
            }
            if (id == OR_CLOSURE_ADD) {
                OrClosureAdd *out = (OrClosureAdd *)ralloc((int)sizeof(OrClosureAdd), arena);
                const OrClosureNode *a[kMaxCorners], *b[kMaxCorners];
                for (int k = 0; k < m; ++k) {
                    a[k] = ((const OrClosureAdd *)nodes[k])->closureA;
                    b[k] = ((const OrClosureAdd *)nodes[k])->closureB;
                }
                out->id = OR_CLOSURE_ADD;
                out->closureA = blendNodes(c, a, arena);
                out->closureB = blendNodes(c, b, arena);
                return (const OrClosureNode *)out;
            }
            const ClosureBlendDescriptor *d = closureBlendDescriptor(id);
            const size_t size = componentBytes(id);
            char *raw = (char *)ralloc((int)(size + 8), arena); // 16-aligned: ralloc is 8-aligned
            char *aligned = (char *)(((uintptr_t)raw + 15) & ~(uintptr_t)15);
            memcpy(aligned, nodes[c.heaviest], size); // every byte a field does not cover (padding) is the heaviest corner's
            OrClosureComponent *out = (OrClosureComponent *)aligned;
            const float *wsrc[kMaxCorners];
            for (int k = 0; k < m; ++k)
                wsrc[k] = ((const OrClosureComponent *)nodes[k])->w;
            blendFloats(c, wsrc, 3, out->w);
            char *block = (char *)(out + 1);
            for (int f = 0; f < d->numFields; ++f) {
                const ClosureBlendField &field = d->fields[f];
                const char *src[kMaxCorners];
                for (int k = 0; k < m; ++k)
                    src[k] = (const char *)((const OrClosureComponent *)nodes[k] + 1) + field.offset;
                if (field.kind == ClosureBlendKind::Pick) {
                    memcpy(block + field.offset, src[c.heaviest], field.size);
                    continue;
                }
                const float *fsrc[kMaxCorners];
                for (int k = 0; k < m; ++k)
                    fsrc[k] = (const float *)src[k];
                if (field.kind == ClosureBlendKind::Normal)
                    blendNormal(c, fsrc, (float *)(block + field.offset));
                else
                    blendFloats(c, fsrc, field.size / 4, (float *)(block + field.offset));
            }
            return (const OrClosureNode *)out;
        }

    } // namespace

    const OrClosureNode *closureTreeBlend(int m, const OrClosureNode *const *trees, const float *weights, float u, CMemPage *&arena) {
        if (m < 1 || m > kMaxCorners || trees == nullptr || weights == nullptr)
            return nullptr;
        if (sameShape(m, trees)) {
            const Corners c = cornersOf(m, weights);
            return blendNodes(c, trees, arena);
        }
        // the corner whose slot of the cumulative weights holds u; rounding in the sum leaves the last corner with whatever remains
        double total = 0.0;
        for (int k = 0; k < m; ++k)
            total += weights[k] > 0.0f ? (double)weights[k] : 0.0;
        const double target = (double)u * total;
        double cumulative = 0.0;
        int last = 0;
        for (int k = 0; k < m; ++k) {
            if (!(weights[k] > 0.0f))
                continue;
            last = k;
            cumulative += (double)weights[k];
            if (target < cumulative)
                return trees[k];
        }
        return trees[last];
    }

} // namespace openrender::shading
