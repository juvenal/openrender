/**
 * Project: openRender
 *
 * File: tests/cellshading/test_shadow_still.cpp
 *
 * Description:
 *   Spec 060 (shadow() consistency), Phase 7 (tasks.md T104; US5; FR-023 to FR-025, SC-005; research R5).
 *   ShadingTime_ShadowStill_<rslo|slo>: a shader that calls shadow(), environment(), transmission() or visibility() and nothing that names a time global does not make an
 *   open-shutter frame "not static for shading" (openrender::frameShadingTime(): static, 1 time), so a still frame is shaded once, not at the 17 time strata. The frame's
 *   value is read inside the frame through the grid-shade observer, as ShadingTime_StaticDecision reads it (this file keeps its harness and does not edit that test),
 *   on the reyes hider and on the raytrace hider with `camerahits` `cells`; the number of grids shaded is counted too (the number of the plain surface's frame is
 *   the number of every static frame below it). One process per shader format (the argument).
 *
 *     open shutter, nothing moving, a plain surface                                  S   (the control: the grid count every other S case must equal)
 *     open shutter, nothing moving, a surface that calls shadow() / environment() / transmission() / visibility()    S   (four cases)
 *     open shutter, nothing moving, a light that calls shadow() / transmission() / visibility()                      S   (three cases)
 *     open shutter, a surface that reads time / dtime / dPdtime                      N   (an explicit read still counts: US5-2)
 *     open shutter, a light that reads time                                          N
 *     open shutter, a moving object / a moving transformation / camera motion, with a shadow() surface   N   (motion still counts: US5-3)
 *     shutter closed, a shadow() surface and a moving object                         S   (a closed shutter has no motion to shade)
 *
 *   Red on the starting tree (a built tree): the four builtins carry PARAMETER_TIME, so the cases named S are decided N and shaded at 17 strata.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <unistd.h>
#include <vector>

#include "frameShadingTime.h"
#include "hider.h"
#include "ri.h"
#include "riHooks.h"

namespace {

    int g_passed = 0, g_failed = 0;

#define CHECK(cond, label)                                                                  \
    do {                                                                                    \
        if (cond)                                                                           \
            ++g_passed;                                                                     \
        else {                                                                              \
            ++g_failed;                                                                     \
            fprintf(stderr, "  FAIL %s:%d: %s -- %s\n", __FILE__, __LINE__, #cond, label); \
        }                                                                                   \
    } while (0)

    struct Seen {
            bool staticForShading = true;
            int numTimes = 1;
            int grids = 0; // the grid-shade reports of the frame
            int values = 0; // how many different values were read in the session
    };

    std::mutex g_lock;
    Seen g_seen;

    void observe(const CGridShadeReport &) {
        const openrender::FrameShadingTime &v = openrender::frameShadingTime();
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_seen.grids == 0 || g_seen.staticForShading != v.staticForShading || g_seen.numTimes != v.numTimes) {
            if (g_seen.grids != 0)
                ++g_seen.values;
            g_seen.staticForShading = v.staticForShading;
            g_seen.numTimes = v.numTimes;
        }
        ++g_seen.grids;
    }

    const char *kQuad = "Polygon \"P\" [-40 -40 10  40 -40 10  40 40 10  -40 40 10]";
    const char *kMotion = "MotionBegin [0 1]\n      Translate 0 0 0\n      Translate 0.5 0 0\n    MotionEnd";
    const char *kOpen = "Shutter 0 1\n";

    std::string g_format = "rslo";

    std::string frameText(const char *before, const std::string &world) {
        return std::string("Display \"still.tif\" \"file\" \"rgba\"\nFormat 16 12 1\nPixelSamples 1 1\nPixelFilter \"box\" 1 1\nQuantize \"rgba\" 0 0 0 0\n") +
               "Projection \"perspective\" \"fov\" 40\nClipping 0.1 1000\nShadingRate 1\n" + before + "WorldBegin\n  Sides 2\n" + world + "WorldEnd\n";
    }

    std::string sessionText(const char *hider, const std::string &frame) {
        std::string head = std::string("version 3.03\nHider \"") + hider + "\"\n";
        if (std::string(hider) == "raytrace")
            head += "Option \"shadingrate\" \"string camerahits\" [\"cells\"]\n";
        head += "Option \"shaderformat\" \"default\" [\"" + g_format + "\"]\n";
        return head + frame;
    }

    Seen run(const std::string &text) {
        std::ofstream("still.rib") << text;
        g_seen = Seen();
        setGridShadeObserver(observe);
        RiBegin(RI_NULL);
        int threads = 2;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        RiReadArchive(const_cast<RtString>("still.rib"), nullptr, RI_NULL);
        RiEnd();
        setGridShadeObserver(nullptr);
        return g_seen;
    }

    std::string surface(const char *name) { return std::string("  Surface \"") + name + "\"\n"; }
    std::string quad() { return std::string("  ") + kQuad + "\n"; }
    std::string movingQuad() { return std::string("  TransformBegin\n    ") + kMotion + "\n    " + kQuad + "\n  TransformEnd\n"; }
    // a distant light bound before the surface: the shadow()/transmission()/visibility() surfaces of these scenes call them inside illuminance, which needs one
    const char *kLight = "  LightSource \"distantlight\" 1\n";

    struct Case {
            std::string name;
            const char *before;
            std::string world;
            bool expectStatic;
    };

    int g_plainGrids[2] = {0, 0}; // per hider: the grids of the plain surface's frame

    void checkCase(const Case &c) {
        int index = 0;
        for (const char *hider : {"reyes", "raytrace"}) {
            const Seen seen = run(sessionText(hider, frameText(c.before, c.world)));
            char label[256];
            snprintf(label, sizeof(label), "%s on %s: shaded (a grid was reported)", c.name.c_str(), hider);
            CHECK(seen.grids > 0, label);
            snprintf(label, sizeof(label), "%s on %s: one value read in the frame", c.name.c_str(), hider);
            CHECK(seen.values == 0, label);
            snprintf(label, sizeof(label), "%s on %s: staticForShading is %s", c.name.c_str(), hider, c.expectStatic ? "true" : "false");
            CHECK(seen.staticForShading == c.expectStatic, label);
            snprintf(label, sizeof(label), "%s on %s: numTimes is %d", c.name.c_str(), hider, c.expectStatic ? 1 : 17);
            CHECK(seen.numTimes == (c.expectStatic ? 1 : 17), label);
            if (c.name == "plain surface")
                g_plainGrids[index] = seen.grids;
            else if (c.expectStatic && seen.staticForShading) {
                // a static frame shades the grids of one stratum: as many as the plain surface's frame (SC-005)
                snprintf(label, sizeof(label), "%s on %s: %d grid(s) shaded, as the plain surface's frame (%d)", c.name.c_str(), hider, seen.grids, g_plainGrids[index]);
                CHECK(seen.grids == g_plainGrids[index], label);
            }
            printf("  %-64s %-8s -> %s, %d time(s), %d grid(s)\n", c.name.c_str(), hider, seen.staticForShading ? "static" : "not static", seen.numTimes, seen.grids);
            ++index;
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc > 1)
        g_format = argv[1];
    if (g_format != "rslo" && g_format != "slo") {
        fprintf(stderr, "usage: %s rslo|slo\n", argv[0]);
        return 2;
    }

    checkCase({"plain surface", kOpen, surface("cell_probe_surface") + quad(), true});

    // the four builtins, called from a surface
    for (const char *shader : {"cell_shadow_surface", "cell_env_surface", "cell_transmission_surface", "cell_visibility_surface"})
        checkCase({std::string("surface ") + shader, kOpen, std::string(kLight) + surface(shader) + quad(), true});
    // and from a light
    for (const char *light : {"cell_shadow_light", "cell_transmission_light", "cell_visibility_light"})
        checkCase({std::string("light ") + light, kOpen, std::string("  LightSource \"") + light + "\" 1\n" + surface("matte") + quad(), true});

    // an explicit read of a time global still counts
    checkCase({"surface that reads time", kOpen, surface("cell_time_surface") + quad(), false});
    checkCase({"surface that reads dtime", kOpen, surface("cell_dtime_surface") + quad(), false});
    checkCase({"surface that reads dPdtime", kOpen, surface("cell_dpdtime_surface") + quad(), false});
    checkCase({"light that reads time", kOpen, std::string("  LightSource \"cell_time_light\" 1\n") + surface("matte") + quad(), false});
    // and so does any motion, with one of the builtins
    checkCase({"shadow() surface, a moving object", kOpen, std::string(kLight) + surface("cell_shadow_surface") + movingQuad(), false});
    checkCase({"environment() surface, a moving object", kOpen, surface("cell_env_surface") + movingQuad(), false});
    checkCase({"shadow() light, a moving object", kOpen, std::string("  LightSource \"cell_shadow_light\" 1\n") + surface("matte") + movingQuad(), false});
    checkCase({"shadow() surface, camera motion", "Shutter 0 1\nMotionBegin [0 1]\n  Translate 0 0 0\n  Translate 0.1 0 0\nMotionEnd\n",
               std::string(kLight) + surface("cell_shadow_surface") + quad(), false});
    checkCase({"shadow() surface, a moving transformation of the object",
               kOpen, std::string(kLight) + surface("cell_shadow_surface") + "  TransformBegin\n    " + kMotion + "\n    " + kQuad + "\n  TransformEnd\n", false});
    // a closed shutter: static whatever moves
    checkCase({"shutter closed, shadow() surface, a moving object", "", std::string(kLight) + surface("cell_shadow_surface") + movingQuad(), true});

    CHECK(openrender::frameShadingTime().staticForShading && openrender::frameShadingTime().numTimes == 1, "after the frames the default value is installed again");
    printf("ShadingTime_ShadowStill_%s: %d checks passed, %d failed\n", g_format.c_str(), g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
