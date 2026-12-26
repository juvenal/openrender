/**
 * Project: openRender
 *
 * File: test_hider_frame_default.cpp
 *
 * Description:
 *   Spec 063 (hider frame value), FR-002 and FR-014: HiderFrame_Default. With nothing installed hiderFrameValue() is never null and
 *   every member is zero, null or DEPTH_MIN (the enumerator 0); an installed value reads back bit for bit, member by member (the
 *   late members stay at their default until installHiderFrameScene()); after uninstallHiderFrameValue() the value is the default
 *   again and the slot is at the same address (SHiderFrame::value holds that address). Members are compared one at a time, never
 *   as a whole object: the padding of an assigned struct is not defined. No frame is rendered.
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
#include <cstring>
#include <string>
#include <type_traits>

#include "frame_double.h"
#include "hiderFrameValue.h"
#include "registry_testing.h"

using namespace regtest;
using namespace hftest;

static_assert(std::is_trivially_copyable_v<CHiderFrameValue>, "the value is a plain aggregate");
static_assert(DEPTH_MIN == 0, "the default of depthFilter is the first enumerator");

namespace {

    // A value whose every early member differs from zero and from every other member
    CHiderFrameValue earlyValue() {
        CHiderFrameValue f{};
        f.flags = 0x1234u;
        f.numThreads = 3;
        f.maxGridSize = 289;
        f.maxRayDepth = 7;
        f.shootStep = 51;
        f.numEmitPhotons = 4001;
        f.numSamples = 5;
        f.numExtraSamples = 2;
        f.xSampleOffset = 4;
        f.ySampleOffset = 6;
        f.xPixels = 97;
        f.yPixels = 61;
        f.pixelLeft = -1.3125f;
        f.pixelTop = 0.6875f;
        f.clipMin = 0.0125f;
        f.clipMax = 1234.5f;
        f.sampleClipLeft = -3.25f;
        f.sampleClipRight = 99.5f;
        f.sampleClipTop = -2.75f;
        f.sampleClipBottom = 60.25f;
        f.opacityThreshold[0] = 0.5f;
        f.opacityThreshold[1] = 0.625f;
        f.opacityThreshold[2] = 0.75f;
        f.zvisibilityThreshold[0] = 0.125f;
        f.zvisibilityThreshold[1] = 0.25f;
        f.zvisibilityThreshold[2] = 0.375f;
        f.depthFilter = DEPTH_AVG;
        f.xBuckets = 9;
        f.yBuckets = 5;
        f.xBucketsMinusOne = 8;
        f.yBucketsMinusOne = 4;
        f.bucketWidth = 32;
        f.bucketHeight = 16;
        f.invBucketSampleWidth = 0.0078125f;
        f.invBucketSampleHeight = 0.015625f;
        static char anchors[8];
        f.clipPlanes = reinterpret_cast<COptions::CClipPlane *>(&anchors[0]);
        f.root = reinterpret_cast<CObject *>(&anchors[1]);
        f.world = reinterpret_cast<CXform *>(&anchors[2]);
        f.hierarchyMutex = reinterpret_cast<TMutex *>(&anchors[3]);
        return f;
    }

    const float kBmin[3] = {-4.5f, -3.5f, -2.5f};
    const float kBmax[3] = {5.5f, 6.5f, 7.5f};

    bool zero(const SMemberView &m) {
        const unsigned char *b = static_cast<const unsigned char *>(m.address);
        for (size_t i = 0; i < m.size; i++)
            if (b[i] != 0)
                return false;
        return true;
    }

    // Counts the members of the installed value that are not the default
    int notDefault(const char *what) {
        int n = 0;
        for (const SMemberView &m : valueMembers(hiderFrameValue()))
            if (!zero(m)) {
                std::fprintf(stderr, "[%s] %s is not the default\n", what, m.name);
                ++n;
            }
        return n;
    }

    // Member by member comparison of the installed value with `want`; the members named in `skipLate` are not compared
    int differing(const char *what, const CHiderFrameValue &want, bool late) {
        const std::vector<SMemberView> got = valueMembers(hiderFrameValue());
        const std::vector<SMemberView> exp = valueMembers(want);
        REG_CHECK_MSG(got.size() == (size_t)(kNumEarly + kNumLate) && exp.size() == got.size(), "[%s] the double lists %zu members", what, got.size());
        int n = 0;
        for (size_t i = 0; i < got.size(); i++) {
            const bool isLate = (int)i >= kNumEarly;
            if (isLate && !late)
                continue;
            if (std::memcmp(got[i].address, exp[i].address, got[i].size) != 0) {
                std::fprintf(stderr, "[%s] %s differs\n", what, got[i].name);
                ++n;
            }
        }
        return n;
    }

} // namespace

int main() {
    const CHiderFrameValue *slot = &hiderFrameValue();
    REG_CHECK_MSG(slot != nullptr, "hiderFrameValue() is null");

    // nothing installed: the default, member by member
    REG_CHECK_MSG(notDefault("nothing installed") == 0, "the value is not the default with nothing installed");
    REG_CHECK_MSG(hiderFrameValue().depthFilter == DEPTH_MIN, "depthFilter is not DEPTH_MIN");

    // the first install carries the early members; the late members stay at their default
    const CHiderFrameValue early = earlyValue();
    installHiderFrameValue(early);
    REG_CHECK_MSG(&hiderFrameValue() == slot, "the slot moved at the first install");
    REG_CHECK_MSG(differing("first install", early, false) == 0, "an early member did not read back");
    REG_CHECK_MSG(hiderFrameValue().depthFilter == DEPTH_AVG, "depthFilter did not read back");
    REG_CHECK_MSG(hiderFrameValue().worldBmin[0] == 0 && hiderFrameValue().worldBmax[2] == 0 && hiderFrameValue().allLights == nullptr,
                  "the late members are not the default between the two installs");

    // the second install carries the world bound and the light list, and changes nothing else
    CHiderFrameValue complete = early;
    complete.worldBmin[0] = kBmin[0];
    complete.worldBmin[1] = kBmin[1];
    complete.worldBmin[2] = kBmin[2];
    complete.worldBmax[0] = kBmax[0];
    complete.worldBmax[1] = kBmax[1];
    complete.worldBmax[2] = kBmax[2];
    static char lights[1];
    complete.allLights = reinterpret_cast<CArray<CShaderInstance *> *>(&lights[0]);
    installHiderFrameScene(kBmin, kBmax, complete.allLights);
    REG_CHECK_MSG(&hiderFrameValue() == slot, "the slot moved at the second install");
    REG_CHECK_MSG(differing("second install", complete, true) == 0, "a member did not read back after the second install");

    // the uninstall is the default again, at the same address
    uninstallHiderFrameValue();
    REG_CHECK_MSG(&hiderFrameValue() == slot, "the slot moved at the uninstall");
    REG_CHECK_MSG(notDefault("after the uninstall") == 0, "the value is not the default after the uninstall");

    // a second frame installs again from the default
    installHiderFrameValue(early);
    REG_CHECK_MSG(differing("second frame", early, false) == 0, "an early member did not read back in a second frame");
    uninstallHiderFrameValue();
    REG_CHECK_MSG(notDefault("after the second uninstall") == 0, "the value is not the default after the second uninstall");

    return finish("HiderFrame_Default");
}
