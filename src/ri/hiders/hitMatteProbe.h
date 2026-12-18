/**
 * Project: openRender
 *
 * File: hitMatteProbe.h
 *
 * Description:
 *   The per-hit matte probe (spec 042, Phase 9, the maintainer's decision of 2026-12-16; research R7's M7): the closure consumer CHider::shadeCameraHits puts in front of the frame's
 *   own for the length of one per-hit camera shading call under an integrator that renders. It forwards every call to that consumer unchanged (the lit colour and opacity are the
 *   frame consumer's), and afterwards says, per camera hit, whether the hit's tree is a full holdout (closureTreeHoldout >= 1): it writes CRay::matteCell, which
 *   CPrimaryBundle::postShade reads as it reads the cell path's (CCellShader::shadeHits). A full-holdout hit is then composited as the Matte attribute composites it: no radiance and
 *   the opacity of the object, the same as the cell path, so `camerahits` `hits` and `cells` agree.
 *   A batch that is not a camera hit's (a ray the shading call itself spawned, a grid) is forwarded and not looked at. No renderer-core symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef HITMATTEPROBE_H
#define HITMATTEPROBE_H

#include "core/ray.h"
#include "libshader/closures/closureConsumer.h"
#include "libshader/closures/closureTree.h"

class CHitMatteProbe : public openrender::shading::IClosureConsumer {
    public:
        CHitMatteProbe(openrender::shading::IClosureConsumer *delegate, CRay **rays, int numRays) : delegate_(delegate), rays_(rays), numRays_(numRays) {}

        bool wantsOutput() const override { return delegate_->wantsOutput(); }
        bool defersAtmosphere(const openrender::shading::ShaderGlobals &g) const override { return delegate_->defersAtmosphere(g); }
        void consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) override {
            delegate_->consume(context, batch);
            // The camera hits of the call are the batch's real points, in ray order; a batch of anything else is not ours
            if (batch.rayType != openrender::shading::RayType::Camera || batch.shape == openrender::shading::BatchShape::Grid || batch.trees == nullptr)
                return;
            for (int i = 0; i < batch.numPoints && next_ + i < numRays_; ++i)
                if (batch.trees[i] != nullptr && openrender::shading::closureTreeHoldout(batch.trees[i]) >= 1.0f)
                    rays_[next_ + i]->matteCell = true;
            next_ += batch.numPoints;
        }

    private:
        openrender::shading::IClosureConsumer *delegate_;
        CRay **rays_;
        int numRays_;
        int next_ = 0; // the ray the next batch's first point belongs to (one batch per call today; kept in step if a call delivers more)
};

#endif
