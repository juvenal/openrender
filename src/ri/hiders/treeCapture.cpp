/**
 * Project: openRender
 *
 * File: treeCapture.cpp
 *
 * Description:
 *   See treeCapture.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "treeCapture.h"

#include <cmath>
#include <cstring>
#include <string>

#include "common/diagnostics.h"
#include "common/rendererc.h"
#include "libshader/closures/closureFrame.h"
#include "libshader/closures/closureTree.h"
#include "state/channelRegistry.h"
#include "state/displayChannel.h"
#include "geometryFrame.h"
#include "libshader/shading/shading.h"
#include "options.h"
#include "visibilitySamples.h"

void noteChannelsWithoutShader(CShadingContext &context) {
    const CChannelRegistry *registry = channelRegistry();
    if (registry == nullptr)
        return;
    const openrender::shading::ClosureFrame *frame = context.closureFrame();
    registry->forEach([&](CDisplayChannel *channel) {
        // a channel the frame uses (sampleStart assigned) whose variable is not one of the standard globals (P to dPdtime): a shader output declared by the scene
        if (channel->variable == nullptr || channel->variable->entry <= (int)VARIABLE_DPDTIME || channel->sampleStart < 0)
            return;
        if (frame == nullptr || frame->firstInFrame(std::string("direct|channel:") + channel->name))
            warning(CODE_INCAPABLE, "Integrator \"direct\": channel \"%s\" has no shader on a Bxdf object and is 0\n", channel->name);
    });
}

void CTreeCapture::consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) {
    using openrender::shading::BatchShape;
    using openrender::shading::RayType;
    // not the grid being captured: another batch of the same context, left to the consumer that would have had it
    // a grid, or the points of a point set the hider shades for the same capture (spec 042, D20)
    if ((batch.shape != BatchShape::Grid && batch.shape != BatchShape::PointSet) || batch.rayType != RayType::Camera) {
        if (delegate_ != nullptr)
            delegate_->consume(context, batch);
        return;
    }
    noteChannelsWithoutShader(context);
    const bool perspective = geometryFrame().projection == OPTIONS_PROJECTION_PERSPECTIVE;
    const bool store = batch.numPoints == field_.numVertices();
    for (int i = 0; i < batch.numPoints; ++i) {
        const OrClosureNode *tree = batch.trees != nullptr ? batch.trees[i] : nullptr;
        const float presence = directPresence(tree);
        float oi[3];
        for (int k = 0; k < 3; ++k) {
            const float os = batch.Os != nullptr ? batch.Os[3 * i + k] : 1.0f;
            oi[k] = os * presence;
        }
        if (batch.Ci != nullptr)
            std::memset(batch.Ci + 3 * (size_t)i, 0, 3 * sizeof(float));
        if (batch.Oi != nullptr)
            std::memcpy(batch.Oi + 3 * (size_t)i, oi, sizeof(oi));
        if (!store)
            continue;
        const float *P = batch.P + 3 * (size_t)i;
        float I[3];
        if (perspective)
            std::memcpy(I, P, sizeof(I));
        else {
            I[0] = 0.0f;
            I[1] = 0.0f;
            I[2] = 1.0f;
        }
        const float holdout = openrender::shading::closureTreeHoldout(tree);
        field_.set(key_, i, tree, P, batch.Ng + 3 * (size_t)i, I, oi, holdout);
    }
}
