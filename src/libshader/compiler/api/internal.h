/**
 * Project: openRender
 *
 * File: api/internal.h
 *
 * Description:
 *   The objects behind the opaque handles of RSLCompile.h (spec 043): the session, its owned copy of the options, and the
 *   result. Internal: not installed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_INTERNAL_H
#define RSLCOMPILE_API_INTERNAL_H

#include <cstdint>
#include <string>
#include <vector>

#include "api/diagnostics.h"
#include "api/metadata.h"
#include "public/RSLCompile.h"

struct IRModule;

namespace rslcapi {

    // An owned copy of OrRslcOptions: the strings and arrays are the session's, never the caller's.
    struct SOptions {
            std::vector<std::string> includeDirs, defines, shadeopDirs;
            OrRslcLanguage language = OR_RSLC_LANGUAGE_AUTO;
            OrRslcFormat format = OR_RSLC_FORMAT_NONE;
            uint32_t flags = 0;
            uint32_t maxStoredDiagnostics = 0;
    };

    // Copies a caller's options (reading no byte past its structSize) and validates them (data-model "Options"). Returns
    // OR_STATUS_OK, or the status to answer with and a message for the usage record.
    OrStatus copyOptions(const OrRslcOptions *in, SOptions &out, std::string &message);

    // The API versions this library supports: one MAJOR, this header's.
    extern const uint32_t kSupportedApiVersions[1];

    // True when this image can produce .slo (RSLCOMPILE_WITH_SLO, api/formats.cpp: 1 in the shared library, 0 in the static archive).
    bool sloAvailable();

    // Emits the .slo bitcode of the IR module a compile retained (CScriptContext::emitJIT) into `bitcode`; the emitter's messages become records of
    // `sink` (category emit; the IR dump of OR_RSLC_FLAG_DUMP_IR, category internal). False when the emitter fails.
    bool emitSlo(const IRModule &module, const std::string &shaderName, bool dumpIR, std::string &bitcode, IDiagSink &sink);

    // The metadata the .slo reader reports for the module emitSlo wrote: from the module's own parameter list, its version and its used-parameters mask.
    // False in an image without the .slo emitter.
    bool describeSlo(const IRModule &module, const std::string &shaderName, openrender::shading::ShaderMetadata &out);

} // namespace rslcapi

struct OrRslcSession {
        uint32_t apiVersion = 0;
        OrRslcDiagnosticFn callback = nullptr;
        void *callbackUser = nullptr;
        rslcapi::SOptions defaults;
        rslcapi::CCollector *active = nullptr; // the collector of the compile in progress, for the nested-call refusal
};

struct OrRslcResult {
        OrStatus status = OR_STATUS_ERROR;
        OrRslcAbort aborted = OR_RSLC_ABORT_NONE;
        std::vector<uint8_t> object;
        std::string shaderName;
        OrRslcShaderType shaderType = OR_RSLC_SHADER_NONE;
        OrRslcFormat format = OR_RSLC_FORMAT_NONE;
        OrRslcLanguage language = OR_RSLC_LANGUAGE_AUTO;
        int32_t hasJitEntry = 0;
        uint32_t errors = 0, warnings = 0, dropped = 0, preprocessErrors = 0;
        std::vector<rslcapi::SDiagRecord> diagnostics;
        bool hasMetadata = false;                    // set when an object was produced (the metadata is then the reader's view of it)
        openrender::shading::ShaderMetadata metadata; // the C mirror's strings and arrays point into this
        std::vector<std::vector<const char *>> defaultStringViews; // one per parameter: the pointers orRslcResultParameter hands out
};

#endif
