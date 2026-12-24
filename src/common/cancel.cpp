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
