/**
 * Project: openRender
 *
 * File: treeCapture.h
 *
 * Description:
 *   The capture consumer (spec 042, data-model.md section 9, research R2, FR-030): the closure consumer CHider::shadeSurface installs on its own context for the length of one
 *   shading call while a DeferredCapture guard is open and the frame's integrator can render. For a Bxdf batch it asks for outputs and writes Ci = 0 and
 *   Oi = Os * presence (so the opacity is final before any rasterizer or cell decision), and copies each vertex's tree, P, Ng, I, folded Oi and holdout into the owner's tree
 *   field at the guard's time key. I is what a camera ray's wo is made from (wo = -normalize(I)): the camera-space position vector under a perspective projection, the view
 *   axis under an orthographic one, never a lens ray's direction (contracts/visibility-samples.md section 5). A batch whose point count is not the field's is not stored.
 *   Only the camera grid being shaded is captured: a batch the grid's own shader causes while it runs (a trace() or gather() that shades a Bxdf object, a Secondary ray's batch)
 *   is passed to the consumer the context would have used without the capture (`delegate`: the context's previous own consumer, else the frame's, else the default).
 *   No renderer-core symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TREECAPTURE_H
#define TREECAPTURE_H

#include "libshader/closures/closureConsumer.h"
#include "treeField.h"

// FR-021 / spec edge case "AOVs": a display channel that names a shader output variable has no shader to read it on a Bxdf object and is 0; one warning per channel per frame
// (the frame's once-per-key flag). Called for the first Bxdf batch of every consumer.
void noteChannelsWithoutShader(CShadingContext &context);

class CTreeCapture : public openrender::shading::IClosureConsumer {
    public:
        CTreeCapture(CTreeField &field, int key, openrender::shading::IClosureConsumer *delegate) : field_(field), key_(key), delegate_(delegate) {}

        bool wantsOutput() const override { return true; }
        bool defersAtmosphere(const openrender::shading::ShaderGlobals &g) const override { return g.shape == openrender::shading::BatchShape::Grid && g.rayType == openrender::shading::RayType::Camera; }
        void consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) override;

    private:
        CTreeField &field_;
        int key_;
        openrender::shading::IClosureConsumer *delegate_;
};

#endif
