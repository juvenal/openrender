/**
 * Project: openRender
 *
 * File: api/result.cpp
 *
 * Description:
 *   The result of a call (spec 052, FR-025): its stored records, the count of those dropped, the accessors and the release.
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

#include "api/internal.h"

namespace {

    using openrender::rsls::internal::kResultMagic;

    bool valid(const OrRslsResult *r) {
        return r != nullptr && r->magic == kResultMagic;
    }

} // namespace

extern "C" {

OR_RSLS_API size_t orRslsResultDiagnosticCount(const OrRslsResult *r) {
    return valid(r) ? r->stored.size() : 0;
}

OR_RSLS_API OrStatus orRslsResultDiagnostic(const OrRslsResult *r, size_t index, OrRslsDiagnostic *out) {
    if (!valid(r) || out == nullptr || out->structSize == 0 || index >= r->stored.size())
        return OR_STATUS_BAD_ARGUMENT;
    const openrender::rsls::internal::SStoredRecord &rec = r->stored[index];
    OrRslsDiagnostic d;
    std::memset(&d, 0, sizeof(d));
    d.structSize = sizeof(d);
    d.severity = rec.severity;
    d.category = rec.category;
    d.engineCode = rec.engineCode;
    d.object = rec.object.c_str();
    d.message = rec.message.c_str();
    // min(structSize, sizeof) bytes, and the caller's structSize is left as the caller wrote it
    const uint32_t callerSize = out->structSize;
    const size_t n = callerSize < sizeof(d) ? callerSize : sizeof(d);
    std::memcpy(out, &d, n);
    out->structSize = callerSize;
    return OR_STATUS_OK;
}

OR_RSLS_API size_t orRslsResultDroppedCount(const OrRslsResult *r) {
    return valid(r) ? r->dropped : 0;
}

OR_RSLS_API void orRslsResultRelease(OrRslsResult *r) {
    if (!valid(r))
        return;
    r->magic = 0;
    delete r;
}

} // extern "C"
