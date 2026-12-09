/**
 * Project: openRender
 *
 * File: test_raster_shaded_flags.cpp
 *
 * Description:
 *   CRasterGrid::publishShaded() (GitHub #112): the bits shading decides (RASTER_TRANSPARENT, RASTER_MATTE,
 *   RASTER_LOD) become visible in the same store that clears RASTER_UNSHADED. The draw switch of the
 *   stochastic hider has no function for RASTER_UNSHADED together with any of them (cases 10, 11, 14, 15, ...
 *   of stochasticPrimitives.h are a bare `break;`), so a thread that loaded the flags between two stores
 *   drew nothing and the grid was missing from its bucket.
 *
 *   One thread publishes grid after grid while other threads load the flags unlocked, as the draw dispatch
 *   does, and check every value they see against the dispatch table: never UNSHADED with a result bit, and
 *   a value without UNSHADED always carries the result bits.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

#include "reyes.h"

namespace {
    // CRasterGrid is protected in CReyes: a type that names it
    struct Access : CReyes {
            using Grid = CReyes::CRasterGrid;
    };

    const int kResult = RASTER_TRANSPARENT | RASTER_MATTE | RASTER_LOD;
    const int kCleared = RASTER_UNSHADED | RASTER_SHADE_HIDDEN | RASTER_SHADE_BACKFACE | RASTER_UNDERCULL;

    // The dispatch of stochasticPrimitives.h draws a value whose RASTER_UNSHADED is set only when none of the result bits is
    bool dispatchDraws(int f) {
        return !((f & RASTER_UNSHADED) && (f & kResult));
    }
}

int main() {
    int failures = 0;

    // The final value: the persistent bits stay, the cleared ones go, the result bits arrive
    {
        Access::Grid g;
        g.flags = RASTER_MOVING | RASTER_UNSHADED | RASTER_SHADE_HIDDEN | RASTER_UNDERCULL;
        g.publishShaded(RASTER_TRANSPARENT | RASTER_LOD);
        const int want = RASTER_MOVING | RASTER_TRANSPARENT | RASTER_LOD;
        if (g.flags.load() != want) {
            std::printf("FAIL final value %x, want %x\n", g.flags.load(), want);
            ++failures;
        }
        g.flags = RASTER_UNSHADED;
        g.publishShaded(0);
        if (g.flags.load() != 0) {
            std::printf("FAIL opaque grid %x, want 0\n", g.flags.load());
            ++failures;
        }
    }

    // No intermediate value is ever seen
    {
        const int kGrids = 20000;
        Access::Grid g;
        std::atomic<bool> go{false}, done{false};
        std::atomic<long> bad{0}, seenShaded{0};

        std::vector<std::thread> readers;
        for (int t = 0; t < 3; t++)
            readers.emplace_back([&] {
                while (!go.load())
                    std::this_thread::yield();
                while (!done.load(std::memory_order_acquire)) {
                    const int f = g.flags.load(std::memory_order_acquire);
                    std::this_thread::yield(); // a host with fewer cores than threads must still let the writer run
                    if (!dispatchDraws(f))
                        bad++;
                    if (!(f & RASTER_UNSHADED)) {
                        seenShaded++;
                        if ((f & kResult) != kResult)
                            bad++;
                    }
                }
            });

        go = true;
        for (int i = 0; i < kGrids; i++) {
            // A fresh unshaded grid, then shaded and published (the writer holds the grid's mutex in the renderer)
            g.flags.store(RASTER_UNSHADED | RASTER_SHADE_HIDDEN | RASTER_MOVING, std::memory_order_release);
            for (int spin = 0; spin < 20; spin++)
                std::this_thread::yield();
            g.publishShaded(kResult);
        }
        done = true;
        for (auto &r : readers)
            r.join();

        if (bad.load() != 0) {
            std::printf("FAIL %ld loads saw a value the draw dispatch drops (or a shaded value without its result bits)\n", bad.load());
            ++failures;
        }
        (void)kCleared;
        std::printf("loads of a published value: %ld\n", seenShaded.load());
    }

    if (failures == 0)
        std::printf("PASS\n");
    return failures == 0 ? 0 : 1;
}
