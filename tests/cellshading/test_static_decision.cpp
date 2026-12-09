/**
 * Project: openRender
 *
 * File: tests/cellshading/test_static_decision.cpp
 *
 * Description:
 *   Spec 054 (ShadingRate in every hider), Phase 5 (tasks.md T092; data-model.md section 10; FR-017, FR-061; NQ1, NQ2).
 *   ShadingTime_StaticDecision: the per-frame "static for shading" value (openrender::frameShadingTime(), src/ri/state/frameShadingTime.h) on
 *   hand-built frames. One session per frame, the scene read with RiReadArchive; the value is read inside the frame through the grid-shade observer
 *   (the callback of CHider::shadeGridVertices runs on a render thread, between the frame's begin and its end), on the reyes hider and on the
 *   raytrace hider with Option "shadingrate" "camerahits" "cells", and must be the same on both: the decision belongs to the renderer core, not to a hider.
 *
 *   The cases (S = static for shading, 1 time; N = not static, 17 times):
 *     shutter closed, nothing moving                              S
 *     shutter closed, a moving object                             S   (a closed shutter has no motion to shade)
 *     open shutter, `Hider "reyes" "samplemotion" 0`, a moving object  S   (motion sampling off)
 *     open shutter, nothing moving                                S   (the open-shutter controls)
 *     open shutter, a moving object                               N
 *     open shutter, camera motion                                 N
 *     open shutter, a classic light bound under a moving transformation, nothing else moving   S   (T013: no light motion exists in this tree; a bound
 *                                                                 area light's motion is its emitter's motion, an object)
 *     open shutter, a surface shader that reads `time`            N   (usedParameters carries PARAMETER_TIME)
 *     open shutter, a light shader that reads `time`              N
 *     open shutter, an unexpanded procedural (DelayedReadArchive) N
 *     open shutter, an archive read at once (ReadArchive)         S
 *     open shutter, an instance of a static definition            S
 *     open shutter, an instance of a moving definition            N
 *     open shutter, a deforming primitive (motion keys on its vertices, no transformation motion), one case per kind:
 *       Polygon, GeneralPolygon, PointsPolygons, Patch "bilinear", Patch "bicubic", PatchMesh, NuPatch, SubdivisionMesh "catmull-clark",
 *       SubdivisionMesh "loop", Points, Curves, and a Sphere whose radius moves (the quadric control)  N
 *       (Phase 7 FINDING, parity/motion-patches-deform: a mesh object is a CObject, not a CSurface, and its vertex motion keys were not seen,
 *       so a deforming mesh frame was decided static and shaded at time 0 on reyes and on cells)
 *   Two frames in one session (moving, then static; static, then moving) read the values of their own frame: the facts the core gathers are reset at each frame
 *   begin. After the session the default value (static, one time) is installed again.
 *
 *   Red on the starting tree: does not compile (frameShadingTime.h does not exist).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cstdio>
#include <cstdlib>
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
            bool staticForShading;
            int numTimes;
            bool operator==(const Seen &o) const { return staticForShading == o.staticForShading && numTimes == o.numTimes; }
    };

    std::mutex g_lock;
    std::vector<Seen> g_history; // the consecutive distinct values the observer read, in the order the frames shaded

    void observe(const CGridShadeReport &) {
        const openrender::FrameShadingTime &v = openrender::frameShadingTime();
        std::lock_guard<std::mutex> guard(g_lock);
        const Seen now{v.staticForShading, v.numTimes};
        if (g_history.empty() || !(g_history.back() == now))
            g_history.push_back(now);
    }

    const char *kQuad = "Polygon \"P\" [-40 -40 10  40 -40 10  40 40 10  -40 40 10]";
    const char *kMotion = "MotionBegin [0 1]\n      Translate 0 0 0\n      Translate 0.5 0 0\n    MotionEnd";
    const char *kOpen = "Shutter 0 1\n";

    // One frame of text: the header, `before` (statements before WorldBegin: shutter, options, camera motion), then the world
    std::string frameText(const char *before, const std::string &world) {
        return std::string("Display \"decision.tif\" \"file\" \"rgba\"\nFormat 16 12 1\nPixelSamples 1 1\nPixelFilter \"box\" 1 1\nQuantize \"rgba\" 0 0 0 0\n") +
               "Projection \"perspective\" \"fov\" 40\nClipping 0.1 1000\nShadingRate 1\n" + before + "WorldBegin\n  Sides 2\n" + world + "WorldEnd\n";
    }

    std::string sessionText(const char *hider, const std::string &frames, const char *hiderParams = "") {
        std::string head = std::string("version 3.03\nHider \"") + hider + "\"" + hiderParams + "\n";
        if (std::string(hider) == "raytrace")
            head += "Option \"shadingrate\" \"string camerahits\" [\"cells\"]\n";
        head += "Option \"shaderformat\" \"default\" [\"rslo\"]\n";
        return head + frames;
    }

    // Render one session; the history of values read
    std::vector<Seen> run(const std::string &text) {
        std::ofstream("decision.rib") << text;
        std::ofstream("decision-static-archive.rib") << "Polygon \"P\" [-40 -40 10  40 -40 10  40 40 10  -40 40 10]\n";
        g_history.clear();
        setGridShadeObserver(observe);
        RiBegin(RI_NULL);
        int threads = 2;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        const char *path = "&:.";
        RiOption(RI_SEARCHPATH, RI_PROCEDURAL, &path, RI_NULL);
        RiOption(RI_SEARCHPATH, RI_ARCHIVE, &path, RI_NULL);
        RiReadArchive(const_cast<RtString>("decision.rib"), nullptr, RI_NULL);
        RiEnd();
        setGridShadeObserver(nullptr);
        return g_history;
    }

    struct Case {
            const char *name;
            const char *before;      // statements before WorldBegin
            const char *hiderParams; // parameters of the Hider statement (` "int samplemotion" [0]`)
            std::string world;
            bool expectStatic;
    };

    std::string surface(const char *name = "cell_probe_surface") { return std::string("  Surface \"") + name + "\"\n"; }

    void checkCase(const Case &c) {
        for (const char *hider : {"reyes", "raytrace"}) {
            const std::vector<Seen> seen = run(sessionText(hider, frameText(c.before, c.world), c.hiderParams));
            char label[256];
            snprintf(label, sizeof(label), "%s on %s: one value read in the frame", c.name, hider);
            CHECK(seen.size() == 1, label);
            if (seen.size() != 1)
                continue;
            snprintf(label, sizeof(label), "%s on %s: staticForShading is %s", c.name, hider, c.expectStatic ? "true" : "false");
            CHECK(seen[0].staticForShading == c.expectStatic, label);
            snprintf(label, sizeof(label), "%s on %s: numTimes is %d", c.name, hider, c.expectStatic ? 1 : 17);
            CHECK(seen[0].numTimes == (c.expectStatic ? 1 : 17), label);
            printf("  %-62s %-8s -> %s, %d time(s)\n", c.name, hider, seen[0].staticForShading ? "static" : "not static", seen[0].numTimes);
        }
    }

    std::string movingQuad() { return std::string("  TransformBegin\n    ") + kMotion + "\n    " + kQuad + "\n  TransformEnd\n"; }

} // namespace

int main() {
    const openrender::FrameShadingTime *dflt = &openrender::frameShadingTime();
    CHECK(dflt->staticForShading && dflt->numTimes == 1, "with nothing installed the value is static, one time");

    const std::string staticWorld = surface() + "  " + kQuad + "\n";
    const std::string movingWorld = surface() + movingQuad();

    checkCase({"shutter closed, nothing moving", "", "", staticWorld, true});
    checkCase({"shutter closed, a moving object", "", "", movingWorld, true});
    checkCase({"open shutter, samplemotion off, a moving object", kOpen, " \"int samplemotion\" [0]", movingWorld, true});
    checkCase({"open shutter, nothing moving", kOpen, "", staticWorld, true});
    checkCase({"open shutter, a moving object", kOpen, "", movingWorld, false});
    checkCase({"open shutter, camera motion", "Shutter 0 1\nMotionBegin [0 1]\n  Translate 0 0 0\n  Translate 0.1 0 0\nMotionEnd\n", "", staticWorld, false});
    checkCase({"open shutter, a light under a moving transformation", kOpen, "",
               std::string("  TransformBegin\n    ") + kMotion + "\n    LightSource \"distantlight\" 1\n  TransformEnd\n" + staticWorld, true});
    checkCase({"open shutter, a surface that reads time", kOpen, "", surface("cell_time_surface") + "  " + kQuad + "\n", false});
    checkCase({"open shutter, a light that reads time", kOpen, "", std::string("  LightSource \"cell_time_light\" 1\n") + staticWorld, false});
    checkCase({"open shutter, an unexpanded procedural", kOpen, "",
               surface() + "  Procedural \"DelayedReadArchive\" [\"decision-static-archive.rib\"] [-40 40 -40 40 9 11]\n", false});
    checkCase({"open shutter, an archive read at once", kOpen, "", surface() + "  ReadArchive \"decision-static-archive.rib\"\n", true});
    checkCase({"open shutter, an instance of a static definition", kOpen, "",
               surface() + "  ObjectBegin 1\n    " + kQuad + "\n  ObjectEnd\n  ObjectInstance 1\n", true});
    checkCase({"open shutter, an instance of a moving definition", kOpen, "",
               surface() + "  ObjectBegin 1\n" + movingQuad() + "  ObjectEnd\n  ObjectInstance 1\n", false});

    // A deforming primitive of each kind: two key frames of the vertices, no transformation motion (Phase 7 FINDING). The static quad is there so that
    // a grid is shaded on both hiders whatever the kind (the raytrace hider does not intersect points and curves, GitHub #195)
    struct Deform {
            const char *name;
            std::string a, b;
    };
    const std::string q0 = "[-40 -40 10  40 -40 10  40 40 10  -40 40 10]", q1 = "[-40 -40 12  40 -40 12  40 40 12  -40 40 12]";
    const std::string g0 = "[-40 -40 10  -14 -40 10  14 -40 10  40 -40 10  -40 -14 10  -14 -14 10  14 -14 10  40 -14 10  -40 14 10  -14 14 10  14 14 10  40 14 10  -40 40 10  -14 40 10  14 40 10  40 40 10]";
    const std::string g1 = "[-40 -40 12  -14 -40 12  14 -40 12  40 -40 12  -40 -14 12  -14 -14 12  14 -14 12  40 -14 12  -40 14 12  -14 14 12  14 14 12  40 14 12  -40 40 12  -14 40 12  14 40 12  40 40 12]";
    const Deform deforms[] = {
        {"Polygon", "Polygon \"P\" " + q0, "Polygon \"P\" " + q1},
        {"GeneralPolygon", "GeneralPolygon [4] \"P\" " + q0, "GeneralPolygon [4] \"P\" " + q1},
        {"PointsPolygons", "PointsPolygons [4] [0 1 2 3] \"P\" " + q0, "PointsPolygons [4] [0 1 2 3] \"P\" " + q1},
        {"Patch bilinear", "Patch \"bilinear\" \"P\" [-40 -40 10  40 -40 10  -40 40 10  40 40 10]", "Patch \"bilinear\" \"P\" [-40 -40 12  40 -40 12  -40 40 12  40 40 12]"},
        {"Patch bicubic", "Patch \"bicubic\" \"P\" " + g0, "Patch \"bicubic\" \"P\" " + g1},
        {"PatchMesh", "PatchMesh \"bilinear\" 2 \"nonperiodic\" 2 \"nonperiodic\" \"P\" [-40 -40 10  40 -40 10  -40 40 10  40 40 10]",
         "PatchMesh \"bilinear\" 2 \"nonperiodic\" 2 \"nonperiodic\" \"P\" [-40 -40 12  40 -40 12  -40 40 12  40 40 12]"},
        {"NuPatch", "NuPatch 2 2 [0 0 1 1] 0 1 2 2 [0 0 1 1] 0 1 \"P\" [-40 -40 10  40 -40 10  -40 40 10  40 40 10]",
         "NuPatch 2 2 [0 0 1 1] 0 1 2 2 [0 0 1 1] 0 1 \"P\" [-40 -40 12  40 -40 12  -40 40 12  40 40 12]"},
        {"SubdivisionMesh catmull-clark", "SubdivisionMesh \"catmull-clark\" [4] [0 1 2 3] [] [] [] [] \"P\" " + q0,
         "SubdivisionMesh \"catmull-clark\" [4] [0 1 2 3] [] [] [] [] \"P\" " + q1},
        {"SubdivisionMesh loop", "SubdivisionMesh \"loop\" [3 3] [0 1 2  0 2 3] [] [] [] [] \"P\" " + q0,
         "SubdivisionMesh \"loop\" [3 3] [0 1 2  0 2 3] [] [] [] [] \"P\" " + q1},
        {"Points", "Points \"P\" [0 0 10  1 1 10] \"constantwidth\" [4]", "Points \"P\" [0 0 12  1 1 12] \"constantwidth\" [4]"},
        {"Curves", "Curves \"linear\" [2] \"nonperiodic\" \"P\" [-10 0 10  10 0 10] \"constantwidth\" [4]",
         "Curves \"linear\" [2] \"nonperiodic\" \"P\" [-10 0 12  10 0 12] \"constantwidth\" [4]"},
        {"Sphere (the quadric control)", "Sphere 20 -20 20 360", "Sphere 30 -30 30 360"},
    };
    for (const Deform &d : deforms) {
        const std::string name = std::string("open shutter, a deforming ") + d.name;
        checkCase({name.c_str(), kOpen, "", surface() + "  " + kQuad + "\n  MotionBegin [0 1]\n    " + d.a + "\n    " + d.b + "\n  MotionEnd\n", false});
        const std::string closed = std::string("shutter closed, a deforming ") + d.name;
        checkCase({closed.c_str(), "", "", surface() + "  " + kQuad + "\n  MotionBegin [0 1]\n    " + d.a + "\n    " + d.b + "\n  MotionEnd\n", true});
    }

    // two frames in one session: each reads its own value (the facts are reset at each frame's begin)
    for (const char *hider : {"reyes", "raytrace"}) {
        const std::string moving = std::string("FrameBegin 1\n") + frameText(kOpen, movingWorld) + "FrameEnd\n";
        const std::string still = std::string("FrameBegin 2\n") + frameText(kOpen, staticWorld) + "FrameEnd\n";
        std::vector<Seen> a = run(sessionText(hider, moving + still));
        CHECK(a.size() == 2 && !a[0].staticForShading && a[0].numTimes == 17 && a[1].staticForShading && a[1].numTimes == 1, "a moving frame then a static one: not static, then static (no inherited flag)");
        std::vector<Seen> b = run(sessionText(hider, still + moving));
        CHECK(b.size() == 2 && b[0].staticForShading && b[0].numTimes == 1 && !b[1].staticForShading && b[1].numTimes == 17, "a static frame then a moving one: static, then not static");
        printf("  two frames on %s: %zu and %zu value changes\n", hider, a.size(), b.size());
    }

    CHECK(&openrender::frameShadingTime() == dflt, "after the frames the default value is installed again");
    CHECK(openrender::frameShadingTime().staticForShading && openrender::frameShadingTime().numTimes == 1, "and it is static, one time");
    printf("ShadingTime_StaticDecision: %d checks passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
