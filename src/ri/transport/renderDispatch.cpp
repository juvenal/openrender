/**
 * Project: openRender
 *
 * File: renderDispatch.cpp
 *
 * Description:
 *   See renderDispatch.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "transport/renderDispatch.h"

#include <cstddef>
#include <vector>

#include "common/diagnostics.h"

bool integratorCanRender(const OrIntegratorTable *table) {
    if (table == nullptr)
        return false;
    // a 2.0.0 table ends at `finish`: the bytes behind its size are not its own
    if (table->header.structSize < offsetof(OrIntegratorTable, render) + sizeof(table->render))
        return false;
    return table->render != nullptr;
}

OrStatus integratorRender(const OrIntegratorTable *table, OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work, SRenderFailureReport &report) {
    if (!integratorCanRender(table))
        return OR_STATUS_UNSUPPORTED;

    const OrStatus status = table->render(instance, host, work);
    if (status == OR_STATUS_OK)
        return status;

    // The integrator failed: black with opacity Os for the whole batch, then one report per frame
    if (work != nullptr && work->film != nullptr && work->film->writeSamples != nullptr && work->n > 0 && work->Os != nullptr) {
        const std::vector<float> black(static_cast<size_t>(work->n) * 3, 0.0f);
        work->film->writeSamples(work->film->context, 0, work->n, black.data(), work->Os);
    }
    if (!report.reported.exchange(true, std::memory_order_acq_rel))
        error(CODE_BUG, "Integrator \"%s\" failed to render a batch of visibility samples (status %d): the batch is black with the surface's opacity\n", table->name != nullptr ? table->name : "(unnamed)",
              static_cast<int>(status));
    return status;
}
