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
#include <atomic>
#include <cmath>
#include <cstring>
#include <numeric>
#include <unordered_map>

#include "common/memory.h"
#include "deferredReport.h"
#include "geometryFrame.h"
#include "hider.h"
#include "libshader/closures/closureBlend.h"
#include "libshader/closures/closureTree.h"
#include "libshader/shading/shading.h"
#include "object.h"
#include "options.h"
#include "transportCalls.h"

namespace {
    std::atomic<DeferredObserver> theDeferredObserver{nullptr};
}

void setDeferredObserver(DeferredObserver observer) {
    theDeferredObserver.store(observer);
}

DeferredObserver deferredObserver() {
    return theDeferredObserver.load();
}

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
    return drawAt1D(context.samplingConfig().backend, sub, 0, index); // GitHub #362: indexBase is added once, by the helper
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	resolveVisibilitySamples
// Description			:	Light the deferred visibility samples of a bucket (spec 042, D20: lighting per visibility sample)
// Return Value			:	-
// Comments				:	Each item's sample is rebuilt from its material (reconstructSample): the blended point, the normal, the folded opacity and one corner tree, with the incident direction made
//							from the point (never a lens ray, FR-030). The items of one group (a grid) are lit together, in the order their groups first appear and chunked at the frame's grid size, by
//							the integrator's render with the hider's scope open (OR_WORK_OPEN_SCOPE) into a staging film; the hider then opens its own scope over the same points for the
//							atmosphere shader (the integrator's scope ended when render returned), as the cell shader does for a camera hit. The colour goes back to the item, and with it to the
//							Ci-fed channel slots the core's film layout names; the opacity only when an atmosphere shader changed it
void CHider::resolveVisibilitySamples(std::vector<SResolveItem> &items, int bucketX, int bucketY) {
    using namespace openrender::shading;
    if (items.empty() || transportCalls == nullptr || !integratorRenders())
        return;

    // the groups in the order of their first appearance, the items of a group in the order they were handed in
    std::unordered_map<const void *, int> ordinal;
    std::vector<int> groupOf(items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        const auto found = ordinal.emplace(items[i].group, (int)ordinal.size());
        groupOf[i] = found.first->second;
    }
    std::vector<size_t> order(items.size());
    std::iota(order.begin(), order.end(), (size_t)0);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return groupOf[a] < groupOf[b]; });

    const OrIntegratorFrame *frame = transportFrame();
    const bool perspective = geometryFrame().projection == OPTIONS_PROJECTION_PERSPECTIVE;
    const int maxChunk = std::max(1, geometryFrame().maxGridSize);

    std::vector<float> P((size_t)maxChunk * 3), Ng((size_t)maxChunk * 3), I((size_t)maxChunk * 3), time((size_t)maxChunk), Os((size_t)maxChunk * 3);
    std::vector<float> stageColour((size_t)maxChunk * 3), stageOpacity((size_t)maxChunk * 3);
    std::vector<const OrClosureNode *> trees((size_t)maxChunk);
    std::vector<OrSampleKey> keys((size_t)maxChunk);
    std::vector<openrender::sampling::SampleKey> sampleKeys((size_t)maxChunk);

    // one page for the hider's life, rewound for every chunk (the blended trees of a chunk, at most maxChunk of them, are dead when its lighting has been written back)
    const int scratchBytes = std::max(maxChunk, 64) * 1024;
    CMemPage *&arena = directScratchPage();

    uint64_t chunkOrdinal = 0;
    for (size_t first = 0; first < order.size();) {
        // one run: the items of one group, at most maxChunk of them
        const int group = groupOf[order[first]];
        size_t last = first;
        while (last < order.size() && groupOf[order[last]] == group && (int)(last - first) < maxChunk)
            ++last;
        const int n = (int)(last - first);
        CSurface *object = static_cast<CSurface *>(items[order[first]].object);

        rewoundDirectScratch(scratchBytes);
        for (int c = 0; c < n; ++c) {
            const SResolveItem &item = items[order[first + (size_t)c]];
            int key = 0;
            float f = 0.0f;
            if (item.field->numKeys() == 17)
                strataFor(item.t, key, f);
            else if (item.field->numKeys() == 2)
                f = std::min(std::max(item.t, 0.0f), 1.0f);
            SVisibilitySample sample;
            reconstructSample(*item.field, item.corner, item.weight, key, f, cornerDraw(context, item.key, 0), arena, sample);

            std::memcpy(&P[3 * (size_t)c], sample.P, 3 * sizeof(float));
            float *v = &I[3 * (size_t)c];
            if (perspective) {
                std::memcpy(v, sample.P, 3 * sizeof(float));
                const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                if (length > 0.0f)
                    for (int k = 0; k < 3; ++k)
                        v[k] /= length;
            }
            else {
                v[0] = 0.0f;
                v[1] = 0.0f;
                v[2] = 1.0f;
            }
            std::memcpy(&Ng[3 * (size_t)c], sample.Ng, 3 * sizeof(float));
            std::memcpy(&Os[3 * (size_t)c], sample.Os, 3 * sizeof(float));
            time[(size_t)c] = item.t;
            trees[(size_t)c] = sample.tree;
            sampleKeys[(size_t)c] = item.key;
            keys[(size_t)c].full = item.key.full;
            keys[(size_t)c].path = item.key.path;
            keys[(size_t)c].pixelSampleIndex = item.key.pixelSampleIndex;
            keys[(size_t)c].kind = item.key.kind;
            std::fill_n(&stageColour[3 * (size_t)c], 3, 0.0f);
            std::memcpy(&stageOpacity[3 * (size_t)c], sample.Os, 3 * sizeof(float));
        }

        struct SStage {
                float *colour;
                float *opacity;
        } stage = {stageColour.data(), stageOpacity.data()};
        OrTransportFilm film = {sizeof(OrTransportFilm), &stage, [](void *ctx, int at, int count, const float *radiance, const float *opaque) {
                                    SStage &s = *static_cast<SStage *>(ctx);
                                    std::memcpy(s.colour + 3 * (size_t)at, radiance, 3 * (size_t)count * sizeof(float));
                                    std::memcpy(s.opacity + 3 * (size_t)at, opaque, 3 * (size_t)count * sizeof(float));
                                },
                                hiderFilm().layout, hiderFilm().filter, nullptr}; // the frame's layout and filter; the deep output is the hiders' film only (spec 064, Q6)

        const CObject *asObject = object;
        const ObjectHandle handle{static_cast<const void *>(asObject)};

        OrRenderWork work = {};
        work.structSize = sizeof(OrRenderWork);
        work.n = n;
        work.P = P.data();
        work.Ng = Ng.data();
        work.I = I.data();
        work.time = time.data();
        work.keys = keys.data();
        work.trees = trees.data();
        work.Os = Os.data();
        work.object = handle.ptr;
        work.origin = OR_WORK_ORIGIN_CAMERA_VISIBILITY;
        work.pathDepth = 0;
        work.rayType = OR_WORK_RAY_CAMERA;
        work.scope = OR_WORK_OPEN_SCOPE;
        work.film = &film;

        transportCalls->render(context, transportTable(), transportInstance(), object, handle, object->attributes, work);

        // the atmosphere of the shaded object over the staged colour and opacity, in a scope of the hider's own (a no-op with none bound)
        bool atmosphere = false;
        if (object->attributes != nullptr && object->attributes->atmosphere()) {
            SamplePointBatch batch = {};
            batch.n = n;
            batch.P = P.data();
            batch.N = Ng.data();
            batch.Ng = Ng.data();
            batch.I = I.data();
            batch.time = time.data();
            batch.keys = sampleKeys.data();
            batch.batchKey = openrender::sampling::detail::mix(object->stableId, (uint64_t)bucketX, (uint64_t)bucketY, chunkOrdinal, 0xD1EC7B17ull);
            batch.object = object;
            batch.handle = handle;
            batch.attributes = object->attributes;
            CShadingContext::SamplePointScope scope(context, batch);
            if (scope.entered()) {
                scope.runAtmosphere(stage.colour, stage.opacity);
                atmosphere = true;
            }
        }
        ++chunkOrdinal;

        // write back: the colour, the Ci-fed channel slots (the same radiance) and, after an atmosphere shader, the opacity
        for (int c = 0; c < n; ++c) {
            const SResolveItem &item = items[order[first + (size_t)c]];
            const float *colour = &stageColour[3 * (size_t)c];
            std::memcpy(item.colour, colour, 3 * sizeof(float));
            if (item.extra != nullptr && frame != nullptr)
                for (int k = 0; k < frame->numCiChannels && k < OR_INTEGRATOR_MAX_CI_CHANNELS; ++k)
                    std::memcpy(item.extra + frame->ciChannelOffset[k], colour, 3 * sizeof(float));
            if (atmosphere && item.opacity != nullptr)
                std::memcpy(item.opacity, &stageOpacity[3 * (size_t)c], 3 * sizeof(float));
        }

        first = last;
    }
}
