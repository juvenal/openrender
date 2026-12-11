/**
 * Project: openRender
 *
 * File: api/capabilities.cpp
 *
 * Description:
 *   orRslsCapabilities (spec 052, FR-009): what this build of the library can do, reported before a caller tries.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstring>

#include "RSLShade.h"

extern "C" {

OR_RSLS_API OrStatus orRslsCapabilities(OrRslsCapabilities *out) {
    if (out == nullptr || out->structSize == 0)
        return OR_STATUS_BAD_ARGUMENT;
    OrRslsCapabilities c;
    std::memset(&c, 0, sizeof(c));
    c.structSize = sizeof(c);
    c.apiVersion = OR_RSLS_API_VERSION;
    c.formats = OR_RSLS_FORMAT_RSLO;
#ifdef RSLSHADE_WITH_SLO
    c.formats |= OR_RSLS_FORMAT_SLO;
    c.hasJit = 1;
#else
    c.hasJit = 0;
#endif
    c.shaderTypes = OR_RSLS_TYPE_SURFACE | OR_RSLS_TYPE_DISPLACEMENT | OR_RSLS_TYPE_LIGHT;
    c.batchShapes = OR_RSLS_SHAPE_GRID | OR_RSLS_SHAPE_POINTS;
    c.features = 0; // 1.0 offers none of the reserved features
    c.maxGridSizeLimit = 100000;
    c.defaultMaxGridSize = 256;
    // min(structSize, sizeof) bytes, and the caller's structSize is left as the caller wrote it
    const uint32_t callerSize = out->structSize;
    const size_t n = callerSize < sizeof(c) ? callerSize : sizeof(c);
    std::memcpy(out, &c, n);
    out->structSize = callerSize;
    return OR_STATUS_OK;
}

} // extern "C"
