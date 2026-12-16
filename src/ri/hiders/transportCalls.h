/**
 * Project: openRender
 *
 * File: transportCalls.h
 *
 * Description:
 *   How a hider hands a batch of visibility samples to its frame's integrator without naming the renderer core (spec 042, FR-051, contracts/integrator-abi-2.1.md): the
 *   renderer core implements this interface over its transport services (render/transportServicesImpl.cpp) and installs it on every hider with CHider::attachTransport(), the
 *   pattern of IObjectSink and of the services the core hands Shading. One call is one OrRenderWork rendered for one shaded object on the hider's own context: the
 *   implementation builds the per-call context (STransportCall) bound to `context`, `surface` and `attributes`, hands the integrator the host and the work, and reports a
 *   failure once per frame (the batch is then written black with the work's Os, renderDispatch.h). No renderer-core symbol here.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORTCALLS_H
#define TRANSPORTCALLS_H

#include "libshader/shading/serviceTypes.h"
#include "transport/integratorAbi.h"
#include "transport/transportServices.h"

class CAttributes;
class CShadingContext;
class CSurface;

class ITransportCalls {
    public:
        virtual ~ITransportCalls() = default;

        // Render `work` through `table` for the shaded object (`surface`, `handle`, `attributes`; they are what an OR_WORK_OPEN_SCOPE scope is opened for). OR_STATUS_OK, or the
        // integrator's failure (the batch already written black with Os and the one report of the frame made).
        virtual OrStatus render(CShadingContext &context, const OrIntegratorTable *table, OrIntegratorInstance *instance, const CSurface *surface, openrender::shading::ObjectHandle handle,
                                const CAttributes *attributes, const OrRenderWork &work) = 0;
};

#endif
