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
 *   The stream is also the frame observer of the renderer (spec 067, phase 8): `frame_begin`, `progress`, `stats` and `frame_end` are written
 *   through the same mutex and line writer. It keeps the index and the number of the frame that is open, so a diagnostic raised from the
 *   `frame_begin` to the `frame_end` carries them (events.md, D8). `progress` goes through CProgressLimiter (research R9).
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
#include <chrono>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <sys/types.h>

#include "frameObserver.h"
#include "ri/parse/diagnosticObserver.h"

// The rate rule of `progress` (research R9), with the clock a parameter: an event is sent when its count is above the last count sent for the frame and
// either it ends the frame (done equal to total) or at least 100 ms passed since the last progress event of the process was sent (or none was sent
// yet). The counts are per frame, the time is the process's. One object belongs to the stream; the caller serialises the calls
class CProgressLimiter {
    public:
        // `nowMs` answers a steady clock in milliseconds
        explicit CProgressLimiter(std::function<long long()> nowMs);

        // A new frame: its counts start again, the time of the last event sent stays
        void beginFrame();

        // True when the event is to be sent; sending it is recorded here
        bool admit(long long done, long long total);

    private:
        std::function<long long()> now;
        bool sentAny = false;     // a progress event was sent in this process
        long long lastSentAt = 0; // when, in milliseconds
        long long lastCount = 0;  // the count of the last event sent in this frame
};

class CEventStream final : public IDiagnosticObserver, public IFrameObserver {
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

        // IFrameObserver: the frame's events. A frame_end closes the frame that frame_begin opened
        void frameBegin(const SFrameBegin &begin) override;
        void progress(long long index, long long frame, long long done, long long total) override;
        void stats(long long index, long long frame, const SStatsQuantity *quantities, int count) override;
        void frameEnd(const SFrameEnd &end) override;

    private:
        CEventStream() = default;
        ~CEventStream() = default;

        std::string sessionLine(long long threads) const;
        // The whole line (newline included) while the mutex is held; on failure the state becomes failed and one line is printed on stderr
        bool writeLocked(const std::string &line);
        void failLocked(const char *what, int error);
        bool ownedByThisProcess() const;
        // Held: kept for `start`; open: written. Anything else drops it. The mutex is not held by the caller
        void emit(const std::string &line);

        std::atomic<int> stateValue{kClosed};
        std::atomic<long long> threadCount{-1};
        std::mutex mutex;
        int descriptor = -1;
        bool toStderr = false; // the destination is `-`
        pid_t owner = 0;
        std::vector<std::string> held;
        bool frameOpen = false; // between frame_begin and frame_end
        long long openIndex = 0;
        long long openFrame = -1;
        CProgressLimiter limiter{[] { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }};
};

#endif
