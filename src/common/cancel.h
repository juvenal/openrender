/**
 * Project: openRender
 *
 * File: cancel.h
 *
 * Description:
 *   The process's cancel flag (spec 067, research R7, data-model section 1). Infra, libRIBCommon: the one image in a process that defines it
 *   (Common_StateOwnership). A program that is asked to stop (orender's SIGINT and SIGTERM handlers, src/orender/cancelSignals.cpp) calls
 *   requestCancel; the parser and the work dispatchers of the renderer ask cancelRequested. It is a flag of the whole process and not
 *   HIDER_BREAK, which beginFrame() clears and normal completion sets: a request made between two frames must not be lost.
 *
 *   Only orender calls requestCancel. Nothing is polled until armCancelChecks() has been called, which orender does when start-up has
 *   ended (a request made during start-up is then acted on, and no frame starts). cancelSignal() answers the number of the first
 *   request whether or not the checks are armed, so a status can be decided from it.
 *
 *   The atomics are lock-free, so requestCancel is async-signal-safe and the answers are one load each.
 *
 *   The data files of a cancelled frame (setDiscardFrameData / discardFrameData) and the scope of an interruptible read
 *   (CInterruptibleRead) are declared here for phase 6 of the spec: nothing sets or reads the flag and nothing defines the scope yet.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CANCEL_H
#define CANCEL_H

// Records the number of a signal that asks the process to stop. Only the first number is kept. Async-signal-safe.
void requestCancel(int signal);

// True when a request was made and the checks are armed. One relaxed load; a hot path may call it for every unit of work.
bool cancelRequested();

// Starts the checks: from now on cancelRequested() is true when a request was made, before or after this call. Called once.
void armCancelChecks();

// The number given to the first requestCancel, 0 for none. Armed or not.
int cancelSignal();

// The frame's data files (photon maps, irradiance caches, point clouds, baked shadow maps) are not written when this is set (spec 067, M1).
// Written by the renderer core on the main thread when the render threads are joined, cleared at the next frame's begin.
void setDiscardFrameData(bool discard);
bool discardFrameData();

// While one is alive, a blocking read of the process's input is ended by the signals of the cancel handlers (the handlers lose
// SA_RESTART); it does nothing when the handlers are not installed. Declared for phase 6; defined there.
class CInterruptibleRead {
    public:
        CInterruptibleRead();
        ~CInterruptibleRead();
        CInterruptibleRead(const CInterruptibleRead &) = delete;
        CInterruptibleRead &operator=(const CInterruptibleRead &) = delete;
};

#endif
