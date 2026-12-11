/**
 * Project: openRender
 *
 * File: api/diagnostics.cpp
 *
 * Description:
 *   The per-call scope of the C API (spec 052, FR-025; data-model.md "Diagnostic record"): the capture that every public entry installs as the
 *   thread's diagnostic sink, the session callback, the capped store and the dropped count. It follows 043's pattern: installThreadDiagnosticSink,
 *   restored on every exit, so a sink the host installed is the installed one again when the call returns and another thread's records never
 *   arrive here.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/internal.h"

#include <new>

namespace openrender::rsls::internal {

    namespace {

        thread_local CCallScope *t_scope = nullptr; // the innermost scope of this thread
        thread_local int t_callbackDepth = 0;       // a callback (a diagnostic callback or one of the host's) of this thread is running: its depth

    } // namespace

    CCallScope::CCallScope(OrRslsSession *session, OrRslsResult **result, const char *object) {
        begin(session != nullptr ? session->callback : nullptr, session != nullptr ? session->callbackUser : nullptr,
              session != nullptr ? session->settings.maxStoredDiagnostics : 1000, result, object);
    }

    CCallScope::CCallScope(OrRslsDiagnosticFn callback, void *user, uint32_t maxStored, OrRslsResult **result, const char *object) {
        begin(callback, user, maxStored, result, object);
    }

    void CCallScope::begin(OrRslsDiagnosticFn callback, void *user, uint32_t maxStored, OrRslsResult **result, const char *object) {
        callback_ = callback;
        user_ = user;
        cap_ = maxStored == 0 ? 1000 : maxStored;
        object_ = object != nullptr ? object : "";
        if (result != nullptr) {
            result_ = new (std::nothrow) OrRslsResult();
            *result = result_;
        }
        outer_ = t_scope;
        t_scope = this;
        previous_ = installThreadDiagnosticSink(this);
    }

    CCallScope::~CCallScope() {
        installThreadDiagnosticSink(previous_);
        t_scope = outer_;
    }

    bool CCallScope::inCallback() {
        return t_callbackDepth > 0;
    }

    // The re-entry rule (c-api.md rules 4 and 8). Every entry that can take a lock or change state calls it FIRST, before it looks at its arguments,
    // takes the session's or the engine's lock or constructs its own scope: a callback that re-enters is refused, never made to wait for a lock the
    // outer call holds. The record goes to the scope that is running the callback (the outer call's result and the session's diagnostic sink).
    bool CCallScope::refuseReentry(const char *entry) {
        if (t_callbackDepth == 0)
            return false;
        if (t_scope != nullptr)
            t_scope->record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, std::string(entry) + " was called from a callback (a host service or a diagnostic callback of the library), which is not allowed");
        return true;
    }

    void CCallScope::recordOnCurrent(OrRslsSeverity severity, OrRslsCategory category, const std::string &message) {
        if (t_scope != nullptr)
            t_scope->record(severity, category, message);
    }

    CHostCallbackGuard::CHostCallbackGuard() {
        ++t_callbackDepth;
    }

    CHostCallbackGuard::~CHostCallbackGuard() {
        --t_callbackDepth;
    }

    void CCallScope::record(OrRslsSeverity severity, OrRslsCategory category, const std::string &message, int32_t engineCode) {
        SStoredRecord rec;
        rec.severity = severity;
        rec.category = category;
        rec.engineCode = engineCode;
        rec.object = object_;
        rec.message = message;
        try {
            if (result_ != nullptr) {
                if (result_->stored.size() < cap_)
                    result_->stored.push_back(rec);
                else
                    ++result_->dropped;
            }
        }
        catch (...) {
            // out of memory while storing: the record is counted as dropped, the callback still sees it
            if (result_ != nullptr)
                ++result_->dropped;
        }
        // the callback sees every record as it happens; a record raised while a callback runs (a refused re-entry) is stored but not announced
        // again, so a callback that always calls the library cannot recurse
        if (callback_ != nullptr && t_callbackDepth == 0) {
            OrRslsDiagnostic d;
            d.structSize = sizeof(d);
            d.severity = rec.severity;
            d.category = rec.category;
            d.engineCode = rec.engineCode;
            d.object = rec.object.c_str();
            d.message = rec.message.c_str();
            CHostCallbackGuard inCallback;
            try {
                callback_(user_, &d);
            }
            catch (...) {
            }
        }
    }

    void CCallScope::report(EErrorCode code, EDiagnosticSeverity severity, const char *message) {
        OrRslsSeverity mapped = OR_RSLS_ERROR;
        switch (severity) {
            case DIAGNOSTIC_INFO:
                mapped = OR_RSLS_INFO;
                break;
            case DIAGNOSTIC_WARNING:
                mapped = OR_RSLS_WARNING;
                break;
            default: // error and severe
                mapped = OR_RSLS_ERROR;
                break;
        }
        record(mapped, OR_RSLS_CAT_ENGINE, message != nullptr ? message : "", (int32_t)code);
    }

} // namespace openrender::rsls::internal
