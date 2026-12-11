/**
 * Project: openRender
 *
 * File: api/internal.h
 *
 * Description:
 *   What the C API's entry points share (spec 052): the session and result objects behind the opaque handles, the per-call scope that
 *   captures diagnostics, and the white-box seam the tests use (api/testSeam.h names the part of it that tests may touch). Not installed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_API_INTERNAL_H
#define RSLSHADE_API_INTERNAL_H

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "RSLShade.h"
#include "common/diagnostics.h"

namespace openrender::rsls::internal {

    // What a session keeps of the structs it was given (copies: nothing points into caller memory except the host's `user`).
    struct SSessionSettings {
            uint32_t maxGridSize = 256;
            uint32_t maxConcurrentEvaluations = 8;
            uint64_t textureMemory = 0; // after the INT_MAX clamp
            uint64_t seed = 0;
            uint32_t maxStoredDiagnostics = 1000;
            OrRslsHostServices host{};       // structSize: the number of bytes the caller's table gave; members past it are NULL
            OrRslsPreviewSettings preview{}; // structSize: sizeof; every member filled, the documented default where the caller gave none
            std::vector<std::string> shadeopDirs;
    };

    // A handle carries a word that is checked on entry and cleared when the object is freed: a stale handle is refused while its memory is
    // still there (research R13).
    constexpr uint32_t kSessionMagic = 0x53534C52u; // "RLSS"
    constexpr uint32_t kResultMagic = 0x53524C52u;  // "RLRS"

    struct SStoredRecord {
            OrRslsSeverity severity = OR_RSLS_INFO;
            OrRslsCategory category = OR_RSLS_CAT_INTERNAL;
            int32_t engineCode = 0;
            std::string object;
            std::string message;
    };

} // namespace openrender::rsls::internal

// The object behind OrRslsSession: reference counted by its children, closed by orRslsSessionDestroy, freed with the last reference.
struct OrRslsSession {
        uint32_t magic = openrender::rsls::internal::kSessionMagic;
        std::atomic<int> references{1}; // the creator's, then one per child
        std::atomic<bool> closed{false};
        openrender::rsls::internal::SSessionSettings settings;
        OrRslsDiagnosticFn callback = nullptr;
        void *callbackUser = nullptr;
        bool holdsProcessState = false; // the arena and the declarations were taken for this session
};

// The object behind OrRslsResult: one call's records, capped, and what was dropped.
struct OrRslsResult {
        uint32_t magic = openrender::rsls::internal::kResultMagic;
        std::vector<openrender::rsls::internal::SStoredRecord> stored;
        size_t dropped = 0;
};

namespace openrender::rsls::internal {

    // The per-call scope: one per public entry. It installs a capture as the calling thread's diagnostic sink (installThreadDiagnosticSink) and
    // restores the thread's previous one when it ends, whatever the call did. While it lives, every report of the engine on this thread becomes
    // a record (category ENGINE, the engine's EErrorCode, severity info/warning/error-or-severe mapped, the text unchanged), goes to the session's
    // callback at once and is stored while the result holds fewer than the cap. When `result` is not null the constructor makes the result and
    // stores it in *result, usable after the scope has ended; a null `result` stores nothing but still calls the callback.
    class CCallScope : public CDiagnosticSink {
        public:
            // a call on a session
            CCallScope(OrRslsSession *session, OrRslsResult **result, const char *object);
            // a call that has no session yet (orRslsSessionCreate): the callback and the cap come from the description
            CCallScope(OrRslsDiagnosticFn callback, void *user, uint32_t maxStored, OrRslsResult **result, const char *object);
            ~CCallScope() override;
            CCallScope(const CCallScope &) = delete;
            CCallScope &operator=(const CCallScope &) = delete;

            // the library's own record
            void record(OrRslsSeverity severity, OrRslsCategory category, const std::string &message, int32_t engineCode = 0);

            // the engine's report (CDiagnosticSink)
            void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override;

            // True while a diagnostic callback of this thread is running: a call into the library then is a re-entry (c-api.md, rule 4)
            static bool inCallback();
            // The re-entry rule: when the thread is inside a callback, records an error on the scope that is running the callback and returns true
            static bool refuseReentry(const char *entry);

        private:
            void begin(OrRslsDiagnosticFn callback, void *user, uint32_t maxStored, OrRslsResult **result, const char *object);

            OrRslsDiagnosticFn callback_ = nullptr;
            void *user_ = nullptr;
            size_t cap_ = 1000;
            std::string object_;
            OrRslsResult *result_ = nullptr;
            CDiagnosticSink *previous_ = nullptr;
            CCallScope *outer_ = nullptr; // the scope this one shadows on the thread
    };

    // The session's settings, for the tests (api/testSeam.h) and for the other entries of the library
    const SSessionSettings &sessionSettings(const OrRslsSession *session);

    // True when `session` is a live session handle (its word is intact)
    bool isSession(const OrRslsSession *session);

    // Releases one reference of a session (the last one frees it, and gives back the process-wide state the session held)
    void releaseSessionReference(OrRslsSession *session);

} // namespace openrender::rsls::internal

#endif
