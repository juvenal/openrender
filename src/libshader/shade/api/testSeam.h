/**
 * Project: openRender
 *
 * File: api/testSeam.h
 *
 * Description:
 *   The white-box seam of tests/rslshade (spec 052, Phase 5): what the first public surface leaves out and the tests need. Not installed, and
 *   not part of the API: a test that includes it links libRSLShade_internal. It names two things (api/internal.h defines them):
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

#include "api/internal.h"

#endif
