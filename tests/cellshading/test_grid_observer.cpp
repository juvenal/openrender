/**
 * Project: openRender
 *
 * File: tests/cellshading/test_grid_observer.cpp
 *
 * Description:
 *   Spec 054, CellShade_GridObserver (tasks.md T039; maintainer, T032 approval: the observer part of the REYES byte-identity test is its own
 *   in-process test). The grid-shade observer (CHider::shadeGridVertices, data-model.md section 7) reports every FULL grid shading and no
 *   displacement-only one. On the reyes and the zbuffer hider, over a displaced sphere:
 *     static frame   one report per grid REYES shades (the hider's own count, stats.numRasterGridsShaded, which counts full shadings only,
 *                    so a report for a displacement-only shading would show as a surplus; the zbuffer hider keeps no such count and is held to the
 *                    reyes hider's, as it dices the same scene the same way), every report at time 0, with a sane grid
 *                    (udiv, vdiv >= 1, umin < umax, vmin < vmax), the context's varyings, and rasterizes true
 *     moving frame   the same sphere moving over the shutter: as many reports at time 1 as at time 0 (a moving grid is shaded at both)
 *     no observer    nothing is reported once the observer is uninstalled
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

#include "common/stats.h"
#include "hider.h"
#include "ri.h"

namespace {

    int g_passed = 0, g_failed = 0;

#define CHECK(cond, label)                                                                 \
    do {                                                                                   \
        if (cond)                                                                          \
            ++g_passed;                                                                    \
        else {                                                                             \
            ++g_failed;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s -- %s\n", __FILE__, __LINE__, #cond, label); \
        }                                                                                  \
    } while (0)

    std::atomic<int> g_reports{0}, g_time0{0}, g_time1{0}, g_other{0}, g_bad{0};

    void observe(const CGridShadeReport &r) {
        ++g_reports;
        if (r.time == 0.0f)
            ++g_time0;
        else if (r.time == 1.0f)
            ++g_time1;
        else
            ++g_other;
        if (r.surface == nullptr || r.varying == nullptr || r.udiv < 1 || r.vdiv < 1 || !(r.umin < r.umax) || !(r.vmin < r.vmax) || !r.rasterizes)
            ++g_bad;
    }

    void reset() {
        g_reports = g_time0 = g_time1 = g_other = g_bad = 0;
    }

    // One frame of the displaced sphere; returns the grids the hider shaded (its own count)
    int frame(const char *hider, bool moving, const char *display) {
        const int before = stats.numRasterGridsShaded;
        RiBegin(RI_NULL);
        int one = 1;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &one, RI_NULL);
        RiHider((RtToken)hider, RI_NULL);
        { // spec 054 (the flip): this test pins the per-hit era's grid shading (a moving grid at times 0 and 1); the strata are ReyesStrata_*'s
            RtString hitsMode = (RtString) "hits";
            RiOption((RtToken) "shadingrate", (RtToken) "string camerahits", &hitsMode, RI_NULL);
        }
        RiFormat(48, 36, 1);
        RiPixelSamples(1, 1);
        RiDisplay((RtToken)display, "file", "rgba", RI_NULL);
        float fov = 45.0f;
        RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
        if (moving)
            RiShutter(0.0f, 1.0f);
        RiWorldBegin();
        float bound = 0.25f;
        RtString sys = (RtString) "object";
        RiAttribute("displacementbound", (RtToken) "float sphere", &bound, (RtToken) "string coordinatesystem", &sys, RI_NULL);
        float km = 0.15f;
        RiDisplacement("bump_lowfreq", (RtToken) "float Km", &km, RI_NULL);
        RiSurface("matte", RI_NULL);
        RiAttributeBegin();
        if (moving) {
            RiMotionBegin(2, 0.0f, 1.0f);
            RiTranslate(-0.3f, 0.0f, 4.0f);
            RiTranslate(0.3f, 0.0f, 4.0f);
            RiMotionEnd();
        }
        else
            RiTranslate(0.0f, 0.0f, 4.0f);
        RiSphere(1.0f, -1.0f, 1.0f, 360.0f, RI_NULL);
        RiAttributeEnd();
        RiWorldEnd();
        const int shaded = stats.numRasterGridsShaded - before;
        RiEnd();
        return shaded;
    }

} // namespace

int main() {
    int reyesShaded = 0; // the grids the reyes hider shaded; the zbuffer hider keeps no such count (its stats stay 0), and dices the same scene the same way
    for (const char *hider : {"reyes", "zbuffer"}) {
        std::string tag = std::string("[") + hider + "] ";

        reset();
        setGridShadeObserver(observe);
        int shaded = frame(hider, false, "cell-observer-static.tif");
        setGridShadeObserver(nullptr);
        if (strcmp(hider, "reyes") == 0)
            reyesShaded = shaded;
        else
            shaded = reyesShaded;
        printf("  %s static: %d grids shaded, %d reports (time 0: %d)\n", hider, shaded, g_reports.load(), g_time0.load());
        CHECK(shaded > 0, (tag + "the frame shaded grids").c_str());
        CHECK(g_reports == shaded, (tag + "one report per full grid shading, none for a displacement").c_str());
        CHECK(g_time0 == g_reports && g_other == 0, (tag + "every report of a static frame is at time 0").c_str());
        CHECK(g_bad == 0, (tag + "every report names its surface and varyings, a sane grid and the rasterizing hider").c_str());

        reset();
        setGridShadeObserver(observe);
        frame(hider, true, "cell-observer-moving.tif");
        setGridShadeObserver(nullptr);
        printf("  %s moving: %d reports, time 0: %d, time 1: %d\n", hider, g_reports.load(), g_time0.load(), g_time1.load());
        CHECK(g_time0 > 0 && g_time1 > 0, (tag + "a moving frame reports both shading times").c_str());
        CHECK(g_time0 == g_time1 && g_other == 0, (tag + "a moving grid is shaded at time 0 and at time 1, once each").c_str());

        reset();
        frame(hider, false, "cell-observer-none.tif");
        CHECK(g_reports == 0, (tag + "nothing is reported with no observer installed").c_str());
    }
    printf("CellShade_GridObserver: %d checks passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
