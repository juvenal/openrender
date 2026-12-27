/**
 * Project: openRender
 *
 * File: exitStatus.h
 *
 * Description:
 *   The exit statuses of orender (spec 067, FR-017 and FR-018; contracts/exit-status.md): one list, which is the source of the table that
 *   --help prints, of the exit status text of the man page and of the "exit" and "exitName" of the session_end event. The tests read the
 *   rows from this file. A row is X(<name>, <number>, "<meaning>"); the two signal rows are computed from the signal numbers, 128 + signal.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef EXITSTATUS_H
#define EXITSTATUS_H

#include <signal.h>

// The statuses, most common first. The meaning of success, usage and error is the one the man page has had since PR #402.
#define OR_EXIT_STATUS_TABLE(X)                                                                                \
    X(success, 0, "No error was reported; warnings do not change the status")                                  \
    X(usage, 1, "A command-line error, found before anything is rendered")                                     \
    X(error, 255, "At least one error or severe error was reported while the RIB files were read or rendered") \
    X(interrupted, 128 + SIGINT, "SIGINT stopped the render")                                                  \
    X(terminated, 128 + SIGTERM, "SIGTERM stopped the render")

enum EOrExitStatus {
#define OR_EXIT_STATUS_ENUM(name, number, meaning) kExit_##name = number,
    OR_EXIT_STATUS_TABLE(OR_EXIT_STATUS_ENUM)
#undef OR_EXIT_STATUS_ENUM
};

// The status of a run that ends normally: 128 + the signal when a first signal stopped the render (cancelSignal, 0 for none), else 255
// when an error or a severe error was reported (lastError is RiLastError, 0 for none), else 0. The caller decides whether a signal came
// before the last frame completed (D2, O2) and passes 0 when it came after.
inline int finalExitStatus(int cancelSignal, int lastError) {
    if (cancelSignal != 0)
        return 128 + cancelSignal;
    if (lastError != 0)
        return kExit_error;
    return kExit_success;
}

#endif
