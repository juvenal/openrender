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
#include <initializer_list>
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

// A signal that is "ignored" when the handlers would be installed stays ignored (spec 067, M2): whoever started the program that way
// (`nohup`, a shell's background job, `trap ''`) asked for it, and a render that a terminal's Ctrl-C must not end keeps rendering.
void installCancelHandlers() {
#ifdef _WINDOWS
    if (signal(SIGINT, cancelHandler) == SIG_IGN)
        signal(SIGINT, SIG_IGN);
    if (signal(SIGTERM, cancelHandler) == SIG_IGN)
        signal(SIGTERM, SIG_IGN);
#else
    for (const int sig : {SIGINT, SIGTERM}) {
        struct sigaction current;
        if (sigaction(sig, nullptr, &current) == 0 && (current.sa_flags & SA_SIGINFO) == 0 && current.sa_handler == SIG_IGN)
            continue;
        struct sigaction action;
        sigemptyset(&action.sa_mask);
        action.sa_handler = cancelHandler;
        action.sa_flags = SA_RESTART;
        sigaction(sig, &action, nullptr);
    }
#endif
}
