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
#include <map>

#include "common/memory.h"
#include "common/rendererc.h"
#include "common/sampling.h"
#include "common/stats.h"
#include "frameShadingTime.h"
#include "geometryFrame.h"
#include "hider.h"
#include "object.h"
#include "libshader/shading/shading.h"
#include "object.h"
#include "options.h"
#include "ray.h"
#include "transportCalls.h"
#include "visibilitySamples.h"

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

// A point has no two-dimensional parameter space, so it has no cell: a point hit is shaded per hit (CCellShader::shadeHits's fallback, CPoints::shade, GitHub #195)
void CCellDicer::drawPoints(CSurface *, int) {
}

// The same displacement estimate CReyes::probe makes
void CCellDicer::probe(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) {
    hider.shadeSurface(surface, u, v, dim, up, 3, libshader::BatchOrigin::Displacement);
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
            // The frame's "static for shading" value (the renderer core decides it once, before the threads start): 1 time in a static frame,
            // the K + 1 strata otherwise
            cells->numTimes = openrender::frameShadingTime().numTimes;
            cells->entries.reserve(cells->layout.leaves().size() * cells->numTimes);
            for (size_t i = 0; i < cells->layout.leaves().size() * cells->numTimes; i++)
                cells->entries.emplace_back(new Entry());
            // A frame whose integrator renders keeps the trees a Bxdf's shading leaves at each leaf's vertices (the field costs its key table only until a capture writes it)
            if (hider.integratorRenders())
                for (const CCellLeaf &leaf : cells->layout.leaves())
                    cells->fields.emplace_back(new CTreeField((leaf.udiv + 1) * (leaf.vdiv + 1), CTreeField::numKeysFor(cells->numTimes > 1, false)));
        }
        stats.numCellLayouts++;
    });
    return cells;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	ensure
