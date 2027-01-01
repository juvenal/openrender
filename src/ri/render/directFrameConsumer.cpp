/**
 * Project: openRender
 *
 * File: directFrameConsumer.cpp
 *
 * Description:
 *   See directFrameConsumer.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "directFrameConsumer.h"

#include <cmath>
#include <cstring>
#include <vector>

#include "common/diagnostics.h"
#include "geometryFrame.h"
#include "hiders/hiderHost.h"
#include "hiders/treeCapture.h"
#include "hiders/visibilitySamples.h"
#include "libshader/shading/shading.h"
#include "options.h"
#include "transportServicesImpl.h"

using namespace openrender::shading;

namespace {

    // The film of one consume: the batch's own output arrays
    struct SBatchFilm {
            float *Ci;
            float *Oi;
    };

    void writeToBatch(void *context, int first, int n, const float *radiance, const float *opacity) {
        SBatchFilm &f = *static_cast<SBatchFilm *>(context);
        std::memcpy(f.Ci + 3 * (size_t)first, radiance, 3 * (size_t)n * sizeof(float));
        std::memcpy(f.Oi + 3 * (size_t)first, opacity, 3 * (size_t)n * sizeof(float));
    }

    void normalise(float v[3]) {
        const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (length > 0.0f)
            for (int k = 0; k < 3; ++k)
                v[k] /= length;
    }

} // namespace

void CDirectFrameConsumer::consume(CShadingContext &context, const ClosureBatch &batch) {
    const int n = batch.numPoints;
    if (n < 1 || batch.Ci == nullptr || batch.Oi == nullptr)
        return;

    auto osOf = [&](int i, int k) { return batch.Os != nullptr ? batch.Os[3 * (size_t)i + k] : 1.0f; };

    // A camera grid is lit at its visibility samples, never here: the producer must have armed a capture. Refuse it, black with Os, once per frame
    if (batch.shape == BatchShape::Grid && batch.rayType == RayType::Camera) {
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k) {
                batch.Ci[3 * (size_t)i + k] = 0.0f;
                batch.Oi[3 * (size_t)i + k] = osOf(i, k);
            }
        if (!unarmedReported_.exchange(true, std::memory_order_acq_rel))
            error(CODE_BUG, "Integrator \"direct\": a camera grid of a Bxdf object reached the frame consumer unarmed (no deferred capture was open); it is rendered black with its opacity\n");
        return;
    }

    std::vector<float> Os((size_t)n * 3), I((size_t)n * 3), Ng((size_t)n * 3), time((size_t)n, 0.0f);
    std::vector<OrSampleKey> keys((size_t)n);
    const bool camera = batch.rayType == RayType::Camera;
    const bool perspective = geometryFrame().projection == OPTIONS_PROJECTION_PERSPECTIVE;
    const CShadingState *state = context.currentShadingState;
    for (int i = 0; i < n; ++i) {
        const float presence = directPresence(batch.trees != nullptr ? batch.trees[i] : nullptr);
        for (int k = 0; k < 3; ++k)
            Os[3 * (size_t)i + k] = osOf(i, k) * presence;
        // wo of a camera ray comes from the point, not from the lens ray (D20); any other ray keeps its own direction
        float *v = &I[3 * (size_t)i];
        if (camera) {
            if (perspective)
                std::memcpy(v, batch.P + 3 * (size_t)i, 3 * sizeof(float));
            else {
                v[0] = 0.0f;
                v[1] = 0.0f;
                v[2] = 1.0f;
            }
        }
        else
            std::memcpy(v, batch.I + 3 * (size_t)i, 3 * sizeof(float));
        normalise(v);
        std::memcpy(&Ng[3 * (size_t)i], batch.Ng + 3 * (size_t)i, 3 * sizeof(float));
        normalise(&Ng[3 * (size_t)i]);
        if (batch.keys != nullptr) {
            keys[(size_t)i].full = batch.keys[i].full;
            keys[(size_t)i].path = batch.keys[i].path;
            keys[(size_t)i].pixelSampleIndex = batch.keys[i].pixelSampleIndex;
            keys[(size_t)i].kind = batch.keys[i].kind;
        }
        else
            keys[(size_t)i] = OrSampleKey{};
        if (state != nullptr && state->varying != nullptr && state->varying[VARIABLE_TIME] != nullptr)
            time[(size_t)i] = state->varying[VARIABLE_TIME][i];
    }

    noteVolumeShaders(context, state != nullptr ? state->currentAttributes : nullptr);
    noteChannelsWithoutShader(context);

    SBatchFilm filmState = {batch.Ci, batch.Oi};
    // The film given to render: the batch's writer and the frame's layout and filter (the film the hiders read); the deep output stays NULL (spec 064, Q6)
    OrTransportFilm film = {sizeof(OrTransportFilm), &filmState, writeToBatch, hiderFilm().layout, hiderFilm().filter, nullptr};

    OrRenderWork work = {};
    work.structSize = sizeof(OrRenderWork);
    work.n = n;
    work.P = batch.P;
    work.Ng = Ng.data();
    work.I = I.data();
    work.time = time.data();
    work.keys = keys.data();
    work.trees = batch.trees;
    work.Os = Os.data();
    work.object = batch.object.ptr;
    work.origin = camera ? OR_WORK_ORIGIN_CAMERA_VISIBILITY : OR_WORK_ORIGIN_TRACED_RAY;
    work.pathDepth = batch.pathDepth;
    work.rayType = camera ? OR_WORK_RAY_CAMERA : OR_WORK_RAY_SECONDARY;
    work.scope = OR_WORK_IN_STATE;
    work.film = &film;

    STransportCall call(context);
    const OrTransportHost host = {sizeof(OrTransportHost), transportServices(), &call};
    // a failure: integratorRender wrote black with Os and made the frame's one report
    integratorRender(table_, instance_, &host, &work, frameRenderFailureReport());
}
