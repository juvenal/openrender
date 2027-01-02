/**
 * Project: openRender
 *
 * File: test_hider_host_lifetime.cpp
 *
 * Description:
 *   Spec 064 (hider host interface), FR-015: HiderHost_Lifetime. The frame's host is installed before the first hider is built and stays
 *   until the last is destroyed, so a hider's constructor, loop and destructor may use it; it is the default again before every frame's
 *   displays start and after RiEnd. Three kinds of session, as spec 063's HiderFrame_Lifetime has:
 *     (a) two frames that render (the second with two threads);
 *     (b) a refused frame (the double with Integrator "direct": it provides no light-sampling): no hider is built, so the frame-end
 *         observer sees the host installed, then a frame that renders;
 *     (c) a frame aborted while the second hider is built (two threads): the first hider, destroyed by the abort branch, sees the host
 *         installed; then a frame that renders.
 *   Every point reports how often it was visited, so a path that never ran fails.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <map>
#include <string>
#include <vector>

#include "emitterRegistry.h"
#include "hider.h"
#include "hiderAbi.hpp"
#include "hiderFrameValue.h"
#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"
#include "ri.h"
#include "transport/capability.h"

using namespace regtest;

#define HL_NAME "hhlife"
#define HL_NULL1_NAME "hhlife-null1"

namespace {

    enum EPoint { P_PRE,
                  P_CTOR,
                  P_LOOP,
                  P_DTOR,
                  P_FRAME_END,
                  NUM_POINTS };
    const char *kPointNames[NUM_POINTS] = {"preDisplaySetup", "constructor", "loop", "destructor", "frame end"};

    struct SSeen {
            int visits = 0;
            IHiderHost *host = nullptr;
            const OrTransportFilm *film = nullptr;
            bool work = false; // the host answered nextWork (the loop point)
    };

    struct SFrameRec {
            int number = 0;
            SSeen at[NUM_POINTS][2];
            int created[2] = {0, 0};
    };

    std::vector<SFrameRec> &frames() {
        static std::vector<SFrameRec> f;
        return f;
    }

    SFrameRec &current() {
        auto &f = frames();
        if (f.empty() || f.back().number != CRenderer::frame) {
            f.emplace_back();
            f.back().number = CRenderer::frame;
        }
        return f.back();
    }

    void see(EPoint point, int thread) {
        SSeen &s = current().at[point][thread];
        ++s.visits;
        s.host = &hiderHost();
        s.film = &hiderFilm();
    }

    class CLifeHider : public CHider {
        public:
            explicit CLifeHider(int thread) : CHider(thread), slot_(thread) { see(P_CTOR, slot_); }
            ~CLifeHider() override { see(P_DTOR, slot_); }

            void prepareToRender() override {}

            void renderingLoop() override {
                see(P_LOOP, slot_);
                // A hider reports the bucket it finished by stepping past it (the dispatcher starts its search from there), as the
                // raytrace hider does; with no step the dispatcher would hand the same bucket out forever
                while (true) {
                    const SHiderWorkUnit unit = hiderHost().nextWork(context.thread);
                    if (unit.kind == SHiderWorkUnit::End)
                        break;
                    context.currentXBucket = unit.xBucket + 1;
                    context.currentYBucket = unit.yBucket;
                    if (context.currentXBucket == hiderFrameValue().xBuckets) {
                        context.currentXBucket = 0;
                        context.currentYBucket++;
                    }
                }
            }

        private:
            int slot_;
    };

    const OrCapability kProvides[] = {{OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};

    OrStatus preDisplay(void) {
        see(P_PRE, 0);
        return OR_STATUS_OK;
    }

    OrHiderInstance *create(const OrHiderCreateInfo *info, bool failThread1) {
        if (info->thread < 2)
            ++current().created[info->thread];
        if (failThread1 && info->thread == 1)
            return nullptr;
        return instanceOf(new CLifeHider(info->thread));
    }
    OrHiderInstance *createPlain(const OrHiderCreateInfo *info) { return create(info, false); }
    OrHiderInstance *createNull1(const OrHiderCreateInfo *info) { return create(info, true); }
    void destroy(OrHiderInstance *instance) { delete hiderOf(instance); }

    const OrHiderTable *plainTable() {
        static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, HL_NAME, nullptr, 0, kProvides, 1, OR_HIDER_DISPATCH_BUCKETS, preDisplay, createPlain, destroy};
        return &table;
    }
    const OrHiderTable *null1Table() {
        static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, HL_NULL1_NAME, nullptr, 0, kProvides, 1, OR_HIDER_DISPATCH_BUCKETS, preDisplay, createNull1, destroy};
        return &table;
    }

    // Runs from endFrame() on every path, before the hiders are destroyed
    void frameEnd(const CEmitterRegistry &) {
        see(P_FRAME_END, 0);
    }

    SFrame frame(int number, const std::string &statements, const std::string &image, int threads = 1) {
        SFrame f;
        f.number = number;
        f.statements = statements;
        f.image = image;
        f.threads = threads;
        return f;
    }

    bool installed(const SSeen &s) {
        return s.host != nullptr && s.host != hhtest::defaultHost();
    }

    void checkRendered(const char *what, const SFrameRec &f, int threads) {
        const SSeen &pre = f.at[P_PRE][0];
        REG_CHECK_MSG(pre.visits == 1 && pre.host == hhtest::defaultHost(), "[%s] preDisplaySetup: visits %d, the host of an earlier frame is still installed", what, pre.visits);
        const SSeen &end = f.at[P_FRAME_END][0];
        REG_CHECK_MSG(end.visits == 1 && installed(end), "[%s] frame end: visits %d, installed %d", what, end.visits, (int)installed(end));
        for (int t = 0; t < threads; t++) {
            for (int point : {P_CTOR, P_LOOP, P_DTOR}) {
                const SSeen &s = f.at[point][t];
                REG_CHECK_MSG(s.visits == 1 && installed(s), "[%s] %s thread %d: visits %d, installed %d", what, kPointNames[point], t, s.visits, (int)installed(s));
                REG_CHECK_MSG(s.host == end.host, "[%s] %s thread %d: not the host of the frame end", what, kPointNames[point], t);
                REG_CHECK_MSG(s.film != nullptr, "[%s] %s thread %d: no film", what, kPointNames[point], t);
            }
        }
    }

    void sessionTwoFrames() {
        frames().clear();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HL_NAME "\"\n", "hh_life_a1.tif")) +
                                         frameText(frame(2, "  Hider \"" HL_NAME "\"\n  PixelSamples 2 2\n", "hh_life_a2.tif", 2)),
                                     "hh_life_a.rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[two frames] errors:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(frames().size() == 2, "[two frames] %zu frames recorded", frames().size());
        if (frames().size() == 2) {
            checkRendered("two frames, frame 1", frames()[0], 1);
            checkRendered("two frames, frame 2", frames()[1], 2);
        }
        REG_CHECK_MSG(&hiderHost() == hhtest::defaultHost() && &hiderFilm() == hhtest::defaultFilm(), "[two frames] not the default after RiEnd");
    }

    void sessionRefused() {
        frames().clear();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HL_NAME "\"\n  Integrator \"direct\"\n", "hh_life_b1.tif")) +
                                         frameText(frame(2, "  Hider \"" HL_NAME "\"\n  Integrator \"classic\"\n", "hh_life_b2.tif")),
                                     "hh_life_b.rib");
        REG_CHECK_MSG(s.frames.errors() == 1, "[refused] expected one error (the pair refusal), got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(frames().size() == 2, "[refused] %zu frames recorded", frames().size());
        if (frames().size() == 2) {
            const SFrameRec &f = frames()[0];
            // the frame builds nothing: no hider, no render thread; the host is installed all the same, until the frame's end
            for (int point : {P_PRE, P_CTOR, P_LOOP, P_DTOR})
                REG_CHECK_MSG(f.at[point][0].visits == 0, "[refused] %s was reached", kPointNames[point]);
            REG_CHECK_MSG(f.at[P_FRAME_END][0].visits == 1 && installed(f.at[P_FRAME_END][0]), "[refused] the host is not installed at the frame end");
            checkRendered("refused, the frame after it", frames()[1], 1);
        }
        REG_CHECK_MSG(&hiderHost() == hhtest::defaultHost() && &hiderFilm() == hhtest::defaultFilm(), "[refused] not the default after RiEnd");
    }

    void sessionAborted() {
        frames().clear();
        const SSession s = renderRib(frameText(frame(1, "  Hider \"" HL_NULL1_NAME "\"\n", "hh_life_c1.tif", 2)) + frameText(frame(2, "  Hider \"" HL_NAME "\"\n", "hh_life_c2.tif")),
                                     "hh_life_c.rib");
        REG_CHECK_MSG(s.frames.errors() == 1, "[aborted] expected one error (the hider that could not be created), got:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(frames().size() == 2, "[aborted] %zu frames recorded", frames().size());
        if (frames().size() == 2) {
            const SFrameRec &f = frames()[0];
            REG_CHECK_MSG(f.created[0] == 1 && f.created[1] == 1, "[aborted] create reached for threads %d and %d", f.created[0], f.created[1]);
            // thread 0's hider was built and is destroyed by the abort branch: it sees the host; thread 1's was never built; nothing ran
            REG_CHECK_MSG(f.at[P_CTOR][0].visits == 1 && installed(f.at[P_CTOR][0]) && f.at[P_CTOR][1].visits == 0, "[aborted] constructors: %d and %d", f.at[P_CTOR][0].visits, f.at[P_CTOR][1].visits);
            REG_CHECK_MSG(f.at[P_DTOR][0].visits == 1 && installed(f.at[P_DTOR][0]) && f.at[P_DTOR][1].visits == 0, "[aborted] destructors: %d and %d", f.at[P_DTOR][0].visits, f.at[P_DTOR][1].visits);
            REG_CHECK_MSG(f.at[P_LOOP][0].visits == 0, "[aborted] the loop ran");
            REG_CHECK_MSG(f.at[P_FRAME_END][0].visits == 1 && installed(f.at[P_FRAME_END][0]), "[aborted] the host is not installed at the frame end");
            checkRendered("aborted, the frame after it", frames()[1], 1);
        }
        REG_CHECK_MSG(&hiderHost() == hhtest::defaultHost() && &hiderFilm() == hhtest::defaultFilm(), "[aborted] not the default after RiEnd");
    }

    // The observer seam is put back on exit
    struct SObserverGuard {
            EmitterRegistryObserver previous;
            SObserverGuard() : previous(emitterRegistryObserver()) { setEmitterRegistryObserver(frameEnd); }
            ~SObserverGuard() { setEmitterRegistryObserver(previous); }
    };

} // namespace

OR_REGISTER_HIDER(plainTable)
OR_REGISTER_HIDER(null1Table)

int main() {
    SObserverGuard observer;

    REG_CHECK_MSG(&hiderHost() == hhtest::defaultHost(), "not the default before any session");
    sessionTwoFrames();
    sessionRefused();
    sessionAborted();
    return finish("HiderHost_Lifetime");
}
