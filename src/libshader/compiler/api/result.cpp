/**
 * Project: openRender
 *
 * File: api/result.cpp
 *
 * Description:
 *   The result accessors of the compiler C API (spec 043, FR-007, FR-017): everything a compile produced, valid until
 *   orRslcResultRelease. Metadata arrives in Phase 5.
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

extern "C" {

OR_RSLC_API OrStatus orRslcResultStatus(const OrRslcResult *result) {
    return result != nullptr ? result->status : OR_STATUS_BAD_ARGUMENT;
}

OR_RSLC_API OrRslcAbort orRslcResultAborted(const OrRslcResult *result) {
    return result != nullptr ? result->aborted : OR_RSLC_ABORT_NONE;
}

OR_RSLC_API OrStatus orRslcResultObject(const OrRslcResult *result, const void **data, size_t *size) {
    if (result == nullptr || data == nullptr || size == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *data = result->object.empty() ? nullptr : result->object.data();
    *size = result->object.size();
    return result->object.empty() ? OR_STATUS_ERROR : OR_STATUS_OK;
}

OR_RSLC_API const char *orRslcResultShaderName(const OrRslcResult *result) {
    return result != nullptr ? result->shaderName.c_str() : "";
}

OR_RSLC_API OrRslcShaderType orRslcResultShaderType(const OrRslcResult *result) {
    return result != nullptr ? result->shaderType : OR_RSLC_SHADER_NONE;
}

OR_RSLC_API OrRslcFormat orRslcResultFormat(const OrRslcResult *result) {
    return result != nullptr ? result->format : OR_RSLC_FORMAT_NONE;
}

OR_RSLC_API OrRslcLanguage orRslcResultLanguage(const OrRslcResult *result) {
    return result != nullptr ? result->language : OR_RSLC_LANGUAGE_AUTO;
}

OR_RSLC_API int32_t orRslcResultHasJitEntry(const OrRslcResult *result) {
    return result != nullptr ? result->hasJitEntry : 0;
}

OR_RSLC_API void orRslcResultCounts(const OrRslcResult *result, uint32_t *errors, uint32_t *warnings, uint32_t *droppedDiagnostics) {
    if (errors != nullptr)
        *errors = result != nullptr ? result->errors : 0;
    if (warnings != nullptr)
        *warnings = result != nullptr ? result->warnings : 0;
    if (droppedDiagnostics != nullptr)
        *droppedDiagnostics = result != nullptr ? result->dropped : 0;
}

OR_RSLC_API uint32_t orRslcResultPreprocessErrors(const OrRslcResult *result) {
    return result != nullptr ? result->preprocessErrors : 0;
}

OR_RSLC_API size_t orRslcResultDiagnosticCount(const OrRslcResult *result) {
    return result != nullptr ? result->diagnostics.size() : 0;
}

OR_RSLC_API OrStatus orRslcResultDiagnostic(const OrRslcResult *result, size_t index, OrRslcDiagnostic *out) {
    if (result == nullptr || out == nullptr || out->structSize == 0 || index >= result->diagnostics.size())
        return OR_STATUS_BAD_ARGUMENT;
    const rslcapi::SDiagRecord &r = result->diagnostics[index];
    OrRslcDiagnostic d{};
    d.structSize = sizeof(d);
    d.severity = r.severity;
    d.category = r.category;
    d.stream = r.stream;
    d.sourceName = r.sourceName.c_str();
    d.line = r.line;
    d.column = 0;
    d.message = r.message.c_str();
    d.text = r.text.c_str();
    const uint32_t n = out->structSize < sizeof(d) ? out->structSize : (uint32_t)sizeof(d);
    std::memcpy(out, &d, n);
    return OR_STATUS_OK;
}

OR_RSLC_API OrStatus orRslcFormatDiagnostic(const OrRslcDiagnostic *diagnostic, char *buffer, size_t capacity, size_t *needed) {
    if (diagnostic == nullptr || diagnostic->text == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    const size_t length = std::strlen(diagnostic->text) + 1;
    if (needed != nullptr)
        *needed = length;
    if (buffer != nullptr && capacity > 0) {
        const size_t n = length <= capacity ? length : capacity;
        std::memcpy(buffer, diagnostic->text, n);
        buffer[n - 1] = '\0';
    }
    return OR_STATUS_OK;
}

// Compile-time metadata arrives with Phase 5; until then no result carries any.
OR_RSLC_API OrStatus orRslcResultMetadata(const OrRslcResult *result, OrRslcShaderMetadata *out) {
    if (result == nullptr || out == nullptr || out->structSize == 0)
        return OR_STATUS_BAD_ARGUMENT;
    out->status = OR_RSLC_METADATA_NO_SHADER;
    return OR_STATUS_UNSUPPORTED;
}

OR_RSLC_API OrStatus orRslcResultParameter(const OrRslcResult *result, size_t index, OrRslcParameter *out) {
    (void)index;
    return (result == nullptr || out == nullptr) ? OR_STATUS_BAD_ARGUMENT : OR_STATUS_UNSUPPORTED;
}

OR_RSLC_API OrStatus orRslcResultLocal(const OrRslcResult *result, size_t index, OrRslcParameter *out) {
    (void)index;
    return (result == nullptr || out == nullptr) ? OR_STATUS_BAD_ARGUMENT : OR_STATUS_UNSUPPORTED;
}

OR_RSLC_API void orRslcResultRelease(OrRslcResult *result) {
    delete result;
}

} // extern "C"
