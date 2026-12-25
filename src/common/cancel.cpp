/**
 * Project: openRender
 *
 * File: cancel.cpp
 *
 * Description:
 *   The process's cancel flag (cancel.h). Four atomics, all lock-free: the number of the first request, whether the checks are armed, the
 *   single flag cancelRequested() reads, and the discard flag of the frame's data files.
 *
 *   `effective` is set when a request exists and the checks are armed. Whichever of requestCancel and armCancelChecks runs second sets
 *   it: each stores its own fact and then reads the other's, with sequentially consistent operations, so at least one of the two sees
 *   both. cancelRequested() reads only `effective`, with a relaxed load.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "cancel.h"

#include <atomic>

#ifndef _WINDOWS
#include <signal.h>
#endif

static std::atomic<int> requestedSignal{0};
static std::atomic<bool> checksArmed{false};
static std::atomic<bool> effective{false};
static std::atomic<bool> discardData{false};

static_assert(std::atomic<int>::is_always_lock_free, "the cancel flag is set from a signal handler");
static_assert(std::atomic<bool>::is_always_lock_free, "the cancel flag is read from every thread without a lock");

void requestCancel(int signal) {
    int none = 0;
    requestedSignal.compare_exchange_strong(none, signal); // only the first number is kept
    if (checksArmed.load())
        effective.store(true, std::memory_order_relaxed);
}

bool cancelRequested() { return effective.load(std::memory_order_relaxed); }

void armCancelChecks() {
    checksArmed.store(true);
    if (requestedSignal.load() != 0)
        effective.store(true, std::memory_order_relaxed);
}

int cancelSignal() { return requestedSignal.load(); }

void setDiscardFrameData(bool discard) { discardData.store(discard, std::memory_order_relaxed); }

bool discardFrameData() { return discardData.load(std::memory_order_relaxed); }

// The scope of an interruptible read (R15). The handlers of orender keep SA_RESTART, so that the other blocking calls of the program (the
// network's rcSend and rcRecv, a display's writes) are restarted after a signal; a read of the scene input is the one call a request must
// end. While the scope is alive SA_RESTART is off for SIGINT and SIGTERM: a signal then ends a blocked read with EINTR and the reader tests
// cancelRequested(). Only handlers that exist are touched: with none installed (a program that does not arm the checks, or an
// ignored signal) the scope does nothing. A signal that comes between the reader's own test of the flag and its call of read() finds no
// blocked call to end, so the read then waits until the next signal; the second signal ends the process (D3).
#ifndef _WINDOWS
namespace {
    constexpr int kScopeSignals[2] = {SIGINT, SIGTERM};
    struct SSavedAction {
            bool changed = false;
            struct sigaction action;
    };
    SSavedAction savedActions[2]; // one scope at a time: the scene input is read by one thread
} // namespace

CInterruptibleRead::CInterruptibleRead() {
    if (!checksArmed.load())
        return;
    for (int i = 0; i < 2; i++) {
        struct sigaction current;
        if (sigaction(kScopeSignals[i], nullptr, &current) != 0 || (current.sa_flags & SA_SIGINFO) != 0 || current.sa_handler == SIG_DFL ||
            current.sa_handler == SIG_IGN || (current.sa_flags & SA_RESTART) == 0)
            continue;
        struct sigaction interruptible = current;
        interruptible.sa_flags &= ~SA_RESTART;
        if (sigaction(kScopeSignals[i], &interruptible, nullptr) == 0) {
            savedActions[i].action = current;
            savedActions[i].changed = true;
        }
    }
}

CInterruptibleRead::~CInterruptibleRead() {
    for (int i = 0; i < 2; i++) {
        if (savedActions[i].changed) {
            sigaction(kScopeSignals[i], &savedActions[i].action, nullptr);
            savedActions[i].changed = false;
        }
    }
}
#else
CInterruptibleRead::CInterruptibleRead() {}
CInterruptibleRead::~CInterruptibleRead() {}
#endif
