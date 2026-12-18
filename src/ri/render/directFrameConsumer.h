/**
 * Project: openRender
 *
 * File: directFrameConsumer.h
 *
 * Description:
 *   The frame consumer of the direct integrator (spec 042, FR-050, contracts/consumer-and-scope.md section 3): the closure consumer the renderer core installs for a frame whose
 *   integrator renders, so that every Bxdf batch no hider captured for deferred lighting is lit in place, in the state of its own shade() call (OR_WORK_IN_STATE), through the
 *   integrator's `render`. These are the per-hit shades (the raytrace hider's `hits` path and its fallbacks, secondary hits, points) and a pass that no capture owns.
 *   A camera Grid batch that reaches it is a defect (a hider that should have armed a capture did not): it is refused, every point black with the opacity Os, with one CODE_BUG
 *   error per frame whose text contains "unarmed". For a batch whose ray is the camera's, the incident direction is rebuilt from P (the camera-space position under a perspective
 *   projection, the view axis under an orthographic one) and never taken from the lens ray, so wo does not depend on where on the lens the ray left (FR-030, D20).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERER_DIRECTFRAMECONSUMER_H
#define RENDERER_DIRECTFRAMECONSUMER_H

#include <atomic>

#include "libshader/closures/closureConsumer.h"
#include "transport/integratorAbi.h"

class CDirectFrameConsumer : public openrender::shading::IClosureConsumer {
    public:
        CDirectFrameConsumer(const OrIntegratorTable *table, OrIntegratorInstance *instance) : table_(table), instance_(instance) {}

        bool wantsOutput() const override { return true; }
        void consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) override;

    private:
        const OrIntegratorTable *table_;
        OrIntegratorInstance *instance_;
        std::atomic<bool> unarmedReported_{false}; // this consumer's own, never the closure frame's: it must report in a session with no frame too
};

#endif
