/**
 * Project: openRender
 *
 * File: cancelSignals.cpp
 *
 * Description:
 *   The handlers of cancelSignals.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "cancelSignals.h"

#include <atomic>
#include <signal.h>

#ifdef _WINDOWS
#include <process.h>
#else
#include <unistd.h>
#endif

#include "common/cancel.h"

static std::atomic<bool> firstSignalSeen{false};
static_assert(std::atomic<bool>::is_always_lock_free, "the handler runs in a signal context");

// The first signal records its number; any later SIGINT or SIGTERM ends the process now (D3). atomic exchange, requestCancel and _exit
// are async-signal-safe.
static void cancelHandler(int sig) {
    if (!firstSignalSeen.exchange(true)) {
        requestCancel(sig);
        return;
    }
    _exit(128 + sig);
}

void installCancelHandlers() {
#ifdef _WINDOWS
    signal(SIGINT, cancelHandler);
    signal(SIGTERM, cancelHandler);
#else
    struct sigaction action;
    sigemptyset(&action.sa_mask);
    action.sa_handler = cancelHandler;
    action.sa_flags = SA_RESTART;
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);
#endif
}
