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
#include <cstring>
#include <memory>
#include <mutex>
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

    // A result carries a word that is checked on entry and cleared when it is freed. The session, shader, instance and scene handles are not
    // addresses: they are resolved through the handle table (api/handles.h, research R13).
    constexpr uint32_t kResultMagic = 0x53524C52u; // "RLRS"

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
        std::atomic<int> references{1}; // the creator's, then one per child
        std::atomic<bool> closed{false};
        openrender::rsls::internal::SSessionSettings settings;
        OrRslsDiagnosticFn callback = nullptr;
        void *callbackUser = nullptr;
        bool holdsProcessState = false; // the arena and the declarations were taken for this session
        std::mutex engineMutex;
        std::shared_ptr<void> engine; // the SEngine (api/objects.h), made with the session's first load or evaluation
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
            // the engine's own text (common/diagnostics.h, E12): a record of this call, never a write to the process's streams
            bool engineText(EEngineText kind, const char *text, size_t length) override;

            // True while a callback of this thread is running (a diagnostic callback, or one of the host's services): a call into the library then is
            // a re-entry (c-api.md, rule 4)
            static bool inCallback();
            // The re-entry rule: when the thread is inside a callback, records an error on the scope that is running the callback and returns true.
            // Every entry that can take a lock or change state calls it first of all (before any lock: c-api.md rule 8)
            static bool refuseReentry(const char *entry);
            // A record on the innermost scope of this thread (the host-service adapter's: a callback that threw, an image that was refused); nothing
            // when the thread has no scope
            static void recordOnCurrent(OrRslsSeverity severity, OrRslsCategory category, const std::string &message);

        private:
            void begin(OrRslsDiagnosticFn callback, void *user, uint32_t maxStored, OrRslsResult **result, const char *object);
            void flushScannerText() noexcept;
            std::string scannerText_; // the .rslo scanner's unmatched characters, one record when the scope ends

            OrRslsDiagnosticFn callback_ = nullptr;
            void *user_ = nullptr;
            size_t cap_ = 1000;
            std::string object_;
            OrRslsResult *result_ = nullptr;
            CDiagnosticSink *previous_ = nullptr;
            CCallScope *outer_ = nullptr; // the scope this one shadows on the thread
    };

    // RAII: a host callback of the library's caller is running on this thread. Every call the library makes into the host's table is made inside
    // one, so an orRsls* entry that finds the thread inside it refuses (CCallScope::refuseReentry).
    class CHostCallbackGuard {
        public:
            CHostCallbackGuard();
            ~CHostCallbackGuard();
            CHostCallbackGuard(const CHostCallbackGuard &) = delete;
            CHostCallbackGuard &operator=(const CHostCallbackGuard &) = delete;
    };

    // Reads a caller's struct (spec 052, FR-007): at most min(structSize, sizeof(T)) bytes of it, the rest zero, and a member counts only when it is
    // wholly covered by the structSize the caller gave. The copied byte count is rounded down to a multiple of alignof(T), so that a structSize that
    // ends inside a pointer (a session description of 12 bytes, a host table of 20) leaves that member zero, never half a pointer that the library
    // would then follow; a structSize of 4 to alignof(T) - 1 keeps structSize alone. Every read of a caller's struct goes through this function.
    // `bytes` is the count actually copied. False when `in` is null or its structSize cannot hold structSize itself.
    template <typename T> bool readStruct(const T *in, T &out, uint32_t &bytes) {
        if (in == nullptr || in->structSize < sizeof(uint32_t))
            return false;
        std::memset(&out, 0, sizeof(T));
        size_t n = in->structSize < sizeof(T) ? in->structSize : sizeof(T);
        constexpr size_t granule = alignof(T);
        n = n >= granule ? n - n % granule : sizeof(uint32_t);
        std::memcpy(&out, in, n);
        bytes = (uint32_t)n;
        return true;
    }

    // The settings of the session a HANDLE names (the seam of api/testSeam.h and the tests have the handle); the library's own code reads `session->settings`
    const SSessionSettings &sessionSettings(const OrRslsSession *handle);

    // A refused handle (released, never made, of another kind, or whose session is destroyed): when the caller passed a result pointer it gets a result with
    // one record that says so (the session's own callback is not called: the session may be gone). Returns OR_STATUS_BAD_ARGUMENT.
    OrStatus refuseHandle(OrRslsResult **result, const char *entry, const std::string &what);
    // Releases one reference of a session (the last one frees it, and gives back the process-wide state the session held)
    void releaseSessionReference(OrRslsSession *session);

} // namespace openrender::rsls::internal

#endif
