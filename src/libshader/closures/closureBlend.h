/**
 * Project: openRender
 *
 * File: closureBlend.h
 *
 * Description:
 *   The corner rule of the direct integrator (spec 042, FR-031, research R9, contracts/visibility-samples.md section 6): one closure tree for a
 *   visibility sample from the trees of the 4 (or 8, with two time keys) corners of the grid quad it falls in. Same shape: a blended tree, each
 *   weight and parameter block blended by the component's descriptor. Otherwise the corner whose slot of the cumulative weights holds `u`, whole.
 *   A pure function of its arguments: the same bits on any thread. Internal to Shading (not installed).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CLOSUREBLEND_H
#define CLOSUREBLEND_H

#include "closureAbi.h"
#include "common/memory.h"

namespace openrender::shading {

    // `m` is 4 or 8; `weights` are non-negative and sum to 1 (the bilinear weights times 1 - f and f); `u` is in [0, 1) (get1D of kDirectCornerSite for the sample).
    // The result lives on `arena` (a blended tree) or is one of the corner trees (a chosen corner); nullptr when every corner is null or the chosen one is.
    const OrClosureNode *closureTreeBlend(int m, const OrClosureNode *const *trees, const float *weights, float u, CMemPage *&arena);

} // namespace openrender::shading

#endif
