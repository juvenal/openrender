/**
 * Project: openRender
 *
 * File: test_hider_frame_equals_core.cpp
 *
 * Description:
 *   Spec 063 (hider frame value), FR-004 and FR-014: HiderFrame_EqualsCore. A Consumer: it links ribRender and drives in-process
 *   RI sessions with the test double hiders of frame_double.cpp.
 *
 *   The 45 moved members, read where a hider reads them, equal the CRenderer static they replace, bit for bit (floats by bit
 *   pattern), at every comparison point of a frame: the hider's constructor (the 35 early members, the 7 FrameParams members, and
 *   the 3 late members still at their default), prepareToRender(), the start and the end of renderingLoop() and the destructor
 *   (all 45), once per thread. Also: SHiderFrame::value is the address of the slot, the value is the default before the install
 *   (preDisplaySetup), and the late members are complete at the frame end.
 *
 *   Every shape sets values that differ from the defaults, so a member that is not copied cannot pass by being zero. A shape can
 *   also pass because its frame never ran: every point must be visited exactly once per thread and must have compared exactly the
 *   members it should (45, 45, 45, 45, 45; 38 and 42 for the two others), and across the shapes every member must have been seen
 *   non-zero, the members the shapes vary on purpose must have been seen with two different values, and depthfilter must have
 *   left DEPTH_MIN.
 *
 *   The network server's one thread (numThreads forced to 1) is covered by the -P:2 renders of the byte oracle (research M-3).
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
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "frame_double.h"
#include "options.h"
#include "registry_testing.h"
#include "renderer.h"
#include "ri.h"

using namespace regtest;
using namespace hftest;

namespace {

    // One shape: the frames of a session and what the shape must have done to the value
    struct SShape {
            std::string name;
            std::vector<SFrame> frames;
            std::function<void(const SFrameRecord &, int frame)> effect; // an independent check that the shape reached the value (may be empty)
    };

    SFrame frame(int number, const std::string &hider, const std::string &statements, const std::string &image, int threads = 1) {
        SFrame f;
        f.number = number;
        f.statements = "  Hider \"" + hider + "\"\n" + statements;
        f.image = image;
        f.threads = threads;
        return f;
    }

    // Every observation of a member across the shapes, for the coverage table
    std::map<std::string, std::set<std::string>> g_seen; // member -> the byte strings seen at prepareToRender()
    std::set<std::string> g_nonZero;                     // members seen non-zero

    const SSlot &prepared(const SFrameRecord &f) {
        return f.slot[P_PREPARE][0];
    }

    // Everything one frame must have recorded
    void checkFrame(const std::string &shape, int index, const SFrameRecord &f, int threads, bool *ok) {
        auto say = [&](const char *what, const std::string &extra = std::string()) {
            std::fprintf(stderr, "[%s frame %d] %s %s\n", shape.c_str(), index, what, extra.c_str());
            *ok = false;
        };
        REG_CHECK_MSG(f.preDisplayCalls == 1, "[%s frame %d] preDisplaySetup called %d times", shape.c_str(), index, f.preDisplayCalls);
        // the value is the default before the install
        {
            const SSlot &s = f.slot[P_PRE][0];
            if (s.visits != 1 || s.compared != kNumEarly + kNumLate || !s.valueIsDefault)
                say("preDisplaySetup: the value is not the default", "visits " + std::to_string(s.visits) + " compared " + std::to_string(s.compared));
            for (const std::string &m : s.mismatch)
                say("preDisplaySetup: not the default:", m);
        }
        // the frame-end observer: early members and FrameParams equal, late members complete
        {
            const SSlot &s = f.slot[P_FRAME_END][0];
            if (s.visits != 1 || s.compared != kNumEarly + kNumFrameParams)
                say("frame end: wrong visits or members compared", "visits " + std::to_string(s.visits) + " compared " + std::to_string(s.compared));
            for (const std::string &m : s.mismatch)
                say("frame end: differs from its static:", m);
            if (!s.lateMatches)
                say("frame end: the late members are not the statics");
            if (f.numThreadsAtEnd != threads)
                say("frame end: numThreads", std::to_string(f.numThreadsAtEnd));
        }
        for (int t = 0; t < threads; t++) {
            if (f.created[t] != 1 || f.createValueOk[t] != 1)
                say("create: SHiderFrame::value is not the address of the slot", "thread " + std::to_string(t));
            struct SExpect {
                    int point;
                    int compared;
            };
            for (const SExpect &e : {SExpect{P_CTOR, kNumMembers}, SExpect{P_PREPARE, kNumMembers}, SExpect{P_LOOP_START, kNumMembers},
                                     SExpect{P_LOOP_END, kNumMembers}, SExpect{P_DTOR, kNumMembers}}) {
                const SSlot &s = f.slot[e.point][t];
                const std::string where = std::string(pointName(e.point)) + " thread " + std::to_string(t);
                if (s.visits != 1)
                    say("point not visited exactly once:", where + " visits " + std::to_string(s.visits));
                if (s.compared != e.compared)
                    say("point compared the wrong number of members:", where + " compared " + std::to_string(s.compared));
                for (const std::string &m : s.mismatch)
                    say("differs from its static:", where + " member " + m);
                if (e.point == P_CTOR && !s.lateDefault)
                    say("constructor: the late members are not the default", where);
                if (e.point != P_CTOR && !s.lateMatches)
                    say("the late members are not the statics:", where);
            }
        }
        // the coverage table, from the complete value of thread 0
        const SSlot &s = prepared(f);
        for (const std::string &name : allMemberNames()) {
            g_seen[name].insert(memberBytes(s, name));
            if (memberNonZero(s, name))
                g_nonZero.insert(name);
        }
    }

    void runShape(const SShape &shape) {
        std::string rib;
        for (const SFrame &f : shape.frames)
            rib += frameText(f);
        log().reset();
        const SSession session = renderRib(rib, "hf_" + shape.name + ".rib");
        REG_CHECK_MSG(session.frames.errors() == 0, "[%s] errors:\n%s", shape.name.c_str(), session.frames.text().c_str());
        const SLog &l = log();
        if (l.frames.size() != shape.frames.size()) {
            REG_CHECK_MSG(false, "[%s] %zu frames recorded, %zu expected", shape.name.c_str(), l.frames.size(), shape.frames.size());
            return;
        }
        bool ok = true;
        for (size_t i = 0; i < l.frames.size(); i++) {
            checkFrame(shape.name, (int)i, l.frames[i], shape.frames[i].threads, &ok);
            if (shape.effect)
                shape.effect(l.frames[i], (int)i);
        }
        REG_CHECK_MSG(ok, "[%s] a frame did not record what it should", shape.name.c_str());
    }

#define EFFECT_CHECK(cond) REG_CHECK_MSG((cond), "the shape did not reach the value: %s", #cond)

    std::vector<SShape> shapes() {
        std::vector<SShape> all;
        all.push_back({"defaults", {frame(1, HF_DOUBLE_NAME, "", "hf_defaults.tif")}, nullptr});
        all.push_back({"crop",
                       {frame(1, HF_DOUBLE_NAME, "  CropWindow 0.25 0.75 0.25 0.75\n", "hf_crop.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.xPixels < 32 && prepared(f).value.xPixels > 0); }});
        all.push_back({"bucketsize",
                       {frame(1, HF_DOUBLE_NAME, "  Option \"limits\" \"bucketsize\" [32 8]\n", "hf_bucketsize.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.bucketWidth != prepared(f).value.bucketHeight); }});
        all.push_back({"pixelsamples",
                       {frame(1, HF_DOUBLE_NAME, "  PixelSamples 3 2\n", "hf_pixelsamples.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).params.nx == 3 && prepared(f).params.ny == 2); }});
        all.push_back({"depthfilter-max",
                       {frame(1, HF_DOUBLE_NAME, "  Hider \"" HF_DOUBLE_NAME "\" \"string depthfilter\" [\"max\"]\n", "hf_depthmax.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.depthFilter == DEPTH_MAX); }});
        // midpoint is kept only when a Z output exists (rendererDisplay.cpp: it is DEPTH_MIN otherwise)
        all.push_back({"depthfilter-mid",
                       {frame(1, HF_DOUBLE_NAME, "  Hider \"" HF_DOUBLE_NAME "\" \"string depthfilter\" [\"midpoint\"]\n  Display \"hf_depthmid.tif\" \"file\" \"z\"\n", "")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.depthFilter == DEPTH_MID); }});
        all.push_back({"clipplane",
                       {frame(1, HF_DOUBLE_NAME, "  ClippingPlane 0 0 3  0 0 -1\n", "hf_clipplane.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.clipPlanes != nullptr); }});
        // arbitrary output variables need a hider that declares display-channels: the tsm double does
        all.push_back({"aov",
                       {frame(1, HF_DOUBLE_TSM_NAME, "  Display \"+hf_aov_p.tif\" \"file\" \"P\"\n", "hf_aov.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.numExtraSamples > 0); }});
        all.push_back({"deepshadow",
                       {frame(1, HF_DOUBLE_TSM_NAME, "  Display \"hf_deepshadow.tsm\" \"tsm\" \"z\"\n", "")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK((prepared(f).value.flags & OPTIONS_FLAGS_DEEP_SHADOW_RENDERING) != 0); }});
        all.push_back({"motion",
                       {frame(1, HF_DOUBLE_NAME, "  Shutter 0 1\n  MotionBegin [0 1]\n    Translate 0.1 0 0\n    Translate 0.4 0 0\n  MotionEnd\n", "hf_motion.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK((prepared(f).value.flags & OPTIONS_FLAGS_MOTIONBLUR) != 0); }});
        all.push_back({"orthographic",
                       {frame(1, HF_DOUBLE_NAME, "  Projection \"orthographic\"\n  Clipping 0.5 50\n", "hf_ortho.tif")},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).params.projection == OPTIONS_PROJECTION_ORTHOGRAPHIC); }});
        all.push_back({"limits",
                       {frame(1, HF_DOUBLE_NAME,
                              "  Hider \"" HF_DOUBLE_NAME "\" \"int emit\" [777]\n  Option \"limits\" \"gridsize\" [300]\n  Option \"trace\" \"int maxdepth\" [3]\n",
                              "hf_limits.tif")},
                       [](const SFrameRecord &f, int) {
                           EFFECT_CHECK(prepared(f).value.numEmitPhotons == 777 && prepared(f).value.maxGridSize == 300 && prepared(f).value.maxRayDepth == 3);
                       }});
        all.push_back({"threads4",
                       {frame(1, HF_DOUBLE_NAME, "", "hf_threads4.tif", 4)},
                       [](const SFrameRecord &f, int) { EFFECT_CHECK(prepared(f).value.numThreads == 4); }});
        // the second frame of a session: its values differ from the first frame's, so a stale copy cannot pass
        all.push_back({"second-frame",
                       {frame(1, HF_DOUBLE_NAME, "  PixelSamples 2 2\n  Option \"limits\" \"gridsize\" [200]\n", "hf_second1.tif"),
                        frame(2, HF_DOUBLE_NAME, "  CropWindow 0 0.5 0 0.5\n  Option \"limits\" \"gridsize\" [400]\n", "hf_second2.tif", 2)},
                       [](const SFrameRecord &f, int index) {
                           if (index == 0)
                               EFFECT_CHECK(prepared(f).value.maxGridSize == 200 && prepared(f).params.nx == 2);
                           else
                               EFFECT_CHECK(prepared(f).value.maxGridSize == 400 && prepared(f).params.nx == 1 && prepared(f).value.numThreads == 2);
                       }});
        return all;
    }

    // The members the shapes vary on purpose: each must be seen with two different values at prepareToRender()
    const char *const kMustVary[] = {"flags", "numThreads", "maxGridSize", "maxRayDepth", "numEmitPhotons", "numSamples", "numExtraSamples", "depthFilter",
                                     "pixelLeft", "pixelTop", "clipMin", "clipMax", "xPixels", "yPixels", "xBuckets", "yBuckets",
                                     "bucketWidth", "bucketHeight", "clipPlanes", "pixelXsamples", "pixelYsamples", "projection", "imagePlane", "dSampledx"};

} // namespace

int main() {
    hftest::CFrameEndObserverGuard observer; // a test seam reused only to observe the frame end; the previous observer is put back on exit

    for (const SShape &shape : shapes())
        runShape(shape);

    // the coverage table
    REG_CHECK_MSG(allMemberNames().size() == (size_t)kNumMembers, "the double knows %zu members", allMemberNames().size());
    for (const std::string &name : allMemberNames())
        REG_CHECK_MSG(g_nonZero.count(name) == 1, "member %s was never seen non-zero: no shape tests its copy", name.c_str());
    for (const char *name : kMustVary)
        REG_CHECK_MSG(g_seen[name].size() >= 2, "member %s was seen with one value only: the shapes do not vary it", name);
    // DEPTH_MIN is 0, so "seen non-zero" above is "left DEPTH_MIN"; the max and the midpoint shapes must both have been seen
    REG_CHECK_MSG(g_seen["depthFilter"].size() >= 3, "depthFilter was seen with %zu values (min, max and midpoint expected)", g_seen["depthFilter"].size());

    return finish("HiderFrame_EqualsCore");
}
