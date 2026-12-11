/**
 * Project: openRender
 *
 * File: api/session.cpp
 *
 * Description:
 *   The session of the C API (spec 052, FR-006, FR-007, FR-037, data-model.md "Session"): creation with its version check (through
 *   checkPluginVersion's quiet overload: no second check is written), the copies of the caller's structs, the limits, and the process-wide
 *   set-up that a program with no renderer needs and nothing else does: the engine's hook table, the private declarations of Graphics State and
 *   a reference on the arena. All of it is taken under one library-private process mutex that is never held across a host callback, and given
 *   back when the session object is freed (the last child released), not when it is destroyed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <climits>
#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <string>

#include "api/handles.h"
#include "api/internal.h"
#include "common/global.h"
#include "common/memory.h"
#include "common/pluginAbi.h"
#include "declarations.h"
#include "shaderParameterHooks.h"
#include "shaderParameters.h"

namespace openrender::rsls::internal {

    namespace {

        std::mutex &processMutex() {
            static std::mutex mutex;
            return mutex;
        }

        std::string describe(uint32_t v) {
            return std::to_string(OR_ABI_MAJOR(v)) + "." + std::to_string(OR_ABI_MINOR(v)) + "." + std::to_string(OR_ABI_PATCH(v));
        }

        // What the library needs once per process, and once per live session: the engine's hook table (the library's own copy of the State
        // sources reaches the shader parameters through it), Graphics State's declared variables and a reference on the arena. A program
        // with a renderer has these from RiBegin; the library takes them for itself and gives them back with the last session.
        void acquireProcessState() {
            std::lock_guard<std::mutex> lock(processMutex());
            static std::once_flag hooks;
            std::call_once(hooks, [] { installShaderParameterHooks(&libshader::shaderParameterHooks()); });
            CDeclarations::acquire();
            globalArena.init();
        }

        void releaseProcessState() {
            std::lock_guard<std::mutex> lock(processMutex());
            globalArena.tini();
            CDeclarations::release();
        }

        OrRslsPreviewSettings defaultPreview() {
            OrRslsPreviewSettings p;
            std::memset(&p, 0, sizeof(p));
            p.structSize = sizeof(p);
            p.shutterOpen = 0.0f;
            p.shutterClose = 1.0f;
            p.perspective = 1;
            p.imagePlane = 1.0f;
            p.dxdPixel = 1.0f / 256.0f;
            p.clipNear = C_EPSILON;
            p.clipFar = C_INFINITY;
            for (int i = 0; i < 3; ++i) {
                p.worldBmin[i] = -1.0f;
                p.worldBmax[i] = 1.0f;
            }
            return p;
        }

    } // namespace

    const SSessionSettings &sessionSettings(const OrRslsSession *handle) {
        // the seam of api/testSeam.h and the tests take the handle the caller has; a handle that is not live reads as the defaults
        static const SSessionSettings none;
        const OrRslsSession *session = resolve(handle);
        return session != nullptr ? session->settings : none;
    }

    void releaseSessionReference(OrRslsSession *session) {
        if (session->references.fetch_sub(1) != 1)
            return;
        const bool held = session->holdsProcessState;
        delete session;
        if (held)
            releaseProcessState();
    }

} // namespace openrender::rsls::internal

extern "C" {

OR_RSLS_API OrStatus orRslsSessionCreate(const OrRslsSessionDesc *desc, OrRslsSession **out, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsSessionCreate"))
            return OR_STATUS_ERROR;
        OrRslsSessionDesc d;
        uint32_t descBytes = 0;
        if (!readStruct(desc, d, descBytes))
            return OR_STATUS_BAD_ARGUMENT; // no callback is known yet: nothing to tell
        // the record goes to the description's own callback; a callback or a count beyond the caller's structSize is absent
        CCallScope scope(d.diagnostic, d.diagnosticUser, d.maxStoredDiagnostics, result, "");
        if (descBytes < offsetof(OrRslsSessionDesc, host)) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.structSize " + std::to_string(desc->structSize) + " cannot hold the apiVersion (8 bytes)");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (d.apiVersion == 0) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.apiVersion is 0: set it to OR_RSLS_API_VERSION");
            return OR_STATUS_BAD_ARGUMENT;
        }

        // the version question, through the one routine, quietly: the caller's callback and result get the record
        static const uint32_t supported[1] = {OR_RSLS_API_VERSION};
        static const SPluginFamily family = {"rslshade", "orRslsApiVersion", OR_RSLS_API_VERSION, supported, 1, false};
        const SPluginVersionVerdict verdict = checkPluginVersion(family, d.apiVersion, EPluginReport::Quiet);
        if (verdict.verdict == EPluginVerdict::Reject) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_VERSION,
                         "the shading runtime API version " + describe(d.apiVersion) + " the caller was built against is not supported by this library (API version " +
                             describe(OR_RSLS_API_VERSION) + ", supported major version: " + std::to_string(OR_ABI_MAJOR(OR_RSLS_API_VERSION)) + ")");
            return OR_STATUS_VERSION;
        }
        if (verdict.verdict == EPluginVerdict::AcceptNewerMinor)
            scope.record(OR_RSLS_WARNING, OR_RSLS_CAT_VERSION,
                         "the shading runtime API version " + describe(d.apiVersion) + " the caller was built against is newer than this library's " +
                             describe(OR_RSLS_API_VERSION) + ": some features of the caller may be unavailable");

        std::unique_ptr<OrRslsSession> s(new OrRslsSession());
        SSessionSettings &set = s->settings;
        s->callback = d.diagnostic;
        s->callbackUser = d.diagnosticUser;

        // the host table: a copy of the bytes the caller's structSize covers, the rest absent
        if (d.host != nullptr) {
            OrRslsHostServices h;
            uint32_t hostBytes = 0;
            if (!readStruct(d.host, h, hostBytes)) {
                scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.host: structSize is " + std::to_string(d.host->structSize) + " (it must hold at least structSize)");
                return OR_STATUS_BAD_ARGUMENT;
            }
            for (size_t i = 0; i < sizeof(h.reservedRays) / sizeof(h.reservedRays[0]); ++i) {
                const size_t end = offsetof(OrRslsHostServices, reservedRays) + (i + 1) * sizeof(void *);
                if (hostBytes >= end && h.reservedRays[i] != nullptr) {
                    scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE,
                                 "OrRslsHostServices.reservedRays[" + std::to_string(i) + "] must be NULL: rays are reserved in this API version");
                    return OR_STATUS_BAD_ARGUMENT;
                }
            }
            set.host = h;
            set.host.structSize = hostBytes;
        }
        else {
            std::memset(&set.host, 0, sizeof(set.host));
        }

        // the preview settings: the documented defaults, overlaid with the bytes the caller's structSize covers
        set.preview = defaultPreview();
        if (d.preview != nullptr) {
            OrRslsPreviewSettings p;
            uint32_t previewBytes = 0;
            if (!readStruct(d.preview, p, previewBytes)) {
                scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE,
                             "OrRslsSessionDesc.preview: structSize is " + std::to_string(d.preview->structSize) + " (it must hold at least structSize)");
                return OR_STATUS_BAD_ARGUMENT;
            }
            std::memcpy(&set.preview, &p, previewBytes);
            set.preview.structSize = sizeof(set.preview);
        }

        if (d.numShadeopDirs != 0 && d.shadeopDirs == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.shadeopDirs has a count but no array");
            return OR_STATUS_BAD_ARGUMENT;
        }
        for (size_t i = 0; i < d.numShadeopDirs; ++i) {
            if (d.shadeopDirs[i] == nullptr) {
                scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.shadeopDirs[" + std::to_string(i) + "] is NULL");
                return OR_STATUS_BAD_ARGUMENT;
            }
            set.shadeopDirs.emplace_back(d.shadeopDirs[i]);
        }

        // the limits (FR-037): 0 is the default, anything else must be in range
        if (d.maxGridSize != 0 && (d.maxGridSize < 128 || d.maxGridSize > 100000)) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsSessionDesc.maxGridSize " + std::to_string(d.maxGridSize) + " is outside 128..100000");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (d.maxConcurrentEvaluations > 256) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE,
                         "OrRslsSessionDesc.maxConcurrentEvaluations " + std::to_string(d.maxConcurrentEvaluations) + " is outside 1..256");
            return OR_STATUS_BAD_ARGUMENT;
        }
        set.maxGridSize = d.maxGridSize == 0 ? 256 : d.maxGridSize;
        set.maxConcurrentEvaluations = d.maxConcurrentEvaluations == 0 ? 8 : d.maxConcurrentEvaluations;
        // the texture system's budget is an int
        set.textureMemory = d.textureMemory > (uint64_t)INT_MAX ? (uint64_t)INT_MAX : d.textureMemory;
        set.seed = d.seed;
        set.maxStoredDiagnostics = d.maxStoredDiagnostics == 0 ? 1000 : d.maxStoredDiagnostics;

        acquireProcessState();
        s->holdsProcessState = true;
        OrRslsSession *handle = makeHandle(s.get());
        if (handle == nullptr) {
            releaseSessionReference(s.release()); // frees the session and gives the process state back
            return OR_STATUS_OUT_OF_MEMORY;
        }
        s.release();
        *out = handle;
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API void orRslsSessionDestroy(OrRslsSession *handle) {
    using namespace openrender::rsls::internal;
    OrRslsSession *s = resolve(handle);
    if (s == nullptr)
        return; // not a live session handle (destroyed already, or never one): nothing to do
    try {
        if (CCallScope::refuseReentry("orRslsSessionDestroy"))
            return;
        if (!dropHandle(handle))
            return; // another thread destroyed it first
        s->closed.store(true);
        releaseSessionReference(s); // the creator's reference; the children's keep the object until they are released
    }
    catch (...) {
    }
}

} // extern "C"
