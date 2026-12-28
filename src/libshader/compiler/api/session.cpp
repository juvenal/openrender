/**
 * Project: openRender
 *
 * File: api/session.cpp
 *
 * Description:
 *   The session, the capabilities and the version check of the compiler C API (spec 043, FR-005 to FR-009). The version
 *   question is asked through checkPluginVersion's quiet overload: the library prints nothing, the caller's callback receives
 *   the record.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <string>

#include "api/diagnostics.h"
#include "api/internal.h"
#include "common/pluginAbi.h"

namespace rslcapi {

    const uint32_t kSupportedApiVersions[1] = {OR_RSLC_API_VERSION};

    namespace {

        std::string describe(uint32_t v) {
            return std::to_string(OR_ABI_MAJOR(v)) + "." + std::to_string(OR_ABI_MINOR(v)) + "." + std::to_string(OR_ABI_PATCH(v));
        }

        // Reads a caller's struct of `sizeof(T)` bytes at most: never a byte past its structSize. The caller's structSize is its
        // own first member.
        template <typename T> bool readStruct(const T *in, T &out) {
            if (in == nullptr || in->structSize == 0)
                return false;
            std::memset(&out, 0, sizeof(T));
            std::memcpy(&out, in, in->structSize < sizeof(T) ? in->structSize : sizeof(T));
            out.structSize = (uint32_t)(in->structSize < sizeof(T) ? in->structSize : sizeof(T));
            return true;
        }

        bool copyStrings(const char *const *array, size_t count, std::vector<std::string> &out, bool allowEmpty, std::string &message, const char *what) {
            if (count != 0 && array == nullptr) {
                message = std::string(what) + " has a count but no array";
                return false;
            }
            for (size_t i = 0; i < count; ++i) {
                if (array[i] == nullptr || (!allowEmpty && array[i][0] == '\0')) {
                    message = std::string(what) + " has an empty entry";
                    return false;
                }
                out.emplace_back(array[i]);
            }
            return true;
        }

    } // namespace

    OrStatus copyOptions(const OrRslcOptions *in, SOptions &out, std::string &message) {
        out = SOptions();
        if (in == nullptr)
            return OR_STATUS_OK;
        OrRslcOptions o;
        if (!readStruct(in, o)) {
            message = "OrRslcOptions.structSize is 0";
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (o.reserved0 != nullptr) {
            message = "OrRslcOptions.reserved0 must be NULL";
            return OR_STATUS_BAD_ARGUMENT;
        }
        if ((o.flags & ~(OR_RSLC_FLAG_RESOLUTION_INFO | OR_RSLC_FLAG_DUMP_IR)) != 0) {
            message = "OrRslcOptions.flags has bits this library does not know";
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (o.language != OR_RSLC_LANGUAGE_AUTO && o.language != OR_RSLC_LANGUAGE_RSL1 && o.language != OR_RSLC_LANGUAGE_RSL2) {
            message = "OrRslcOptions.language is not a language level";
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (!copyStrings(o.includeDirs, o.numIncludeDirs, out.includeDirs, false, message, "OrRslcOptions.includeDirs") ||
            !copyStrings(o.defines, o.numDefines, out.defines, false, message, "OrRslcOptions.defines") ||
            !copyStrings(o.shadeopDirs, o.numShadeopDirs, out.shadeopDirs, false, message, "OrRslcOptions.shadeopDirs"))
            return OR_STATUS_BAD_ARGUMENT;
        for (const std::string &d : out.defines) {
            if (d[0] == '=') {
                message = "OrRslcOptions.defines has an entry with no symbol";
                return OR_STATUS_BAD_ARGUMENT;
            }
        }
        out.language = o.language;
        out.format = o.format; // an unknown format is UNSUPPORTED at compile time, with a record
        out.flags = o.flags;
        out.maxStoredDiagnostics = o.maxStoredDiagnostics;
        return OR_STATUS_OK;
    }

} // namespace rslcapi

extern "C" {

OR_RSLC_API uint32_t orRslcApiVersion(void) {
    return OR_RSLC_API_VERSION;
}

OR_RSLC_API OrStatus orRslcCapabilities(OrRslcCapabilities *out) {
    if (out == nullptr || out->structSize == 0)
        return OR_STATUS_BAD_ARGUMENT;
    OrRslcCapabilities c{};
    c.structSize = sizeof(OrRslcCapabilities);
    c.apiVersion = OR_RSLC_API_VERSION;
    c.formats = 1u << OR_RSLC_FORMAT_RSLO;
    if (rslcapi::sloAvailable())
        c.formats |= 1u << OR_RSLC_FORMAT_SLO;
    c.compilableLanguages = (1u << OR_RSLC_LANGUAGE_RSL1) | (1u << OR_RSLC_LANGUAGE_RSL2); // RSL 2.0 compiles since spec 044, Phase 11 (layer 1)
    c.detectableLanguages = (1u << OR_RSLC_LANGUAGE_RSL1) | (1u << OR_RSLC_LANGUAGE_RSL2);
    c.hasLLVM = rslcapi::sloAvailable() ? 1 : 0;
    c.rsl2Layers = 1u; // layer 1 (structs and resizable arrays): every construct of it compiles to .rslo and, with LLVM, to .slo (formats says which)
    const uint32_t n = out->structSize < sizeof(c) ? out->structSize : (uint32_t)sizeof(c);
    std::memcpy(out, &c, n);
    out->structSize = n == sizeof(c) ? c.structSize : out->structSize;
    return OR_STATUS_OK;
}

OR_RSLC_API OrStatus orRslcSessionCreate(const OrRslcSessionDesc *desc, OrRslcSession **out) {
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    if (desc == nullptr || desc->structSize == 0)
        return OR_STATUS_BAD_ARGUMENT;
    OrRslcSessionDesc d{};
    std::memcpy(&d, desc, desc->structSize < sizeof(d) ? desc->structSize : sizeof(d));
    if (d.apiVersion == 0)
        return OR_STATUS_BAD_ARGUMENT;

    // the version question, through the one routine, quietly: the caller's callback gets the record
    static const SPluginFamily family = {"rslcompile", "orRslcApiVersion", OR_RSLC_API_VERSION, rslcapi::kSupportedApiVersions, 1, false};
    const SPluginVersionVerdict verdict = checkPluginVersion(family, d.apiVersion, EPluginReport::Quiet);
    auto tell = [&](OrRslcSeverity severity, const std::string &message) {
        if (d.callback == nullptr)
            return;
        rslcapi::SDiagRecord r = rslcapi::apiRecord(severity, OR_RSLC_CATEGORY_USAGE, message);
        OrRslcDiagnostic diag{};
        diag.structSize = sizeof(diag);
        diag.severity = r.severity;
        diag.category = r.category;
        diag.stream = r.stream;
        diag.sourceName = "";
        diag.message = r.message.c_str();
        diag.text = r.text.c_str();
        d.callback(d.callbackUser, &diag);
    };
    if (verdict.verdict == EPluginVerdict::Reject) {
        tell(OR_RSLC_SEVERITY_ERROR, "the compiler API version " + rslcapi::describe(d.apiVersion) + " the caller was built against is not supported by this library (API version " +
                                         rslcapi::describe(OR_RSLC_API_VERSION) + ", supported major version: " + std::to_string(OR_ABI_MAJOR(OR_RSLC_API_VERSION)) + ")");
        return OR_STATUS_VERSION;
    }
    if (verdict.verdict == EPluginVerdict::AcceptNewerMinor) {
        tell(OR_RSLC_SEVERITY_WARNING, "the compiler API version " + rslcapi::describe(d.apiVersion) + " the caller was built against is newer than this library's " +
                                           rslcapi::describe(OR_RSLC_API_VERSION) + ": some features of the caller may be unavailable");
    }

    try {
        std::unique_ptr<OrRslcSession> s(new OrRslcSession());
        s->apiVersion = d.apiVersion;
        s->callback = d.callback;
        s->callbackUser = d.callbackUser;
        std::string message;
        const OrStatus st = rslcapi::copyOptions(d.defaults, s->defaults, message);
        if (st != OR_STATUS_OK) {
            tell(OR_RSLC_SEVERITY_ERROR, message);
            return st;
        }
        *out = s.release();
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLC_API void orRslcSessionDestroy(OrRslcSession *session) {
    delete session;
}

} // extern "C"
