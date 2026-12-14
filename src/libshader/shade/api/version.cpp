/**
 * Project: openRender
 *
 * File: api/version.cpp
 *
 * Description:
 *   orRslsApiVersion (spec 052, FR-006): the interface version of the C API, from the header's own macro, which the history table in the header is the single source of.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "RSLShade.h"

extern "C" {

OR_RSLS_API uint32_t orRslsApiVersion(void) {
    return OR_RSLS_API_VERSION;
}

} // extern "C"
