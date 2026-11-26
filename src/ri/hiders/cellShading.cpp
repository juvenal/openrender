/**
 * Project: openRender
 *
 * File: cellShading.cpp
 *
 * Description:
 *   The capture dicer and the frame's cell cache of the raytrace hider's cell shading (spec 054, contracts/cell-shading.md; see cellShading.h).
 *   References no CRenderer symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "cellShading.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

#include "common/rendererc.h"
#include "common/stats.h"
#include "geometryFrame.h"
#include "hider.h"
#include "object.h"
#include "options.h"
#include "ray.h"

namespace {
    std::atomic<CellFallbackScaleObserver> fallbackScaleObserver{nullptr};
}

void setCellFallbackScaleObserver(CellFallbackScaleObserver observer) {
    fallbackScaleObserver.store(observer, std::memory_order_release);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellDicer
// Method				:	CCellDicer
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CCellDicer::CCellDicer(CHider &h, CCellLayout &l, std::vector<CSurface *> &hold, const CSurface *r) : hider(h), layout(l), held(hold), root(r) {
}

IRayContext &CCellDicer::rayContext() {
    return hider;
}

// A queued object is diced at once: there is no bucket to wait for
void CCellDicer::drawObject(CObject *object) {
    object->attach();
    object->dice(*this);
    object->detach();
}

// The grid is recorded and not shaded; `snap` only moves rasterized positions, never a shading parameter, so it is ignored
void CCellDicer::drawGrid(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, const CGridSnap *) {
    CCellLeaf leaf;
    leaf.umin = umin;
    leaf.umax = umax;
    leaf.vmin = vmin;
    leaf.vmax = vmax;
    leaf.udiv = udiv;
    leaf.vdiv = vdiv;
    leaf.index = (int)layout.leaves().size();
    leaf.surface = surface;
    if (surface != root) {
        surface->attach(); // the leaf shades with the piece that diced it (REYES's grids do), so the piece lives as long as the layout
        held.push_back(surface);
    }
    layout.add(leaf);
}

// Points are never hit (GitHub #195)
void CCellDicer::drawPoints(CSurface *, int) {
}

// The same displacement estimate CReyes::probe makes
void CCellDicer::probe(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) {
    hider.shadeSurface(surface, u, v, dim, up, 3);
}

int CCellDicer::inFrustum(const float *bmin, const float *bmax) {
    return ::inFrustum(geometryFrame(), bmin, bmax);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	CCellShader
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CCellShader::CCellShader() {
}

CCellShader::~CCellShader() {
    for (Shard &shard : shards)
        for (auto &item : shard.map)
            for (CSurface *surface : item.second->held)
                surface->detach();
}

void CCellShader::setChannels(const std::vector<SChannel> &c) {
    channels = c;
    stride = 6;
    for (const SChannel &channel : channels)
        stride += channel.chanSamples;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	cellsOf
// Description			:	The surface's layout, built on its first camera hit of the frame
// Return Value			:	The surface's cells (never null)
// Comments				:	The build dices the surface against the capture dicer, in a shading state of its own, once (std::call_once publishes it)
CCellShader::SurfaceCells *CCellShader::cellsOf(CHider &hider, CSurface *object) {
    Shard &shard = shards[((uintptr_t)object >> 4) % kShards];
    SurfaceCells *cells;
    {
        std::lock_guard<std::mutex> guard(shard.lock);
        std::unique_ptr<SurfaceCells> &slot = shard.map[object];
        if (!slot)
            slot.reset(new SurfaceCells());
        cells = slot.get();
    }

    std::call_once(cells->built, [&] {
        void *saved = hider.saveShadingState();
        CCellDicer dicer(hider, cells->layout, cells->held, object);
        object->dice(dicer);
        hider.restoreShadingState(saved);

        cells->layout.finish();
        cells->dicable = !cells->layout.leaves().empty();
        if (cells->dicable) {
            // INTERIM (the shutter test of the plan, Q2): a frame samples motion when it has an open shutter and the hider samples it. Phase 5 replaces
            // this test, for reyes and raytrace, with the frame's "static for shading" value
            cells->numTimes = (geometryFrame().flags & OPTIONS_FLAGS_SAMPLEMOTION) != 0 ? kCellTimeStrata + 1 : 1;
            cells->entries.reserve(cells->layout.leaves().size() * cells->numTimes);
            for (size_t i = 0; i < cells->layout.leaves().size() * cells->numTimes; i++)
                cells->entries.emplace_back(new Entry());
        }
        stats.numCellLayouts++;
    });
    return cells;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	ensure
// Description			:	Shade a leaf's grid at one time stratum once and keep its vertex outputs
// Return Value			:	-
// Comments				:	An acquire load of the state first; else lock, check again, shade in a state of its own, store, release-store Ready, unlock
//							(the pattern of GitHub #127). Grid shading traces only rays of depth 1 and above, which never take this path, so a
//							thread never waits on an entry while it holds another. Time index 0 shades with the start-of-shutter sample and the cell rule's keys
//							as REYES does; the last stratum with the end-of-shutter sample; every stratum from 1 on takes the keys cellKey(id, u, v, k, frame, seed) and
//							the batch key mix(cellKey(id, u0, v0, k, ...).full, 0xBA7C4, k), set by the hider (NQ3: one scheme for all the strata after the first)
void CCellShader::ensure(CHider &hider, CSurface *object, SurfaceCells &cells, int leafIndex, int timeIndex) {
    Entry &entry = *cells.entries[(size_t)leafIndex * cells.numTimes + timeIndex];
    if (entry.state.load(std::memory_order_acquire) == 1)
        return;

    std::lock_guard<std::mutex> guard(entry.lock);
    if (entry.state.load(std::memory_order_relaxed) == 1)
        return;

    const CCellLeaf &leaf = cells.layout.leaves()[leafIndex];
    CSurface *piece = leaf.surface != nullptr ? leaf.surface : object;
    const int numVertices = (leaf.udiv + 1) * (leaf.vdiv + 1);

    void *saved = hider.saveShadingState();
    unsigned int parameters = PARAMETER_P;
    if (timeIndex == 0)
        parameters |= PARAMETER_BEGIN_SAMPLE;
    else if (timeIndex == kCellTimeStrata && piece->moving())
        parameters |= PARAMETER_END_SAMPLE; // only a moving object has an end-of-shutter sample (a static one has no second key frame: REYES asks only when RASTER_MOVING)
    const float time = (float)timeIndex / (float)kCellTimeStrata;

    if (timeIndex == 0) {
        hider.shadeGridVertices(piece, leaf.udiv, leaf.vdiv, leaf.umin, leaf.umax, leaf.vmin, leaf.vmax, 0.0f, parameters, FALSE);
    }
    else {
        const openrender::sampling::CSamplingConfig &sampling = hider.shadingContext().samplingConfig();
        CShadingState *state = hider.shadingContext().currentShadingState;
        hider.shadeGridVertices(piece, leaf.udiv, leaf.vdiv, leaf.umin, leaf.umax, leaf.vmin, leaf.vmax, time, parameters, FALSE, [&]() {
            // The vertex parameters are written: the keys are the hider's (the shading takes them as a ray hit's, pointKeysFromRays)
            const float *u = state->varying[VARIABLE_U];
            const float *v = state->varying[VARIABLE_V];
            for (int j = 0; j < numVertices; j++)
                state->pointKeys[j] = openrender::sampling::cellKey(piece->stableId, u[j], v[j], (uint32_t)timeIndex, sampling.frame, sampling.seed);
            state->batchKey = openrender::sampling::detail::mix(openrender::sampling::cellKey(piece->stableId, u[0], v[0], (uint32_t)timeIndex, sampling.frame, sampling.seed).full,
                                                                 0xBA7C4ull, (uint64_t)timeIndex);
            state->pointKeysFromRays = TRUE;
        });
        state->pointKeysFromRays = FALSE;
    }

    float **varying = hider.varyings();
    entry.data.resize((size_t)numVertices * stride);
    float *out = entry.data.data();
    for (int k = 0; k < numVertices; k++, out += stride) {
        memcpy(out, varying[VARIABLE_CI] + 3 * k, 3 * sizeof(float));
        memcpy(out + 3, varying[VARIABLE_OI] + 3 * k, 3 * sizeof(float));
        float *c = out + 6;
        for (const SChannel &channel : channels) {
            memcpy(c, varying[channel.outType] + (size_t)k * channel.chanSamples, channel.chanSamples * sizeof(float));
            c += channel.chanSamples;
        }
    }
    hider.restoreShadingState(saved);

    stats.numCellGridsShaded++;
    entry.state.store(1, std::memory_order_release);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	shadeHits
// Description			:	Replace the per-hit shading of a chunk of camera hits on one surface (contracts/cell-shading.md section 3)
// Return Value			:	-
// Comments				:	The chunk's keys and batch key are set by the caller (CHider::traceGroups); only the fallback hits use them
void CCellShader::shadeHits(CHider &hider, CSurface *object, int numHits, CRay **rays, float **varying) {
    SurfaceCells *cells = cellsOf(hider, object);
    const bool constant = (object->attributes->flags & ATTRIBUTES_FLAGS_CONSTANT_SHADING) != 0;

    std::vector<CCellHit> hits(numHits);
    std::vector<char> inCell(numHits, 0);
    std::vector<CRay *> fallback;
    std::vector<int> fallbackIndex;

    // 1. The cell of every hit; the hits no cell serves are shaded per hit
    for (int i = 0; i < numHits; i++) {
        float u, v;
        object->hitParameters(*rays[i], u, v);
        if (cells->dicable && cells->layout.locate(u, v, hits[i]))
            inCell[i] = 1;
        else {
            fallback.push_back(rays[i]);
            fallbackIndex.push_back(i);
        }
    }

    // 2. The fallback hits: today's path, on the rays that need it, copied out before anything else touches the varyings
    std::vector<float> scratch;
    if (!fallback.empty()) {
        CShadingState *state = hider.shadingContext().currentShadingState;
        for (size_t j = 0; j < fallback.size(); j++)
            state->pointKeys[j] = fallback[j]->key;
        // The footprint of a camera hit is sqrt(ShadingRate) pixels on every path (FR-020, research R11): the attribute holds that side length, and the
        // surface's du = da t + db is scaled by it for the shade call, the differentials restored exactly after. A secondary hit never reaches this function
        // (FR-015). A 0-D or tangent-less kind (an implicit surface, a DSO object) has no derivative to scale (#119, #234).
        const float scale = object->attributes->shadingRate;
        if (CellFallbackScaleObserver observer = fallbackScaleObserver.load(std::memory_order_acquire))
            observer(scale, (int)fallback.size());
        std::vector<std::pair<float, float>> differentials(fallback.size());
        for (size_t j = 0; j < fallback.size(); j++) {
            differentials[j] = {fallback[j]->da, fallback[j]->db};
            fallback[j]->da *= scale;
            fallback[j]->db *= scale;
        }
        object->shade(hider, (int)fallback.size(), fallback.data());
        for (size_t j = 0; j < fallback.size(); j++) {
            fallback[j]->da = differentials[j].first;
            fallback[j]->db = differentials[j].second;
        }

        const int n = (int)fallback.size();
        scratch.resize((size_t)n * stride);
        float *out = scratch.data();
        for (int j = 0; j < n; j++, out += stride) {
            memcpy(out, varying[VARIABLE_CI] + 3 * j, 3 * sizeof(float));
            memcpy(out + 3, varying[VARIABLE_OI] + 3 * j, 3 * sizeof(float));
            float *c = out + 6;
            for (const SChannel &channel : channels) {
                memcpy(c, varying[channel.outType] + (size_t)j * channel.chanSamples, channel.chanSamples * sizeof(float));
                c += channel.chanSamples;
            }
        }
        stats.numCellFallbackHits += n;
    }

    // 3. The grids the cell hits need, shaded once each: the hit's time picks the stratum k = min(floor(t K), K - 1) and the next one, and the weight f = t K - k
    std::vector<int> stratum(numHits, 0);
    std::vector<float> weight(numHits, 0.0f);
    for (int i = 0; i < numHits; i++)
        if (inCell[i]) {
            if (cells->numTimes > 1) {
                const float x = rays[i]->time * (float)kCellTimeStrata;
                const int k = std::min((int)std::floor(x), kCellTimeStrata - 1);
                stratum[i] = std::max(k, 0);
                weight[i] = std::min(std::max(x - (float)stratum[i], 0.0f), 1.0f);
                ensure(hider, object, *cells, hits[i].leaf, stratum[i]);
                ensure(hider, object, *cells, hits[i].leaf, stratum[i] + 1);
            }
            else
                ensure(hider, object, *cells, hits[i].leaf, 0);
        }

    // 4. Write back, in ray order: a cell hit's blend over its four corners at its two strata, a fallback hit's own values
    size_t nextFallback = 0;
    std::vector<float> value(stride);
    for (int i = 0; i < numHits; i++) {
        float *ci = varying[VARIABLE_CI] + 3 * (size_t)i;
        float *oi = varying[VARIABLE_OI] + 3 * (size_t)i;
        if (!inCell[i]) {
            const float *in = scratch.data() + nextFallback++ * stride;
            memcpy(ci, in, 3 * sizeof(float));
            memcpy(oi, in + 3, 3 * sizeof(float));
            const float *c = in + 6;
            for (const SChannel &channel : channels) {
                memcpy(varying[channel.outType] + (size_t)i * channel.chanSamples, c, channel.chanSamples * sizeof(float));
                c += channel.chanSamples;
            }
            continue;
        }

        const CCellHit &hit = hits[i];

        // The spatial value of one float of an entry: the colour of the quad's (i, j) corner under ShadingInterpolation "constant" (as REYES does, GitHub #204),
        // else the bilinear blend as lerps over the quad's local coordinates (s along u, r along v): equal corner values blend to exactly that value
        // (a - a is zero), so a constant colour or opacity is not moved by the interpolation
        auto spatial = [&](const Entry &entry, int idx) {
            const float *base = entry.data.data() + idx;
            if (constant)
                return base[(size_t)hit.corner[0] * stride];
            const float *d0 = base + (size_t)hit.corner[0] * stride, *d1 = base + (size_t)hit.corner[1] * stride;
            const float *d2 = base + (size_t)hit.corner[2] * stride, *d3 = base + (size_t)hit.corner[3] * stride;
            const float top = *d0 + hit.s * (*d1 - *d0);
            const float bottom = *d2 + hit.s * (*d3 - *d2);
            return top + hit.r * (bottom - top);
        };

        const Entry &first = *cells->entries[(size_t)hit.leaf * cells->numTimes + stratum[i]];
        if (cells->numTimes == 1) {
            for (int idx = 0; idx < stride; idx++)
                value[idx] = spatial(first, idx);
        }
        else {
            // in time, REYES's lerp shape: x_k (1 - f) + x_(k+1) f
            const Entry &second = *cells->entries[(size_t)hit.leaf * cells->numTimes + stratum[i] + 1];
            const float f = weight[i];
            for (int idx = 0; idx < stride; idx++)
                value[idx] = spatial(first, idx) * (1.0f - f) + spatial(second, idx) * f;
        }

        memcpy(ci, value.data(), 3 * sizeof(float));
        memcpy(oi, value.data() + 3, 3 * sizeof(float));
        const float *c = value.data() + 6;
        for (const SChannel &channel : channels) {
            memcpy(varying[channel.outType] + (size_t)i * channel.chanSamples, c, channel.chanSamples * sizeof(float));
            c += channel.chanSamples;
        }
    }
}
