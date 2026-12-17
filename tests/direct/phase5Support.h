/*
 * Spec 042, Phase 5: what the rasterizer rows share (header only; included by test_d20_grids.cpp).
 *
 *   DeferredLog      the bucket observer of the deferred lighting (hiders/deferredReport.h, null in production): every bucket's report of a session, in order, behind a lock
 *   sphereCoverage   the coverage of the Surface sphere of dr-fb-mixed (radius 0.03, orthographic window +-0.05) at a pixel of an 8 x 8 frame: 1 full, 0 none, -1 partial; the
 *                    sphere-only frame's alpha says it, except on the z-buffer hider, which writes no opacity: there the pixel's corners say it, geometrically
 */
#ifndef TESTS_DIRECT_PHASE5_SUPPORT_H
#define TESTS_DIRECT_PHASE5_SUPPORT_H

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

#include "directHarness.h"
#include "hiders/deferredReport.h"

namespace directtest {

    struct DeferredLog {
            std::mutex lock;
            std::vector<SDeferredReport> reports;

            static DeferredLog &instance() {
                static DeferredLog log;
                return log;
            }
            static void observe(const SDeferredReport &report) {
                DeferredLog &log = instance();
                std::lock_guard<std::mutex> l(log.lock);
                log.reports.push_back(report);
            }
            // Installs the observer for the lifetime of the object and starts a clean log
            struct Scope {
                    Scope() {
                        DeferredLog &log = instance();
                        std::lock_guard<std::mutex> l(log.lock);
                        log.reports.clear();
                        setDeferredObserver(&DeferredLog::observe);
                    }
                    ~Scope() { setDeferredObserver(nullptr); }
                    // The sum of one counter over every bucket of the session
                    template <typename F> long total(F member) const {
                        DeferredLog &log = instance();
                        std::lock_guard<std::mutex> l(log.lock);
                        long n = 0;
                        for (const SDeferredReport &r : log.reports)
                            n += member(r);
                        return n;
                    }
                    size_t buckets() const {
                        DeferredLog &log = instance();
                        std::lock_guard<std::mutex> l(log.lock);
                        return log.reports.size();
                    }
                    long directBuckets() const { return total([](const SDeferredReport &r) { return r.directBucket ? 1 : 0; }); }
            };
    };

    inline int sphereCoverage(const std::string &hider, const SessionResult &sphere, int px, int py, int size) {
        if (hider != "zbuffer") {
            const float alpha = pixelAt(sphere, px, py, 3);
            return alpha == 1.0f ? 1 : (alpha == 0.0f ? 0 : -1);
        }
        const double w = 0.05, r = 0.03;
        int inside = 0;
        for (int cy = 0; cy < 2; ++cy)
            for (int cx = 0; cx < 2; ++cx) {
                const double x = -w + (px + cx) * 2.0 * w / size, y = w - (py + cy) * 2.0 * w / size;
                inside += (x * x + y * y < r * r) ? 1 : 0;
            }
        if (inside == 4)
            return 1;
        if (inside > 0)
            return -1;
        const double cx0 = -w + px * 2.0 * w / size, cx1 = -w + (px + 1) * 2.0 * w / size, cy0 = w - (py + 1) * 2.0 * w / size, cy1 = w - py * 2.0 * w / size;
        const double nx = std::max(cx0, std::min(0.0, cx1)), ny = std::max(cy0, std::min(0.0, cy1));
        return (nx * nx + ny * ny < r * r) ? -1 : 0;
    }

} // namespace directtest

#endif
