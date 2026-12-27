/**
 * Project: openRender
 *
 * File: frame_double.h
 *
 * Description:
 *   Spec 063 (hider frame value): the test double hiders of tests/unit/hider_frame. They live in a test file, outside the
 *   renderer core and outside src/ri/hiders, and register themselves with OR_REGISTER_HIDER (spec 030's contributor
 *   scenario). Each hider records, per thread and per comparison point, what hiderFrameValue() holds and whether every
 *   member equals the CRenderer static it was copied from, at the moment the point is reached.
 *
 *     "hfdouble"       provides display-output; dispatches buckets; renders nothing (it takes the bucket jobs the core
 *                      hands out, as spec 030's "testdouble" does)
 *     "hfdouble-tsm"   as above, and declares deep-shadow-output and display-channels
 *     "hfdouble-null1" as "hfdouble", but its create returns NULL for thread 1 (a frame aborted while the second hider
 *                      is built)
 *
 *   The comparison points of one frame:
 *     P_PRE        preDisplaySetup: before beginDisplays() and before the install; the value must be the default
 *     P_CTOR       the hider's constructor (main thread): the 35 early members and the 7 FrameParams members equal their
 *                  statics, and the 3 late members are still the default
 *     P_PREPARE    prepareToRender() (main thread, after the second install): all 45 members equal their statics
 *     P_LOOP_START the first line of renderingLoop() (the render thread of the slot)
 *     P_LOOP_END   the last line of renderingLoop()
 *     P_DTOR       the destructor (main thread, inside endFrame() or inside beginFrame()'s abort branch)
 *     P_FRAME_END  the frame-end observer (setEmitterRegistryObserver, a test seam reused only to observe the frame end):
 *                  it runs from endFrame() on every path, before the hiders are destroyed, so it sees a refused or aborted
 *                  frame too
 *   A slot is written only by its own thread (or by the main thread when no render thread exists), and the test reads the
 *   log after RiEnd, so no lock is needed. A frame's record is found by CRenderer::frame.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef FRAME_DOUBLE_H
#define FRAME_DOUBLE_H

#include <string>
#include <vector>

#include "hiderFrameValue.h"

class CEmitterRegistry;

#define HF_DOUBLE_NAME "hfdouble"
#define HF_DOUBLE_TSM_NAME "hfdouble-tsm"
#define HF_DOUBLE_NULL1_NAME "hfdouble-null1"

namespace hftest {

    enum EPoint { P_PRE,
                  P_CTOR,
                  P_PREPARE,
                  P_LOOP_START,
                  P_LOOP_END,
                  P_DTOR,
                  P_FRAME_END,
                  NUM_POINTS };
    constexpr int kMaxThreads = 4;
    constexpr int kNumMembers = 45; // 35 early + 3 late + 7 read from FrameParams
    constexpr int kNumEarly = 35;
    constexpr int kNumLate = 3;
    constexpr int kNumFrameParams = 7;

    const char *pointName(int point);

    // The 7 moved members that FrameParams holds (data-model.md "Members read from FrameParams"), as read at a point
    struct SParamsSeven {
            int nx, ny; // sampling.nx and sampling.ny
            float imagePlane, invImagePlane, dSampledx, dSampledy;
            int projection;
    };

    // What one thread saw at one point
    struct SSlot {
            int visits = 0;                    // how many times the point was reached
            int compared = 0;                  // members compared at the last visit
            std::vector<std::string> mismatch; // names of members that differed (every visit)
            bool lateMatches = false;          // the 3 late members equal the statics
            bool lateDefault = false;          // the 3 late members are the default
            bool valueIsDefault = false;       // all 38 members of the value are zero or null
            CHiderFrameValue value{};          // a copy, for the coverage table
            SParamsSeven params{};             // the 7 FrameParams members as read
            SSlot() {}
    };

    // What the hiders of one frame recorded
    struct SFrameRecord {
            SSlot slot[NUM_POINTS][kMaxThreads];
            int created[kMaxThreads] = {0, 0, 0, 0};       // create() reached for the thread
            int createValueOk[kMaxThreads] = {0, 0, 0, 0}; // SHiderFrame::value == &hiderFrameValue(), non-null
            int numThreadsAtEnd = 0;                       // CRenderer::numThreads at the frame-end point
            int preDisplayCalls = 0;
            int number = -1; // CRenderer::frame
    };

    // One record per frame, found by CRenderer::frame (the FrameBegin number: every frame of a test has its own). The record of
    // a frame is opened by the first main-thread event the frame reaches; the render threads only find it.
    struct SLog {
            std::vector<SFrameRecord> frames;
            void reset() { frames.clear(); }
    };

    SLog &log();

    // The 38 members of the value as (name, address, size) and the 45 names; used by the coverage table
    struct SMemberView {
            const char *name;
            const void *address;
            size_t size;
    };
    std::vector<SMemberView> valueMembers(const CHiderFrameValue &v);
    std::vector<std::string> allMemberNames();                        // the 45
    bool memberNonZero(const SSlot &s, const std::string &name);      // the member's bytes are not all zero at this slot
    std::string memberBytes(const SSlot &s, const std::string &name); // the member's bytes as hex, to count distinct values

    // Installs the frame-end observer for the length of the object and restores the previous one on every exit
    class CFrameEndObserverGuard {
        public:
            CFrameEndObserverGuard();
            ~CFrameEndObserverGuard();
            CFrameEndObserverGuard(const CFrameEndObserverGuard &) = delete;
            CFrameEndObserverGuard &operator=(const CFrameEndObserverGuard &) = delete;

        private:
            void (*previous)(const CEmitterRegistry &);
    };

} // namespace hftest

#endif
