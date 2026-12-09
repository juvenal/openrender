/**
 * Project: openRender
 *
 * File: api/compileLock.h
 *
 * Description:
 *   The library's one internal lock (spec 043, research R12, O-17). The front end (the preprocessor's globals, the parser's, the context
 *   pointer) is shared state, so one compile at a time holds the lock from the start of preprocessing to the end of IR construction;
 *   the .slo emission and the file write run outside it. A thread_local flag marks a thread that is inside a library call: a call
 *   made from the diagnostic callback (of any session) is refused with OR_STATUS_BAD_ARGUMENT instead of deadlocking.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_COMPILELOCK_H
#define RSLCOMPILE_API_COMPILELOCK_H

#include <mutex>

namespace rslcapi {

    // True while this thread is inside orRslcCompile or orRslcDetectLanguage.
    bool insideLibraryCall();

    // Marks the thread for the lifetime of one library call.
    class CCallScope {
        public:
            CCallScope();
            ~CCallScope();
            CCallScope(const CCallScope &) = delete;
            CCallScope &operator=(const CCallScope &) = delete;
    };

    // The lock of the front end. release() lets go early (the .slo emission and the file write run without it).
    class CFrontEndLock {
        public:
            CFrontEndLock();
            ~CFrontEndLock();
            void release();
            CFrontEndLock(const CFrontEndLock &) = delete;
            CFrontEndLock &operator=(const CFrontEndLock &) = delete;

        private:
            bool held_ = false;
    };

} // namespace rslcapi

#endif
