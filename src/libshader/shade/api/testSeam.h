/**
 * Project: openRender
 *
 * File: api/testSeam.h
 *
 * Description:
 *   The white-box seam of tests/rslshade (spec 052, Phase 5): what the first public surface leaves out and the tests need. Not installed, and
 *   not part of the API: a test that includes it links libRSLShade_internal. It names these (api/internal.h and api/objects.cpp define them):
 *
 *     openrender::rsls::internal::sessionSettings(session)   what a session kept of the structs it was given
 *     openrender::rsls::internal::CCallScope                 the per-call capture every public entry constructs
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_API_TESTSEAM_H
#define RSLSHADE_API_TESTSEAM_H

#include "api/handles.h"
#include "api/internal.h"

namespace openrender::rsls::internal {
    // The number of retired instance addresses the session's engine holds (api/objects.h: SEngine::retired), and its bound
    size_t retiredAddressCount(OrRslsSession *session);
    constexpr size_t kMaxRetiredAddressesSeam = 256;
    // The object a session HANDLE names (handles are opaque values, not addresses: api/handles.h); nullptr when it is not live. For the white-box tests that make a
    // CCallScope on a session they created through the public API.
    inline OrRslsSession *sessionObject(OrRslsSession *handle) { return resolve(handle); }
} // namespace openrender::rsls::internal

#endif
