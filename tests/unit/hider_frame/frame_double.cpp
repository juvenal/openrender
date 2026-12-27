/**
 * Project: openRender
 *
 * File: frame_double.cpp
 *
 * Description:
 *   Spec 063 (hider frame value): the test double hiders and the recording of the comparison points (see frame_double.h).
 *   This file is linked into the test executables that need a hider from outside the core; nothing in src/ names it. It names
 *   CRenderer statics, as a test may.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "frame_double.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

#include "emitterRegistry.h"
#include "frameParams.h"
#include "hider.h"
#include "hiderAbi.hpp"
#include "hiderPeers.h"
#include "renderer.h"
#include "transport/capability.h"

namespace hftest {

    SLog &log() {
        static SLog l;
        return l;
    }

    const char *pointName(int point) {
        static const char *names[NUM_POINTS] = {"preDisplaySetup", "constructor", "prepareToRender", "loop start", "loop end", "destructor", "frame end"};
        return point >= 0 && point < NUM_POINTS ? names[point] : "?";
    }

    namespace {

        // The record of the current frame. A new one is opened by the first main-thread event of a frame; the render threads
        // reach it after that, and nothing is added to the vector while they run.
        SFrameRecord &current() {
            SLog &l = log();
            if (l.frames.empty() || l.frames.back().number != CRenderer::frame) {
                l.frames.emplace_back();
                l.frames.back().number = CRenderer::frame;
            }
            return l.frames.back();
        }

        bool allZero(const void *p, size_t n) {
            const unsigned char *b = static_cast<const unsigned char *>(p);
            for (size_t i = 0; i < n; i++)
                if (b[i] != 0)
                    return false;
            return true;
        }

        // Member by member, never the whole object (padding)
        struct SCompare {
                SSlot &slot;
                void same(const char *name, const void *a, const void *b, size_t n) {
                    ++slot.compared;
                    if (std::memcmp(a, b, n) != 0)
                        slot.mismatch.push_back(name);
                }
        };

// The type of the member must be the type of the static (the data model: every field has the type of the static it copies)
#define HF_MEMBER(name)                                                                                                 \
    do {                                                                                                                \
        static_assert(std::is_same_v<decltype(v.name), std::remove_cv_t<decltype(CRenderer::name)>>, "type of " #name); \
        c.same(#name, &v.name, &CRenderer::name, sizeof(v.name));                                                       \
    } while (0)

        // The 35 early members
        void compareEarly(SCompare &c, const CHiderFrameValue &v) {
            HF_MEMBER(flags);
            HF_MEMBER(numThreads);
            HF_MEMBER(maxGridSize);
            HF_MEMBER(maxRayDepth);
            HF_MEMBER(shootStep);
            HF_MEMBER(numEmitPhotons);
            HF_MEMBER(numSamples);
            HF_MEMBER(numExtraSamples);
            HF_MEMBER(xSampleOffset);
            HF_MEMBER(ySampleOffset);
            HF_MEMBER(xPixels);
            HF_MEMBER(yPixels);
            HF_MEMBER(pixelLeft);
            HF_MEMBER(pixelTop);
            HF_MEMBER(clipMin);
            HF_MEMBER(clipMax);
            HF_MEMBER(sampleClipLeft);
            HF_MEMBER(sampleClipRight);
            HF_MEMBER(sampleClipTop);
            HF_MEMBER(sampleClipBottom);
            HF_MEMBER(opacityThreshold);
            HF_MEMBER(zvisibilityThreshold);
            HF_MEMBER(depthFilter);
            HF_MEMBER(xBuckets);
            HF_MEMBER(yBuckets);
            HF_MEMBER(xBucketsMinusOne);
            HF_MEMBER(yBucketsMinusOne);
            HF_MEMBER(bucketWidth);
            HF_MEMBER(bucketHeight);
            HF_MEMBER(invBucketSampleWidth);
            HF_MEMBER(invBucketSampleHeight);
            HF_MEMBER(clipPlanes);
            HF_MEMBER(root);
            HF_MEMBER(world);
            // the value holds the address of the core's mutex
            TMutex *mutex = &CRenderer::hierarchyMutex;
            c.same("hierarchyMutex", &v.hierarchyMutex, &mutex, sizeof(mutex));
        }

        // The 3 late members
        void compareLate(SCompare &c, const CHiderFrameValue &v) {
            HF_MEMBER(worldBmin);
            HF_MEMBER(worldBmax);
            HF_MEMBER(allLights);
        }

        bool lateMatchesStatics(const CHiderFrameValue &v) {
            return std::memcmp(v.worldBmin, CRenderer::worldBmin, sizeof(vector)) == 0 && std::memcmp(v.worldBmax, CRenderer::worldBmax, sizeof(vector)) == 0 &&
                   v.allLights == CRenderer::allLights;
        }

        bool lateIsDefault(const CHiderFrameValue &v) {
            return allZero(v.worldBmin, sizeof(vector)) && allZero(v.worldBmax, sizeof(vector)) && v.allLights == nullptr;
        }

        // The 7 members that FrameParams holds, compared with the statics they replace
        void compareParams(SCompare &c, SSlot &s) {
            const openrender::FrameParams &fp = openrender::frameParams();
            s.params = {fp.sampling.nx, fp.sampling.ny, fp.imagePlane, fp.invImagePlane, fp.dSampledx, fp.dSampledy, fp.projection};
            const int projection = static_cast<int>(CRenderer::projection);
            c.same("pixelXsamples", &fp.sampling.nx, &CRenderer::pixelXsamples, sizeof(int));
            c.same("pixelYsamples", &fp.sampling.ny, &CRenderer::pixelYsamples, sizeof(int));
            c.same("imagePlane", &fp.imagePlane, &CRenderer::imagePlane, sizeof(float));
            c.same("invImagePlane", &fp.invImagePlane, &CRenderer::invImagePlane, sizeof(float));
            c.same("dSampledx", &fp.dSampledx, &CRenderer::dSampledx, sizeof(float));
            c.same("dSampledy", &fp.dSampledy, &CRenderer::dSampledy, sizeof(float));
            c.same("projection", &fp.projection, &projection, sizeof(int));
        }

        // Every member of the value is zero, null or DEPTH_MIN (the default of the slot)
        void checkDefault(SSlot &s, const CHiderFrameValue &v) {
            s.valueIsDefault = true;
            for (const SMemberView &m : valueMembers(v)) {
                ++s.compared;
                if (!allZero(m.address, m.size)) {
                    s.valueIsDefault = false;
                    s.mismatch.push_back(m.name);
                }
            }
        }

        // Reads the value where a hider reads it and compares it. `thread` is the slot.
        void record(int point, int thread) {
            SFrameRecord &f = current();
            SSlot &s = f.slot[point][thread];
            const CHiderFrameValue &v = hiderFrameValue();
            ++s.visits;
            s.compared = 0;
            s.value = v;
            s.lateMatches = lateMatchesStatics(v);
            s.lateDefault = lateIsDefault(v);
            SCompare c{s};
            if (point == P_PRE) {
                checkDefault(s, v);
                return;
            }
            compareEarly(c, v);
            compareParams(c, s);
            if (point == P_CTOR) {
                // between the two installs: the late members are the default (and the statics are not)
                for (const char *name : {"worldBmin", "worldBmax", "allLights"}) {
                    ++s.compared;
                    if (!s.lateDefault)
                        s.mismatch.push_back(std::string(name) + " (not the default before the second install)");
                }
            }
            else if (point != P_FRAME_END) {
                compareLate(c, v);
            }
        }

        class CFrameHider : public CHider {
            public:
                explicit CFrameHider(int thread) : CHider(thread), slotThread(thread) { record(P_CTOR, slotThread); }
                ~CFrameHider() override { record(P_DTOR, slotThread); }

                void prepareToRender() override { record(P_PREPARE, slotThread); }

                void renderingLoop() override {
                    record(P_LOOP_START, slotThread);
                    CRenderer::CJob job;
                    while (true) {
                        CRenderer::dispatchJob(context.thread, job);
                        if (job.type == CRenderer::CJob::TERMINATE)
                            break;
                        if (job.type == CRenderer::CJob::BUCKET) {
                            // the bucket bookkeeping of the real hiders: the next call asks for the following bucket
                            context.currentXBucket++;
                            if (context.currentXBucket == CRenderer::xBuckets) {
                                context.currentXBucket = 0;
                                context.currentYBucket++;
                            }
                        }
                    }
                    record(P_LOOP_END, slotThread);
                }

            private:
                int slotThread;
        };

        const OrCapability kProvides[] = {{OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};
        const OrCapability kProvidesTsm[] = {{OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)},
                                             {OR_CAP_DISPLAY_CHANNELS, OR_ABI_VERSION(1, 0, 0)},
                                             {OR_CAP_DEEP_SHADOW_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};

        OrStatus preDisplaySetup(void) {
            SFrameRecord &f = current();
            ++f.preDisplayCalls;
            record(P_PRE, 0);
            return OR_STATUS_OK;
        }

        OrHiderInstance *create(const OrHiderCreateInfo *info, bool failThread1) {
            SFrameRecord &f = current();
            const int t = info->thread;
            if (t < kMaxThreads) {
                ++f.created[t];
                const CHiderFrameValue *v = frameOf(info->frame).value;
                f.createValueOk[t] = (v != nullptr && v == &hiderFrameValue()) ? 1 : -1;
            }
            if (failThread1 && t == 1)
                return nullptr;
            return instanceOf(new CFrameHider(t));
        }

        OrHiderInstance *createPlain(const OrHiderCreateInfo *info) { return create(info, false); }
        OrHiderInstance *createNull1(const OrHiderCreateInfo *info) { return create(info, true); }

        void destroy(OrHiderInstance *instance) {
            delete hiderOf(instance); // the destructor records
        }

        const OrHiderTable *plainTable() {
            static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, HF_DOUBLE_NAME, nullptr, 0, kProvides, 1, OR_HIDER_DISPATCH_BUCKETS, preDisplaySetup, createPlain, destroy};
            return &table;
        }

        const OrHiderTable *tsmTable() {
            static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, HF_DOUBLE_TSM_NAME, nullptr, 0, kProvidesTsm, 3, OR_HIDER_DISPATCH_BUCKETS, preDisplaySetup, createPlain, destroy};
            return &table;
        }

        const OrHiderTable *null1Table() {
            static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, HF_DOUBLE_NULL1_NAME, nullptr, 0, kProvides, 1, OR_HIDER_DISPATCH_BUCKETS, preDisplaySetup, createNull1, destroy};
            return &table;
        }

        // The frame-end observer: runs from endFrame() on every path, before the hiders are destroyed
        void frameEnd(const CEmitterRegistry &) {
            SFrameRecord &f = current();
            f.numThreadsAtEnd = CRenderer::numThreads;
            record(P_FRAME_END, 0);
        }

        // (name, address, size) of the seven members FrameParams holds, in a slot
        std::vector<SMemberView> paramsMembers(const SParamsSeven &p) {
            return {{"pixelXsamples", &p.nx, sizeof(p.nx)},
                    {"pixelYsamples", &p.ny, sizeof(p.ny)},
                    {"imagePlane", &p.imagePlane, sizeof(p.imagePlane)},
                    {"invImagePlane", &p.invImagePlane, sizeof(p.invImagePlane)},
                    {"dSampledx", &p.dSampledx, sizeof(p.dSampledx)},
                    {"dSampledy", &p.dSampledy, sizeof(p.dSampledy)},
                    {"projection", &p.projection, sizeof(p.projection)}};
        }

        std::vector<SMemberView> allViews(const SSlot &s) {
            std::vector<SMemberView> all = valueMembers(s.value);
            for (const SMemberView &m : paramsMembers(s.params))
                all.push_back(m);
            return all;
        }

    } // namespace

#define HF_VIEW(name) {#name, &v.name, sizeof(v.name)}

    std::vector<SMemberView> valueMembers(const CHiderFrameValue &v) {
        return {HF_VIEW(flags), HF_VIEW(numThreads), HF_VIEW(maxGridSize), HF_VIEW(maxRayDepth), HF_VIEW(shootStep), HF_VIEW(numEmitPhotons),
                HF_VIEW(numSamples), HF_VIEW(numExtraSamples), HF_VIEW(xSampleOffset), HF_VIEW(ySampleOffset), HF_VIEW(xPixels), HF_VIEW(yPixels),
                HF_VIEW(pixelLeft), HF_VIEW(pixelTop), HF_VIEW(clipMin), HF_VIEW(clipMax), HF_VIEW(sampleClipLeft), HF_VIEW(sampleClipRight),
                HF_VIEW(sampleClipTop), HF_VIEW(sampleClipBottom), HF_VIEW(opacityThreshold), HF_VIEW(zvisibilityThreshold), HF_VIEW(depthFilter),
                HF_VIEW(xBuckets), HF_VIEW(yBuckets), HF_VIEW(xBucketsMinusOne), HF_VIEW(yBucketsMinusOne), HF_VIEW(bucketWidth), HF_VIEW(bucketHeight),
                HF_VIEW(invBucketSampleWidth), HF_VIEW(invBucketSampleHeight), HF_VIEW(clipPlanes), HF_VIEW(root), HF_VIEW(world),
                HF_VIEW(hierarchyMutex), HF_VIEW(worldBmin), HF_VIEW(worldBmax), HF_VIEW(allLights)};
    }

    std::vector<std::string> allMemberNames() {
        CHiderFrameValue v{};
        std::vector<std::string> names;
        for (const SMemberView &m : valueMembers(v))
            names.push_back(m.name);
        SParamsSeven p{};
        for (const SMemberView &m : paramsMembers(p))
            names.push_back(m.name);
        return names;
    }

    bool memberNonZero(const SSlot &s, const std::string &name) {
        for (const SMemberView &m : allViews(s))
            if (name == m.name)
                return !allZero(m.address, m.size);
        return false;
    }

    std::string memberBytes(const SSlot &s, const std::string &name) {
        for (const SMemberView &m : allViews(s))
            if (name == m.name) {
                std::string out;
                char buf[4];
                for (size_t i = 0; i < m.size; i++) {
                    std::snprintf(buf, sizeof(buf), "%02x", static_cast<const unsigned char *>(m.address)[i]);
                    out += buf;
                }
                return out;
            }
        return std::string();
    }

    CFrameEndObserverGuard::CFrameEndObserverGuard() : previous(emitterRegistryObserver()) {
        // A test seam reused only to observe the frame end: it runs from endFrame() on every path, a refused and an aborted frame included
        setEmitterRegistryObserver(frameEnd);
    }

    CFrameEndObserverGuard::~CFrameEndObserverGuard() {
        setEmitterRegistryObserver(previous);
    }

} // namespace hftest

OR_REGISTER_HIDER(hftest::plainTable)
OR_REGISTER_HIDER(hftest::tsmTable)
OR_REGISTER_HIDER(hftest::null1Table)
