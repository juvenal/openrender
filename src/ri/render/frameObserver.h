/**
 * Project: openRender
 *
 * File: frameObserver.h
 *
 * Description:
 *   The frame observer (spec 067, research R6, data-model section 3): one slot the renderer core reports a frame's life to, and that the
 *   machine interface of `orender` implements. It carries what `--events` writes as `frame_begin`, `progress`, `stats` and `frame_end`.
 *
 *   The slot is null by default and only CRenderer calls it; an observer must not change the renderer's state and must not call into it.
 *   `frameBegin` is called on the main thread after the displays are set up; `progress` from the render thread that commits a bucket (any
 *   thread, so an observer locks); `stats` and `frameEnd` on the main thread at the end of the frame, in that order, after every render
 *   thread was joined and every display finished. A frame that ends in any status gets one `stats` and one `frameEnd`.
 *
 *   The structures hold pointers to storage that lives only for the call.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef FRAMEOBSERVER_H
#define FRAMEOBSERVER_H

#include "common/stats.h"

// One display of a frame_begin event
struct SFrameDisplay {
        const char *name; // the name the display has after the frame's variables were resolved
        const char *type; // as the scene gives it: "file", "framebuffer", "tsm", ...
        const char *mode; // the samples of the display: "rgb", "rgba", "z", ...
        bool started;     // the driver was started
};

struct SFrameBegin {
        long long index; // the world block, counted from 1
        long long frame; // the number of FrameBegin, or -1 when there is none
        int width;       // the size of the rendered window, after the crop
        int height;
        int threads;       // the render threads of the frame
        const char *hider; // resolved names
        const char *integrator;
        const SFrameDisplay *displays;
        int numDisplays;
};

// An output of a frame_end event: a display that was still working when it was finished (a `framebuffer` is not one)
struct SFrameOutput {
        const char *name;
        const char *type;
        const char *path; // the name when a file of that name exists after the display finished, else null
};

enum class EFrameStatus { Complete,
                          Refused,
                          Aborted,
                          DisplayFailed,
                          Cancelled };

// The text of a status as the stream writes it: complete, refused, aborted, display-failed, cancelled
const char *frameStatusName(EFrameStatus status);

struct SFrameEnd {
        long long index;
        long long frame; // -1: none
        EFrameStatus status;
        double wallTime; // seconds from the start of the world block to this event
        double cpuTime;  // seconds of the process
        const SFrameOutput *outputs;
        int numOutputs;
};

class IFrameObserver {
    public:
        virtual ~IFrameObserver() = default;

        virtual void frameBegin(const SFrameBegin &begin) = 0;
        // done buckets of total; called for every committed bucket, the observer decides which to send
        virtual void progress(long long index, long long frame, long long done, long long total) = 0;
        virtual void stats(long long index, long long frame, const SStatsQuantity *quantities, int count) = 0;
        virtual void frameEnd(const SFrameEnd &end) = 0;
};

// Installs the observer (null removes it) and returns the previous one. Not thread safe: call it with no frame in progress
IFrameObserver *installFrameObserver(IFrameObserver *observer);

// The installed observer, or null
IFrameObserver *frameObserver();

#endif
