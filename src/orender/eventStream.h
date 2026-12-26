/**
 * Project: openRender
 *
 * File: eventStream.h
 *
 * Description:
 *   The event stream of orender (spec 067, research R5, data-model section 5; contracts/events.md): JSON Lines written to a destination the
 *   user named with `--events`. One object of this class exists for the process; it is allocated once and never destroyed, so an event can be
 *   written from any thread and at any point of the process's end.
 *
 *   States: closed (no `--events`), held (the destination is open and the options are still being read: the diagnostics are kept), open,
 *   ended (`session_end` was written) and failed (the destination could not be opened or written: one line on stderr, every later event is
 *   dropped, the render goes on). In `failed`, `ended` and `closed` every event is dropped.
 *
 *   One mutex and one whole-line write: an event is a single buffer, newline included, written by one loop of write() while the mutex is held,
 *   so two events never mix. While a thread holds the mutex SIGPIPE, SIGHUP and SIGINFO are blocked in it: a closed reader ends in EPIPE and a
 *   pending SIGPIPE taken with sigwait, never in the death of the process, and the statistics signal cannot run in a thread that holds the lock.
 *   Reports with RIE_STATS and RIE_PROGRESS are dropped before the lock is asked for, because the statistics signal reports through the same
 *   path. With `-` (stderr) the writer also holds flockfile(stderr), so an event is never cut by a message of fprintf(stderr, ...).
 *   A process that is not the one that opened the stream (a forked child) writes nothing.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef EVENTSTREAM_H
#define EVENTSTREAM_H

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include <sys/types.h>

#include "ri/parse/diagnosticObserver.h"

class CEventStream final : public IDiagnosticObserver {
    public:
        enum EState { kClosed,
                      kHeld,
                      kOpen,
                      kEnded,
                      kFailed };

        // The one stream of the process
        static CEventStream &instance();

        // True for `-`, `fd:N` (N digits only) and a non-empty path; false for an empty string, `fd:` with no number and `fd:` with anything but digits
        static bool wellFormed(const std::string &destination);

        // Opens the destination: `-` duplicates stderr, `fd:N` duplicates the open descriptor N (both with close-on-exec; the original N is marked
        // close-on-exec too when it is above 2, so a helper process does not keep the stream open), anything else is a file created with mode 0666
        // (the umask decides) and truncated. Closed to held. Returns false when the destination cannot be used: one line is printed on stderr, `problem`
        // holds the reason and the state is failed. Call it once, with a destination that is wellFormed.
        bool open(const std::string &destination, std::string &problem);

        // The destination is open and usable (held or open)
        bool active() const;
        EState state() const { return static_cast<EState>(stateValue.load()); }

        // The thread count the `session` event carries when the stream is ended while still held; negative is null
        void setThreads(long long threads);

        // Held to open: writes `session` and then the diagnostics held so far, in order. `threads` negative is null
        void start(long long threads);

        // Writes `session_end` with the status as a shell shows it, after `session` and the held diagnostics when the stream is still held.
        // Once only; later events are dropped. A process that did not open the stream does nothing
        void end(int exitStatus);

        // IDiagnosticObserver
        void report(const SDiagnosticReport &report) override;

    private:
        CEventStream() = default;
        ~CEventStream() = default;

        std::string sessionLine(long long threads) const;
        // The whole line (newline included) while the mutex is held; on failure the state becomes failed and one line is printed on stderr
        bool writeLocked(const std::string &line);
        void failLocked(const char *what, int error);
        bool ownedByThisProcess() const;

        std::atomic<int> stateValue{kClosed};
        std::atomic<long long> threadCount{-1};
        std::mutex mutex;
        int descriptor = -1;
        bool toStderr = false; // the destination is `-`
        pid_t owner = 0;
        std::vector<std::string> held;
};

#endif
