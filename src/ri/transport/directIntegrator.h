/**
 * Project: openRender
 *
 * File: directIntegrator.h
 *
 * Description:
 *   The `direct` integrator (spec 042, FR-010 to FR-016, FR-034, FR-035; research R4): direct lighting of the closure trees a hider hands it as
 *   visibility samples. It requires the capabilities light-sampling, ray-occlusion and surface-closures and uses only what the transport services
 *   of transportServices.h give it: no hider, no Scene Interface, no renderer-core file (FR-004) and no per-point state of its own. It is registered
 *   as a built-in integrator by registerBuiltinIntegrators().
 *
 *   One parameter, "int lightsamples" (default 1): the light samples taken from each non-delta light per visibility sample. A value below 1 is not
 *   accepted (the host reports it as it reports every parameter an integrator does not define). Any other parameter is not defined.
 *
 *   The counters of the lifecycle are for tests only.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORT_DIRECTINTEGRATOR_H
#define TRANSPORT_DIRECTINTEGRATOR_H

#include <cstdint>

#include "transport/integratorAbi.h"

const OrIntegratorTable *orIntegratorTableDirect();

struct SDirectLifecycleCounts {
        uint64_t create;
        uint64_t configure;
        uint64_t prepare;
        uint64_t render;
        uint64_t finish;
        uint64_t destroy;
};

// A snapshot of the counters. Used only by tests.
SDirectLifecycleCounts transportDirectLifecycleCounts();

#endif
