/**
 * Project: openRender
 *
 * File: visibilitySamples.cpp
 *
 * Description:
 *   See visibilitySamples.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "visibilitySamples.h"

#include <algorithm>
#include <cmath>

#include "libshader/closures/closureBlend.h"
#include "libshader/closures/closureTree.h"
#include "libshader/shading/shading.h"

void strataFor(float time, int &key, float &f) {
    const float x = std::min(std::max(time, 0.0f), 1.0f) * 16.0f;
    key = std::min((int)std::floor(x), 15);
    f = std::min(std::max(x - (float)key, 0.0f), 1.0f);
}

namespace {

    // sum_c w_c * a_c at one key
    void blend3(const float *a0, const float *a1, const float *a2, const float *a3, const float w[4], float out[3]) {
        for (int k = 0; k < 3; ++k)
            out[k] = w[0] * a0[k] + w[1] * a1[k] + w[2] * a2[k] + w[3] * a3[k];
    }

} // namespace

void reconstructSample(const CTreeField &field, const int corner[4], const float weight[4], int key, float f, float u, CMemPage *&arena, SVisibilitySample &out) {
    const int numKeys = field.numKeys();
    int k0 = 0, k1 = 0;
    float t = 0.0f;
    if (numKeys > 1) {
        k0 = std::min(std::max(key, 0), numKeys - 2);
        k1 = k0 + 1;
        t = std::min(std::max(f, 0.0f), 1.0f);
    }

    // the spatial blend at one key, then the lerp over time (x_k (1 - f) + x_(k+1) f: the shape the cells' own colours use)
    float P[2][3], Ng[2][3], I[2][3], Oi[2][3], holdout[2];
    const int ks[2] = {k0, k1};
    const int passes = numKeys > 1 ? 2 : 1;
    for (int s = 0; s < passes; ++s) {
        const int kk = ks[s];
        blend3(field.P(kk, corner[0]), field.P(kk, corner[1]), field.P(kk, corner[2]), field.P(kk, corner[3]), weight, P[s]);
        blend3(field.Ng(kk, corner[0]), field.Ng(kk, corner[1]), field.Ng(kk, corner[2]), field.Ng(kk, corner[3]), weight, Ng[s]);
        blend3(field.I(kk, corner[0]), field.I(kk, corner[1]), field.I(kk, corner[2]), field.I(kk, corner[3]), weight, I[s]);
        blend3(field.Oi(kk, corner[0]), field.Oi(kk, corner[1]), field.Oi(kk, corner[2]), field.Oi(kk, corner[3]), weight, Oi[s]);
        holdout[s] = weight[0] * field.holdout(kk, corner[0]) + weight[1] * field.holdout(kk, corner[1]) + weight[2] * field.holdout(kk, corner[2]) +
                     weight[3] * field.holdout(kk, corner[3]);
    }
    for (int k = 0; k < 3; ++k) {
        out.P[k] = passes == 2 ? P[0][k] * (1.0f - t) + P[1][k] * t : P[0][k];
        out.Ng[k] = passes == 2 ? Ng[0][k] * (1.0f - t) + Ng[1][k] * t : Ng[0][k];
        out.I[k] = passes == 2 ? I[0][k] * (1.0f - t) + I[1][k] * t : I[0][k];
        out.Os[k] = passes == 2 ? Oi[0][k] * (1.0f - t) + Oi[1][k] * t : Oi[0][k];
    }
    out.holdout = passes == 2 ? holdout[0] * (1.0f - t) + holdout[1] * t : holdout[0];

    const float length = std::sqrt(out.Ng[0] * out.Ng[0] + out.Ng[1] * out.Ng[1] + out.Ng[2] * out.Ng[2]);
    if (length > 0.0f)
        for (int k = 0; k < 3; ++k)
            out.Ng[k] /= length;

    // the tree: the corner rule over the four corners (one key) or the eight (two keys): the weights times (1 - f) and f
    const OrClosureNode *trees[8];
    float w[8];
    for (int c = 0; c < 4; ++c) {
        trees[c] = field.tree(k0, corner[c]);
        w[c] = passes == 2 ? weight[c] * (1.0f - t) : weight[c];
        if (passes == 2) {
            trees[4 + c] = field.tree(k1, corner[c]);
            w[4 + c] = weight[c] * t;
        }
    }
    out.tree = openrender::shading::closureTreeBlend(passes == 2 ? 8 : 4, trees, w, u, arena);
}

float directPresence(const OrClosureNode *tree) {
    // the `transparent` weight when the component exists (a weight of 0 is a fully transparent object), 1 when the tree has none (maintainer decision S2, 2026-12-16)
    return openrender::shading::closureTreeHasTransparent(tree) ? openrender::shading::closureTreePresence(tree) : 1.0f;
}

float cornerDraw(CShadingContext &context, const openrender::sampling::SampleKey &key, uint32_t index) {
    using namespace openrender::sampling;
    const uint16_t depth = (uint16_t)std::max(context.rayDepth(), 0);
    const SubstreamKey sub = substream(key, 0, kDirectCornerSite, 0, depth, 1);
    return get1D(context.samplingConfig().backend, sub, 0, sub.indexBase + index);
}
