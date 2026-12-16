/**
 * Project: openRender
 *
 * File: transportServicesImpl.h
 *
 * Description:
 *   The renderer core's implementation of the integrator's transport services (spec 042, FR-051, contracts/integrator-abi-2.1.md): the OrTransportServices table
 *   bound to the shading context of the calling render thread. A hider that runs an integrator's `render` makes one STransportCall for its own context, puts its
 *   address in the OrTransportHost's `call` and hands the host to the integrator; every function of the table takes it first. Every array a function writes is the
 *   caller's. The call keeps the one thing the caller's arrays cannot hold, the eligible lights of the latest eligibleLights call (a classic light's run is
 *   stored in them), under the token the caller's list carries, the sample-point scopes the integrator opened (closed on every exit, the destructor included) and the
 *   shaded object a scope of OR_WORK_OPEN_SCOPE work is opened for. The table itself is one constant for the process.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RENDERER_TRANSPORTSERVICESIMPL_H
#define RENDERER_TRANSPORTSERVICESIMPL_H

#include <memory>
#include <vector>

#include "libshader/lights/lightService.h"
#include "libshader/shading/serviceTypes.h"
#include "hiders/transportCalls.h"
#include "libshader/shading/shading.h"
#include "transport/renderDispatch.h"
#include "transport/transportServices.h"

class CAttributes;
class CSurface;

struct STransportCall {
        explicit STransportCall(CShadingContext &c) : context(&c) {}
        STransportCall(const STransportCall &) = delete;
        STransportCall &operator=(const STransportCall &) = delete;

        CShadingContext *context;

        // The shaded object an OR_WORK_OPEN_SCOPE batch is opened for: set by the hider before it calls render (the work carries only an opaque handle)
        const CSurface *surface = nullptr;
        openrender::shading::ObjectHandle handle;
        const CAttributes *attributes = nullptr;

        // ---- private to the services (the answers' storage and the open scopes), public so the table's functions in the .cpp reach them without friends
        std::vector<std::unique_ptr<CShadingContext::SamplePointScope>> scopes;
        openrender::shading::EligibleLights eligible;
        uint64_t eligibleToken = 0; // 0: none yet; a new eligibleLights call takes the next one
};

// The table bound to every STransportCall (one constant: never freed)
const OrTransportServices *transportServices();

// The hiders' door to the integrator (spec 042, hiders/transportCalls.h): one object for the frame, shared by every hider thread, that builds an STransportCall over the hider's own
// context for each render. resetFrameTransportCalls() clears the frame's once-per-frame failure report; the core calls it when it hands the object to the hiders.
ITransportCalls *frameTransportCalls();
void resetFrameTransportCalls();
SRenderFailureReport &frameRenderFailureReport(); // the frame's one report, shared with the frame consumer

// FR-021: a Bxdf object with an Interior or Exterior shader bound gets one notice per frame that the shader is not used for its own transport (a warning; the image is what it is without it)
void noteVolumeShaders(CShadingContext &context, const CAttributes *attributes);

#endif
