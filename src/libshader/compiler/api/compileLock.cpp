/**
 * Project: openRender
 *
 * File: api/compileLock.cpp
 *
 * Description:
 *   See compileLock.h (spec 043, R12, O-17). One function-local static mutex per image.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/compileLock.h"

namespace rslcapi {

    namespace {
        thread_local bool inside = false;

        std::mutex &frontEndMutex() {
            static std::mutex m;
            return m;
        }
    } // namespace

    bool insideLibraryCall() {
        return inside;
    }

    CCallScope::CCallScope() {
        inside = true;
    }

    CCallScope::~CCallScope() {
        inside = false;
    }

    CFrontEndLock::CFrontEndLock() {
        frontEndMutex().lock();
        held_ = true;
    }

    CFrontEndLock::~CFrontEndLock() {
        release();
    }

    void CFrontEndLock::release() {
        if (held_) {
            held_ = false;
            frontEndMutex().unlock();
        }
    }

} // namespace rslcapi
