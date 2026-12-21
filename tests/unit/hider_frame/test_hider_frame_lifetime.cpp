/**
 * Project: openRender
 *
 * File: test_hider_frame_lifetime.cpp
 *
 * Description:
 *   Spec 063 (hider frame value), FR-005 and FR-014: HiderFrame_Lifetime. A Consumer: it links ribRender and drives in-process
 *   RI sessions with the test double hiders of frame_double.cpp.
 *
 *   The frame's value is the default before the first frame's install and at the start of every later frame (the previous frame's
 *   was cleared), it is installed (not the default) in every hider's destructor, at the frame end on every path, and it is the
 *   default again after RiEnd. Three kinds of session:
 *     (a) two frames that render (the second with other values);
 *     (b) a refused frame (the double with Integrator "direct": the double provides no light-sampling), then a frame that renders:
 *         no hider is built, so the value is observed by the frame-end observer: the early members are installed, the late members
 *         are still the default (renderFrame() returned before the second install);
 *     (c) a frame aborted while the second hider is built (hfdouble-null1, two threads), then a frame that renders: the hider built
 *         for thread 0 is destroyed in beginFrame()'s abort branch and sees the installed early value and the default late members.
 *   Every point reports how often it was visited and how many members it compared, so a path that never ran fails.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <set>
#include <string>

#include "frame_double.h"
#include "registry_testing.h"
#include "renderer.h"
#include "ri.h"

using namespace regtest;
using namespace hftest;

namespace {

    SFrame frame(int number, const std::string &statements, const std::string &image, int threads = 1) {
        SFrame f;
        f.number = number;
        f.statements = statements;
        f.image = image;
        f.threads = threads;
        return f;
    }

    bool allDefault() {
        for (const SMemberView &m : valueMembers(hiderFrameValue())) {
            const unsigned char *b = static_cast<const unsigned char *>(m.address);
            for (size_t i = 0; i < m.size; i++)
                if (b[i] != 0)
                    return false;
        }
        return true;
    }

    const std::set<std::string> kLate = {"worldBmin", "worldBmax", "allLights"};

    // The frame-end observer sees the early value installed and equal to the statics
    void checkFrameEnd(const char *what, const SFrameRecord &f, bool lateComplete) {
        const SSlot &s = f.slot[P_FRAME_END][0];
        REG_CHECK_MSG(s.visits == 1 && s.compared == kNumEarly + kNumFrameParams, "[%s] frame end: visits %d compared %d", what, s.visits, s.compared);
        REG_CHECK_MSG(s.mismatch.empty(), "[%s] frame end: %zu member(s) differ from their statics, the first is %s", what, s.mismatch.size(),
                      s.mismatch.empty() ? "" : s.mismatch[0].c_str());
        REG_CHECK_MSG(s.value.xPixels > 0 && s.value.numThreads > 0 && s.value.root != nullptr, "[%s] frame end: the early value is not installed", what);
        if (lateComplete)
            REG_CHECK_MSG(s.lateMatches && !s.lateDefault, "[%s] frame end: the late members are not complete", what);
        else
            REG_CHECK_MSG(s.lateDefault, "[%s] frame end: the late members are not the default", what);
    }

    void checkPre(const char *what, const SFrameRecord &f) {
        const SSlot &s = f.slot[P_PRE][0];
        REG_CHECK_MSG(s.visits == 1 && s.compared == kNumEarly + kNumLate, "[%s] preDisplaySetup: visits %d compared %d", what, s.visits, s.compared);
        REG_CHECK_MSG(s.valueIsDefault, "[%s] preDisplaySetup: the value of an earlier frame is still installed (%zu member(s) not the default)", what,
                      s.mismatch.size());
    }

    // A frame that renders: every thread visits every point once, the destructor sees the complete value
    void checkRendered(const char *what, const SFrameRecord &f, int threads) {
        checkPre(what, f);
        checkFrameEnd(what, f, true);
        for (int t = 0; t < threads; t++) {
            for (int point : {P_CTOR, P_PREPARE, P_LOOP_START, P_LOOP_END, P_DTOR}) {
                const SSlot &s = f.slot[point][t];
                REG_CHECK_MSG(s.visits == 1 && s.compared == kNumMembers, "[%s] %s thread %d: visits %d compared %d", what, pointName(point), t, s.visits,
                              s.compared);
                REG_CHECK_MSG(s.mismatch.empty(), "[%s] %s thread %d: %zu member(s) differ, the first is %s", what, pointName(point), t, s.mismatch.size(),
                              s.mismatch.empty() ? "" : s.mismatch[0].c_str());
            }
            const SSlot &d = f.slot[P_DTOR][t];
            REG_CHECK_MSG(d.value.xPixels > 0 && d.value.numThreads == threads && d.value.root != nullptr, "[%s] destructor thread %d: the value is not installed",
                          what, t);
            REG_CHECK_MSG(d.lateMatches && !d.lateDefault, "[%s] destructor thread %d: the late members are not complete", what, t);
        }
    }

    void sessionTwoFrames() {
        log().reset();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HF_DOUBLE_NAME "\"\n", "hf_life_a1.tif")) +
                                         frameText(frame(2, "  Hider \"" HF_DOUBLE_NAME "\"\n  PixelSamples 2 2\n  CropWindow 0 0.5 0 0.5\n", "hf_life_a2.tif", 2)),
                                     "hf_life_a.rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[two frames] errors:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(log().frames.size() == 2, "[two frames] %zu frames recorded", log().frames.size());
        if (log().frames.size() == 2) {
            checkRendered("two frames, frame 1", log().frames[0], 1);
            checkRendered("two frames, frame 2", log().frames[1], 2);
            REG_CHECK_MSG(log().frames[0].slot[P_DTOR][0].value.xPixels != log().frames[1].slot[P_DTOR][0].value.xPixels,
                          "[two frames] the frames' values do not differ: the check cannot see a stale value");
        }
        REG_CHECK_MSG(allDefault(), "[two frames] the value is not the default after RiEnd");
    }

    void sessionRefused() {
        log().reset();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HF_DOUBLE_NAME "\"\n  Integrator \"direct\"\n", "hf_life_b1.tif")) +
                                         frameText(frame(2, "  Hider \"" HF_DOUBLE_NAME "\"\n  Integrator \"classic\"\n", "hf_life_b2.tif")),
                                     "hf_life_b.rib");
        REG_CHECK_MSG(s.frames.errors() == 1, "[refused] expected one error (the pair refusal), got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(log().frames.size() == 2, "[refused] %zu frames recorded", log().frames.size());
        if (log().frames.size() == 2) {
            const SFrameRecord &f = log().frames[0];
            // the frame builds nothing: no preDisplaySetup, no hider, no render thread
            REG_CHECK_MSG(f.preDisplayCalls == 0 && f.created[0] == 0, "[refused] the refused frame built a hider (preDisplay %d created %d)", f.preDisplayCalls, f.created[0]);
            for (int point : {P_PRE, P_CTOR, P_PREPARE, P_LOOP_START, P_LOOP_END, P_DTOR})
                REG_CHECK_MSG(f.slot[point][0].visits == 0, "[refused] %s was reached", pointName(point));
            checkFrameEnd("refused", f, false);
            checkRendered("refused, the frame after it", log().frames[1], 1);
        }
        REG_CHECK_MSG(allDefault(), "[refused] the value is not the default after RiEnd");
    }

    void sessionAborted() {
        log().reset();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HF_DOUBLE_NULL1_NAME "\"\n", "hf_life_c1.tif", 2)) +
                                         frameText(frame(2, "  Hider \"" HF_DOUBLE_NAME "\"\n", "hf_life_c2.tif")),
                                     "hf_life_c.rib");
        REG_CHECK_MSG(s.frames.errors() == 1, "[aborted] expected one error (the hider that could not be created), got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(log().frames.size() == 2, "[aborted] %zu frames recorded", log().frames.size());
        if (log().frames.size() == 2) {
            const SFrameRecord &f = log().frames[0];
            checkPre("aborted", f);
            REG_CHECK_MSG(f.created[0] == 1 && f.created[1] == 1 && f.createValueOk[0] == 1 && f.createValueOk[1] == 1,
                          "[aborted] create reached for threads %d and %d, value pointer ok %d and %d", f.created[0], f.created[1], f.createValueOk[0],
                          f.createValueOk[1]);
            // thread 0's hider was built and is destroyed by the abort branch; thread 1's was never built
            REG_CHECK_MSG(f.slot[P_CTOR][0].visits == 1 && f.slot[P_CTOR][1].visits == 0, "[aborted] constructors: %d and %d", f.slot[P_CTOR][0].visits,
                          f.slot[P_CTOR][1].visits);
            const SSlot &d = f.slot[P_DTOR][0];
            REG_CHECK_MSG(d.visits == 1 && f.slot[P_DTOR][1].visits == 0, "[aborted] destructors: %d and %d", d.visits, f.slot[P_DTOR][1].visits);
            REG_CHECK_MSG(d.value.xPixels > 0 && d.value.numThreads == 2 && d.value.root != nullptr, "[aborted] the destructor does not see the installed early value");
            REG_CHECK_MSG(d.lateDefault, "[aborted] the destructor sees late members that were never installed");
            for (const std::string &m : d.mismatch)
                REG_CHECK_MSG(kLate.count(m) == 1, "[aborted] the destructor: %s differs from its static", m.c_str());
            // no render thread ran and prepareToRender() was not called
            for (int point : {P_PREPARE, P_LOOP_START, P_LOOP_END})
                REG_CHECK_MSG(f.slot[point][0].visits == 0, "[aborted] %s was reached", pointName(point));
            checkFrameEnd("aborted", f, false);
            checkRendered("aborted, the frame after it", log().frames[1], 1);
        }
        REG_CHECK_MSG(allDefault(), "[aborted] the value is not the default after RiEnd");
    }

} // namespace

int main() {
    hftest::CFrameEndObserverGuard observer; // a test seam reused only to observe the frame end; the previous observer is put back on exit

    REG_CHECK_MSG(allDefault(), "the value is not the default before any session");
    sessionTwoFrames();
    sessionRefused();
    sessionAborted();
    return finish("HiderFrame_Lifetime");
}
