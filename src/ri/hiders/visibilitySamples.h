/**
 * Project: openRender
 *
 * File: visibilitySamples.h
 *
 * Description:
 *   A visibility sample rebuilt from a cell's tree field (spec 042, contracts/visibility-samples.md sections 3 and 5; D20: lighting per visibility sample). A hit at a
 *   cell's local coordinates and a shutter time is the bilinear blend of the cell's four corners at the two time keys that bound it: P, Ng (renormalised), I, Os (the
 *   folded opacity) and the holdout by their weights; the closure tree by the corner rule (closureTreeBlend over the four corners, or the eight when two keys blend, with a
 *   draw of kDirectCornerSite for u: corners of one shape blend their parameters, otherwise the hit takes one corner's whole tree). Pure functions of their arguments: the same bits at any thread count.
 *   CHider code shared by the raytrace cells (Phase 3) and the rasterizers' deferred shading (Phase 5). No renderer-core symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef VISIBILITYSAMPLES_H
#define VISIBILITYSAMPLES_H

#include <vector>

#include "common/memory.h"
#include "common/sampling.h"
#include "libshader/closures/closureAbi.h"
#include "treeField.h"

class CShadingContext;
class CObject;

// One deferred visibility sample of a bucket, as a rasterizer hands it to CHider::resolveVisibilitySamples (spec 042, D20, contracts/visibility-samples.md): the material it is lit
// from (a tree field and four corners of it with their weights, at a shutter fraction), the sample's key (a layer behind the first has its own), and where the result goes. The
// resolve knows nothing of fragments or z-buffer positions: both rasterizers fill the same item.
struct SResolveItem {
        const CTreeField *field;
        CObject *object;     // the shaded object (its attributes' atmosphere, its stable identity)
        const void *group;   // the items of one group are lit together, in the order of the first appearance of their group (a grid)
        int corner[4];       // the field's vertices the sample blends
        float weight[4];     // their bilinear weights
        float t;             // the sample's shutter fraction (0 where the grid is not shaded over the shutter)
        openrender::sampling::SampleKey key;
        float *colour;       // 3 floats, written with the lit colour (premultiplied radiance)
        float *opacity;      // 3 floats, overwritten only when an atmosphere shader ran over the sample
        float *extra;        // the sample's extra floats (the Ci-fed channel slots get the colour), null with none
};

struct SVisibilitySample {
        float P[3], Ng[3], I[3], Os[3];
        float holdout;
        const OrClosureNode *tree; // null: no material (every corner was empty)
};

// The two keys a shutter fraction t in [0, 1] falls between: key = min(floor(16 t), 15) and the weight f of key + 1 (the strata of a frame that is not static for shading)
void strataFor(float time, int &key, float &f);

// The blend at the cell corners `corner` (indices of the field's vertices) with the bilinear weights `weight` (they sum to 1). A field with one key ignores `key` and `f`; a field
// with two or 17 keys blends keys `key` and `key + 1` (clamped to the last pair) with weight f for the second. `u` in [0, 1) picks the corner of the tree. A blended tree is
// allocated on `arena`.
void reconstructSample(const CTreeField &field, const int corner[4], const float weight[4], int key, float f, float u, CMemPage *&arena, SVisibilitySample &out);

// The corner draw of a visibility sample (FR-031, research R11): u of reconstructSample, one number of the kDirectCornerSite sub-stream of the sample's key at the call's ray level,
// a pure function of the key (the same bits at any thread count). The same sub-stream the services' draw() reads, so the estimator and the hider agree on one convention.
float cornerDraw(CShadingContext &context, const openrender::sampling::SampleKey &key, uint32_t index);

// The presence a tree folds into the opacity (D16: the weight of its `transparent` component): closureTreePresence(), except that a tree with no `transparent` component at all
// (a plain diffuse or plastic Bxdf) is fully present, 1, not 0. The one reading of the accessor, shared by the capture and by the frame consumer (research R2).
float directPresence(const OrClosureNode *tree);

#endif
