/**
 * Project: openRender
 *
 * File: renderDispatch.h
 *
 * Description:
 *   How a hider hands a batch of visibility samples to an integrator (spec 042, contracts/integrator-abi-2.1.md, "The table"): whether a table can be
 *   given work at all, and what happens to a batch whose render fails. Transport domain, strict C++20, includes only its own headers.
 *
 *   integratorCanRender: the table's structSize covers the `render` slot and the pointer is not NULL. A 2.0.0 table (its structSize ends at `finish`)
 *   and `classic` (render NULL) are never given work: the hiders take the classic path for every object.
 *
 *   integratorRender: calls render. A status other than OR_STATUS_OK is a failure of the integrator, not of the scene: the batch is written black with
 *   opacity Os through the work's film, so every sample is written exactly once, and one CODE_BUG per frame is reported through the SRenderFailureReport
 *   the frame owns (the first failure of the frame reports it, whichever thread it is on). A table that cannot render is not called, nothing is written
 *   and OR_STATUS_UNSUPPORTED is returned.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORT_RENDERDISPATCH_H
#define TRANSPORT_RENDERDISPATCH_H

#include <atomic>

#include "transport/integratorAbi.h"
#include "transport/transportServices.h"

// The once-per-frame record of a failing render; one per frame, owned by whoever owns the frame's transport
struct SRenderFailureReport {
        std::atomic<bool> reported{false};
};

bool integratorCanRender(const OrIntegratorTable *table);

OrStatus integratorRender(const OrIntegratorTable *table, OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work, SRenderFailureReport &report);

#endif
