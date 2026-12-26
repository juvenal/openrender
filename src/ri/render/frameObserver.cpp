/**
 * Project: openRender
 *
 * File: frameObserver.cpp
 *
 * Description:
 *   The frame observer slot: see frameObserver.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "frameObserver.h"

#include <atomic>

namespace {
    std::atomic<IFrameObserver *> observerSlot{nullptr};
}

const char *frameStatusName(EFrameStatus status) {
    switch (status) {
        case EFrameStatus::Complete:
            return "complete";
        case EFrameStatus::Refused:
            return "refused";
        case EFrameStatus::Aborted:
            return "aborted";
        case EFrameStatus::DisplayFailed:
            return "display-failed";
        case EFrameStatus::Cancelled:
            return "cancelled";
    }
    return "complete";
}

IFrameObserver *installFrameObserver(IFrameObserver *observer) {
    return observerSlot.exchange(observer);
}

IFrameObserver *frameObserver() {
    return observerSlot.load();
}