// Description			:	Shade a leaf's grid at one time stratum, for the vertices a camera hit needs, and keep its vertex outputs
// Return Value			:	The shading to read the corners from (never null; it stays valid until the frame ends)
// Comments				:	An acquire load of the current shading first; if it holds the corners it is the answer. Else lock, check again, shade in a state of its own, publish with a
//							release store, unlock (the pattern of GitHub #127). Grid shading traces only rays of depth 1 and above, which never take this path, so a
//							thread never waits on an entry while it holds another. Time index 0 shades with the start-of-shutter sample and the cell rule's keys
//							as REYES does; the last stratum with the end-of-shutter sample; every stratum from 1 on takes the keys cellKey(id, u, v, k, frame, seed) and
//							the batch key mix(cellKey(id, u0, v0, k, ...).full, 0xBA7C4, k), set by the hider (NQ3: one scheme for all the strata after the first).
//							GitHub #279: the first shading traces rays only from the corners of the hit's quad and kMaskHalo vertices around them (the derivatives of a traced
//							value read the neighbours); the vertices of the grid that no camera hit needs (the far side of a closed surface at the silhouette, back-facing ones) trace
//							nothing. A later hit that needs a vertex outside the mask shades the grid again with the union of the masks. Every vertex's values are a function of the
//							vertex alone, so the union does not depend on the order the hits arrive in. A shading that suppressed nothing is complete, and an entry takes at most
//							kMaxReshades new masks before it shades the whole grid. A frame whose integrator renders is always shaded whole (its tree fields are written once).
const CCellShader::Shaded *CCellShader::ensure(CHider &hider, CSurface *object, SurfaceCells &cells, int leafIndex, int timeIndex, const std::vector<int> &corners) {
    Entry &entry = *cells.entries[(size_t)leafIndex * cells.numTimes + timeIndex];
    auto covers = [&](const Shaded *shaded) {
        if (shaded == nullptr)
            return false;
        if (shaded->complete)
            return true;
        for (int corner : corners)
            if (!shaded->mask[(size_t)corner])
                return false;
        return true;
    };

    const Shaded *seen = entry.current.load(std::memory_order_acquire);
    if (covers(seen))
        return seen;

    std::lock_guard<std::mutex> guard(entry.lock);
    seen = entry.current.load(std::memory_order_relaxed);
    if (covers(seen))
        return seen;

    const CCellLeaf &leaf = cells.layout.leaves()[leafIndex];
    CSurface *piece = leaf.surface != nullptr ? leaf.surface : object;
    const int numVertices = (leaf.udiv + 1) * (leaf.vdiv + 1);
    const int row = leaf.udiv + 1;

    // The mask of this shading: the old one, the corners and the vertices within kMaskHalo of them. With a frame that renders, after kMaxReshades, or for a surface whose shader
    // takes a derivative after a ray (maskSensitive: its values depend on the mask), nothing is suppressed
    bool suppress = !hider.integratorRenders() && (int)entry.generations.size() <= kMaxReshades && !cells.maskSensitive.load(std::memory_order_relaxed);
    std::vector<unsigned char> mask((size_t)numVertices, suppress ? 0 : 1);
    if (suppress) {
        if (seen != nullptr)
            mask = seen->mask;
        for (int corner : corners) {
            const int ci = corner % row, cj = corner / row;
            for (int j = std::max(cj - kMaskHalo, 0); j <= std::min(cj + kMaskHalo, leaf.vdiv); j++)
                for (int i = std::max(ci - kMaskHalo, 0); i <= std::min(ci + kMaskHalo, leaf.udiv); i++)
                    mask[(size_t)j * row + i] = 1;
        }
    }

    void *savedState = hider.saveShadingState();
    for (;;) {
        std::vector<unsigned char> suppressed((size_t)numVertices, 0);
        if (suppress)
            for (int k = 0; k < numVertices; k++)
                suppressed[k] = mask[k] ? 0 : 1;

        // Spec 042 (T073): the capture is armed for this grid's shading under an integrator that renders; a Surface leaves the field empty at this key
        CTreeField *field = (size_t)leafIndex < cells.fields.size() ? cells.fields[(size_t)leafIndex].get() : nullptr;
        CHider::DeferredCapture capture(hider, field, timeIndex);
        hider.gridTraceSuppress = suppress ? suppressed.data() : nullptr;
        hider.shadeGridStratum(piece, leaf.udiv, leaf.vdiv, leaf.umin, leaf.umax, leaf.vmin, leaf.vmax, timeIndex, piece->moving() != 0);
        hider.gridTraceSuppress = nullptr;
        if (!(suppress && hider.lastMaskSensitive))
            break;
        // A derivative ran after a suppressed ray: the values at the mask's vertices are not those of the whole grid. Remember it for the surface and shade the grid whole
        cells.maskSensitive.store(true, std::memory_order_relaxed);
        suppress = false;
        std::fill(mask.begin(), mask.end(), (unsigned char)1);
    }

    std::unique_ptr<Shaded> shaded(new Shaded());
    shaded->complete = !suppress || hider.lastTraceSuppressed == 0; // nothing was suppressed: every vertex holds what the whole grid gives
    shaded->mask = std::move(mask);
    if (shaded->complete)
        std::fill(shaded->mask.begin(), shaded->mask.end(), (unsigned char)1);

    float **varying = hider.varyings();
    shaded->data.resize((size_t)numVertices * stride);
    float *out = shaded->data.data();
    for (int k = 0; k < numVertices; k++, out += stride) {
        memcpy(out, varying[VARIABLE_CI] + 3 * k, 3 * sizeof(float));
        memcpy(out + 3, varying[VARIABLE_OI] + 3 * k, 3 * sizeof(float));
        float *c = out + 6;
        for (const SChannel &channel : channels) {
            memcpy(c, varying[channel.outType] + (size_t)k * channel.chanSamples, channel.chanSamples * sizeof(float));
            c += channel.chanSamples;
        }
    }
    hider.restoreShadingState(savedState);

    if (seen == nullptr)
        stats.numCellGridsShaded++;
    else
        stats.numCellGridsReshaded++;
    const Shaded *published = shaded.get();
    entry.generations.push_back(std::move(shaded));
    entry.current.store(published, std::memory_order_release);
    return published;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCellShader
// Method				:	renderDirectHits
// Description			:	Light a chunk of camera hits whose cells hold a Bxdf's trees, at the hits (D20: geometry per hit, material per cell, lighting per visibility sample)
// Return Value			:	-
// Comments				:	Each hit's sample is rebuilt from its cell's tree field (reconstructSample): the exact hit point, the cell's interpolated normal, the incident direction made from the
//							hit point (never the lens ray: FR-030), the folded opacity and the one corner tree. The integrator renders the samples with the hider's scope open (OR_WORK_OPEN_SCOPE),
//							into a staging film; the hider then opens its own scope over the same points for the atmosphere shader (the integrator's scope ended when render returned)
void CCellShader::renderDirectHits(CHider &hider, CSurface *object, SurfaceCells &cells, bool constant, const std::vector<int> &direct, const std::vector<CCellHit> &hits,
                                   const std::vector<int> &stratum, const std::vector<float> &weight, CRay **rays, std::vector<float> &colour, std::vector<float> &opacity) {
    using namespace openrender::shading;
    CShadingContext &context = hider.shadingContext();
    const int m = (int)direct.size();
    colour.assign((size_t)m * 3, 0.0f);
    opacity.assign((size_t)m * 3, 0.0f);

    const bool perspective = geometryFrame().projection == OPTIONS_PROJECTION_PERSPECTIVE;
    const int chunk = std::max(1, std::min(geometryFrame().maxGridSize, m));

    // the hider's scratch page, rewound for every chunk (see CHider::rewoundDirectScratch)
    const int scratchBytes = std::max(chunk, 64) * 1024;
    CMemPage *&arena = hider.directScratchPage();

    std::vector<float> P((size_t)chunk * 3), Ng((size_t)chunk * 3), I((size_t)chunk * 3), time((size_t)chunk), Os((size_t)chunk * 3);
    std::vector<const OrClosureNode *> trees((size_t)chunk);
    std::vector<OrSampleKey> keys((size_t)chunk);
    std::vector<openrender::sampling::SampleKey> sampleKeys((size_t)chunk);
    std::vector<float> holdoutUnused((size_t)chunk);

    const CObject *asObject = object;
    const ObjectHandle handle{static_cast<const void *>(asObject)};
    const float corner1[4] = {1.0f, 0.0f, 0.0f, 0.0f};

    for (int first = 0; first < m; first += chunk) {
        const int n = std::min(chunk, m - first);
        hider.rewoundDirectScratch(scratchBytes);
        for (int c = 0; c < n; ++c) {
            const int i = direct[(size_t)(first + c)];
            const CCellHit &hit = hits[(size_t)i];
            const CRay &ray = *rays[i];
            const CTreeField &field = *cells.fields[(size_t)hit.leaf];
            int key = 0;
            float f = 0.0f;
            if (cells.numTimes > 1) {
                key = stratum[(size_t)i];
                f = weight[(size_t)i];
            }
            const float u = cornerDraw(context, ray.key, 0);
            SVisibilitySample sample;
            reconstructSample(field, hit.corner, constant ? corner1 : hit.weight, key, f, u, arena, sample);

            // the exact hit point; wo from it, never from the lens ray
            for (int k = 0; k < 3; ++k)
                P[3 * (size_t)c + k] = ray.from[k] + ray.t * ray.dir[k];
            float *v = &I[3 * (size_t)c];
            if (perspective) {
                std::memcpy(v, &P[3 * (size_t)c], 3 * sizeof(float));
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
            time[(size_t)c] = ray.time;
            trees[(size_t)c] = sample.tree;
            sampleKeys[(size_t)c] = ray.key;
            keys[(size_t)c].full = ray.key.full;
            keys[(size_t)c].path = ray.key.path;
            keys[(size_t)c].pixelSampleIndex = ray.key.pixelSampleIndex;
            keys[(size_t)c].kind = ray.key.kind;
        }

        // the film of the chunk: the staging arrays at this chunk's place
        struct SStage {
                float *colour;
                float *opacity;
        } stage = {colour.data() + 3 * (size_t)first, opacity.data() + 3 * (size_t)first};
        OrTransportFilm film = {sizeof(OrTransportFilm), &stage, [](void *context, int at, int count, const float *radiance, const float *opaque) {
                                    SStage &s = *static_cast<SStage *>(context);
                                    std::memcpy(s.colour + 3 * (size_t)at, radiance, 3 * (size_t)count * sizeof(float));
                                    std::memcpy(s.opacity + 3 * (size_t)at, opaque, 3 * (size_t)count * sizeof(float));
                                },
                                hiderFilm().layout, hiderFilm().filter, nullptr}; // the frame's layout and filter; the deep output is the hiders' film only (spec 064, Q6)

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

        if (hider.transportCalls != nullptr)
            hider.transportCalls->render(context, hider.transportTable(), hider.transportInstance(), object, handle, object->attributes, work);

        // the atmosphere of the shaded object over the staged colour and opacity, in a scope of the hider's own (a no-op with none bound)
        if (object->attributes != nullptr && object->attributes->atmosphere()) {
            SamplePointBatch batch = {};
            batch.n = n;
            batch.P = P.data();
            batch.N = Ng.data();
            batch.Ng = Ng.data();
            batch.I = I.data();
            batch.time = time.data();
            batch.keys = sampleKeys.data();
            batch.batchKey = openrender::sampling::detail::mix(sampleKeys[0].full, 0xD1EC7B17ull, (uint64_t)n);
            batch.object = object;
            batch.handle = handle;
            batch.attributes = object->attributes;
            CShadingContext::SamplePointScope scope(context, batch);
            if (scope.entered())
                scope.runAtmosphere(stage.colour, stage.opacity);
        }
    }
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

    // 1. The cell of every hit; the hits no cell serves are shaded per hit. Consecutive hits of a chunk are coherent, so each lookup starts from the
    // previous hit's node and quad (a hint local to this call: the same answer as a lookup from the root, Q10)
    CCellHint hint;
    for (int i = 0; i < numHits; i++) {
        float u, v;
        object->hitParameters(*rays[i], u, v);
        if (cells->dicable && cells->layout.locate(u, v, hits[i], hint))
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
        hider.shadeCameraHits(object, (int)fallback.size(), fallback.data()); // spec 042 (M7): the same marking as the per-hit path; a classic frame is object->shade(...)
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

    // 3. The grids the cell hits need: the hit's time picks the stratum k = min(floor(t K), K - 1) and the next one, and the weight f = t K - k. Each (leaf, stratum) is shaded for
    // the corners of every hit of this chunk that needs it (GitHub #279: one shading for the union, not one per hit), then each hit reads the shadings it needs
    std::vector<int> stratum(numHits, 0);
    std::vector<float> weight(numHits, 0.0f);
    std::map<int, std::vector<int>> needed; // entry index (leaf * numTimes + time) -> the corners of the chunk's hits that read it
    for (int i = 0; i < numHits; i++)
        if (inCell[i]) {
            if (cells->numTimes > 1) {
                const float x = rays[i]->time * (float)kCellTimeStrata;
                const int k = std::min((int)std::floor(x), kCellTimeStrata - 1);
                stratum[i] = std::max(k, 0);
                weight[i] = std::min(std::max(x - (float)stratum[i], 0.0f), 1.0f);
            }
            const int last = cells->numTimes > 1 ? 1 : 0;
            for (int t = 0; t <= last; t++) {
                std::vector<int> &corners = needed[hits[i].leaf * cells->numTimes + stratum[i] + t];
                corners.insert(corners.end(), hits[i].corner, hits[i].corner + 4);
            }
        }
    std::map<int, const Shaded *> shadedOf;
    for (auto &item : needed) {
        std::sort(item.second.begin(), item.second.end());
        item.second.erase(std::unique(item.second.begin(), item.second.end()), item.second.end());
        shadedOf[item.first] = ensure(hider, object, *cells, item.first / cells->numTimes, item.first % cells->numTimes, item.second);
    }

    // 3b. Spec 042 (T074): a hit whose leaf holds a Bxdf's trees at both of its keys is lit at the hit, through the integrator (the colour of the cell is the black the capture left)
    // A hit whose cell is a full holdout at its keys (every vertex of the leaf, the raytrace analogue of CReyes::settleTreeField's rule, M7) takes the hider's matte path:
    // it is not lit (nothing to light, and a matte object runs no atmosphere) and its ray is marked, so CPrimaryBundle::postShade composites it as the Matte attribute does
    std::vector<int> direct;
    std::vector<int> directSlot(numHits, -1);
    for (int i = 0; i < numHits; i++)
        if (inCell[i])
            rays[i]->matteCell = false; // a fallback hit's flag is the per-hit probe's (CHider::shadeCameraHits), written when it was shaded in step 2
    if (hider.integratorRenders() && hider.transportCalls != nullptr && !cells->fields.empty())
        for (int i = 0; i < numHits; i++)
            if (inCell[i]) {
                const CTreeField &field = *cells->fields[(size_t)hits[i].leaf];
                const bool held = cells->numTimes > 1 ? field.hasKey(stratum[i]) && field.hasKey(stratum[i] + 1) : field.hasKey(0);
                const bool matte = held && (cells->numTimes > 1 ? field.fullHoldout(stratum[i]) && field.fullHoldout(stratum[i] + 1) : field.fullHoldout(0));
                if (matte)
                    rays[i]->matteCell = true;
                else if (held) {
                    directSlot[i] = (int)direct.size();
                    direct.push_back(i);
                }
            }
    std::vector<float> directColour, directOpacity;
    if (!direct.empty())
        renderDirectHits(hider, object, *cells, constant, direct, hits, stratum, weight, rays, directColour, directOpacity);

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
        auto spatial = [&](const Shaded &entry, int idx) {
            const float *base = entry.data.data() + idx;
            if (constant)
                return base[(size_t)hit.corner[0] * stride];
            const float *d0 = base + (size_t)hit.corner[0] * stride, *d1 = base + (size_t)hit.corner[1] * stride;
            const float *d2 = base + (size_t)hit.corner[2] * stride, *d3 = base + (size_t)hit.corner[3] * stride;
            const float top = *d0 + hit.s * (*d1 - *d0);
            const float bottom = *d2 + hit.s * (*d3 - *d2);
            return top + hit.r * (bottom - top);
        };

        const Shaded &first = *shadedOf[hit.leaf * cells->numTimes + stratum[i]];
        if (cells->numTimes == 1) {
            for (int idx = 0; idx < stride; idx++)
                value[idx] = spatial(first, idx);
        }
        else {
            // in time, REYES's lerp shape: x_k (1 - f) + x_(k+1) f
            const Shaded &second = *shadedOf[hit.leaf * cells->numTimes + stratum[i] + 1];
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

        // A lit hit takes the integrator's colour and opacity last: a display channel of Ci or Oi (written above from the cell's black) must not overwrite it
        if (directSlot[i] >= 0) {
            memcpy(ci, directColour.data() + 3 * (size_t)directSlot[i], 3 * sizeof(float));
            memcpy(oi, directOpacity.data() + 3 * (size_t)directSlot[i], 3 * sizeof(float));
        }
    }
}
