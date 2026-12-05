/**
 * tests/shading_contract/case_camera_ray_type.cpp
 *
 * ShadingContract_CameraRayType_<setting> (spec 058, GitHub #267; FR-001, FR-002, FR-007, SC-001, SC-002).
 *
 * The camera ray type at the source: every batch shaded because the camera sees the surface is `RayType::Camera`, whatever hider shaded it
 * (a REYES or z-buffer grid or point set, a raytrace cell, a raytrace per-hit camera hit), and every displacement batch is `None`. This case renders
 * a matrix of 11 scenes (the .rib files of tests/shading_contract/scenes/camera_ray_type) at three shading rates under the setting named by argv[1], one scene
 * per child process (one RiBegin/RiEnd session per process, GitHub #2), and reads each batch from the observer
 * CShadingContext::shadeBatchObserver: the label the PRODUCER wrote into ShaderGlobals, never one this case rebuilt. The inputs of the rule (the pass,
 * the ray depth, whether the call runs inside a shadow) are read from the report's own facts about the call.
 *
 * Settings: reyes, zbuffer, raytrace-cells (the raytrace hider's default: the camera hits are shaded on REYES grids), raytrace-hits (per-hit camera
 * shading, the legacy value), raytrace-cells-slo (the cells under the JIT) and reyes-threads (reyes at -t:4: the observer is one process-wide
 * pointer called from every render thread, so the collector takes a mutex).
 *
 * Per (setting, rate, scene):
 *   - every batch with pass Full, ray depth 0 and outside a shadow is Camera (SC-001);
 *   - every displacement batch (pass DisplaceOnly or DisplaceEstimate; the cells' layout-capture estimate included) is None (SC-002);
 *   - a (setting, scene) that draws reports at least one camera batch (a test that reads nothing must fail, GitHub gotcha 43); the cells that cannot
 *     draw are named below (the implicit-surface fixture and the DSO object under the rasterizers: their dice() is empty) and must report none;
 *   - the displaced scene reports displacement batches (all None) next to its Camera batches;
 *   - the moving scene shades the camera batches of reyes and of the cells once per time stratum (17 batches for its one grid), every one Camera
 *     (zbuffer shades time 0 only; the per-hit raytrace takes the ray's time);
 *   - the polygon scene under camerahitmode "primitive" reports branch SHADEBRANCH_CAMERA_PRIMITIVE on every camera batch (US2 AS5, FR-007: the
 *     observer branch of shade(); the opacity overwrite is guarded by the oracle's camerahitmode-* scenes).
 *
 * Red on the starting tree for every setting except raytrace-hits, whose camera hits are shaded per hit and are Camera already (its mutation
 * evidence is recorded in validation.md): a grid, a cell and a point set of a rasterizer report None.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "cases_029.h"

#include "case_common.h"
#include "libshader/shading/rendererServices.h"
#include "libshader/shading/shaderGlobals.h"
#include "libshader/shading/shading.h"
#include "ri/parse/ri.h"

extern char **environ;

using namespace openrender::shading;

namespace {

    struct SSetting {
            const char *name;
            const char *hider;
            const char *cameraHits; // raytrace only: Option "shadingrate" "camerahits"
            const char *format;     // rslo or slo
            int threads;
    };

    const SSetting kSettings[] = {
        {"reyes", "reyes", nullptr, "rslo", 1},
        {"zbuffer", "zbuffer", nullptr, "rslo", 1},
        {"raytrace-cells", "raytrace", "cells", "rslo", 1},
        {"raytrace-hits", "raytrace", "hits", "rslo", 1},
        {"raytrace-cells-slo", "raytrace", "cells", "slo", 1},
        {"reyes-threads", "reyes", nullptr, "rslo", 4},
    };

    const SSetting *findSetting(const char *name) {
        for (const SSetting &s : kSettings)
            if (strcmp(s.name, name) == 0)
                return &s;
        return nullptr;
    }

    // the scenes of the matrix: name, the directory variable of its plug-in fixture ("" for none)
    struct SPrimitive {
            const char *name;
            const char *pluginEnv;
    };
    const SPrimitive kPrimitives[] = {
        {"polygon_mesh", ""},
        {"sphere", ""},
        {"bicubic_patch", ""},
        {"subdivision_mesh", ""},
        {"points", ""},
        {"curves", ""},
        {"implicit", "SHADING_CONTRACT_IMPLICIT_DIR"},
        {"dso", "SHADING_CONTRACT_DLO_DIR"},
        {"displaced_patch", ""},
        {"moving_patch", ""},
        {"polygon_camerahitmode_primitive", ""},
    };
    const float kRates[] = {0.25f, 1.0f, 4.0f};

    // ---- the child: one scene -------------------------------------------------------------------------------------
    std::mutex g_out; // the observer is called from every render thread
    void onBatch(const CShadeBatchReport &r) {
        const ShaderGlobals &g = *r.globals;
        const float t = g.time.present() ? *g.time.at(0) : -1.0f;
        std::lock_guard<std::mutex> lock(g_out);
        printf("B rayType=%d pass=%d rayDepth=%d inShadow=%d displaceOnly=%d dim=%d branch=%d shape=%d time=%.4f\n", (int)g.rayType, (int)g.pass, (int)r.rayDepth, (int)r.inShadow,
               (int)r.displaceOnly, (int)r.dim, (int)r.branch, (int)g.shape, t);
        fflush(stdout);
    }
    void *displayStart(const char *, int, int, int, const char *, RtDisplayParameterFunction) {
        static int token;
        return &token;
    }
    int displayData(void *, int, int, int, int, float *) { return RI_TRUE; }
    void displayFinish(void *) {}

    int renderScene(const char *setting, const char *primitive, const char *rate) {
        const SSetting *st = findSetting(setting);
        const char *dir = getenv("SHADING_CONTRACT_SCENES");
        if (st == nullptr || dir == nullptr) {
            fprintf(stderr, "CameraRayType: unknown setting '%s' or SHADING_CONTRACT_SCENES is not set\n", setting);
            return 2;
        }
        const SPrimitive *prim = nullptr;
        for (const SPrimitive &p : kPrimitives)
            if (strcmp(p.name, primitive) == 0)
                prim = &p;
        if (prim == nullptr) {
            fprintf(stderr, "CameraRayType: unknown scene '%s'\n", primitive);
            return 2;
        }
        const std::string rib = std::string(dir) + "/camera_ray_type/" + primitive + ".rib";
        RtInt threads = st->threads;
        RtString format = const_cast<RtString>(st->format);
        RiBegin(RI_NULL);
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        RiOption(RI_SHADERFORMAT, "default", &format, RI_NULL);
        RiHider(st->hider, RI_NULL);
        if (st->cameraHits != nullptr) {
            RtString mode = const_cast<RtString>(st->cameraHits);
            RiOption((RtToken) "shadingrate", (RtToken) "string camerahits", &mode, RI_NULL);
        }
        RiShadingRate((RtFloat)atof(rate));
        RiCustomDisplay("camera_ray_type", RI_RGBA, displayStart, displayData, displayFinish, RI_NULL);
        // a plug-in fixture (the implicit surface, the DSO object) is found through the procedural search path
        if (prim->pluginEnv[0] != 0) {
            if (const char *pluginDir = getenv(prim->pluginEnv)) {
                RtString path = const_cast<RtString>(pluginDir);
                RiOption((RtToken) "searchpath", (RtToken) "procedural", &path, RI_NULL);
            }
        }
        CShadingContext::shadeBatchObserver = &onBatch;
        RiReadArchive((RtToken)rib.c_str(), NULL, NULL);
        CShadingContext::shadeBatchObserver = nullptr;
        RiEnd();
        fflush(stdout);
        return 0;
    }

    // ---- the parent --------------------------------------------------------------------------------------------------
    struct SBatch {
            int rayType, pass, rayDepth, inShadow, displaceOnly, dim, branch, shape;
            float time;
    };

    bool runChild(const char *self, const std::vector<std::string> &extra, const std::string &outFile, int &status) {
        std::vector<std::string> args = {self, "scene"};
        for (const std::string &e : extra)
            args.push_back(e);
        std::vector<char *> argv;
        for (std::string &a : args)
            argv.push_back(const_cast<char *>(a.c_str()));
        argv.push_back(nullptr);

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, outFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        pid_t pid;
        const int rc = posix_spawn(&pid, self, &actions, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        if (rc != 0)
            return false;
        int st = 0;
        if (waitpid(pid, &st, 0) < 0)
            return false;
        status = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        return true;
    }

    std::vector<SBatch> parse(const std::string &file) {
        std::vector<SBatch> out;
        std::ifstream in(file);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("B ", 0) != 0)
                continue;
            SBatch b{};
            sscanf(line.c_str() + 2, "rayType=%d pass=%d rayDepth=%d inShadow=%d displaceOnly=%d dim=%d branch=%d shape=%d time=%f", &b.rayType, &b.pass, &b.rayDepth, &b.inShadow,
                   &b.displaceOnly, &b.dim, &b.branch, &b.shape, &b.time);
            out.push_back(b);
        }
        return out;
    }

    const char *rayTypeName(int t) {
        switch ((RayType)t) {
            case RayType::None: return "None";
            case RayType::Camera: return "Camera";
            case RayType::Secondary: return "Secondary";
            case RayType::Shadow: return "Shadow";
            case RayType::Photon: return "Photon";
        }
        return "?";
    }

    bool isRasterizer(const SSetting &s) { return strcmp(s.hider, "raytrace") != 0; }

    void checkScene(const SSetting &st, const SPrimitive &prim, float rate, const std::vector<SBatch> &batches) {
        // a camera batch: a full pass, ray depth 0, outside a shadow (SC-001); a displacement batch: a displace-only or estimate pass (SC-002)
        int camera = 0, displacement = 0, wrongCamera = 0, wrongDisplacement = 0, wrongBranch = 0;
        for (const SBatch &b : batches) {
            const bool full = b.pass == (int)ShadingPass::Full;
            if (full && b.rayDepth == 0 && !b.inShadow) {
                ++camera;
                if (b.rayType != (int)RayType::Camera) {
                    ++wrongCamera;
                    fprintf(stderr, "    %s %s rate %g: a camera batch (full pass, depth 0, no shadow) reports %s\n", st.name, prim.name, rate, rayTypeName(b.rayType));
                }
                if (strcmp(prim.name, "polygon_camerahitmode_primitive") == 0 && b.branch != SHADEBRANCH_CAMERA_PRIMITIVE) {
                    ++wrongBranch;
                    fprintf(stderr, "    %s %s rate %g: a camera batch took branch %d, expected SHADEBRANCH_CAMERA_PRIMITIVE\n", st.name, prim.name, rate, b.branch);
                }
            }
            if (b.pass == (int)ShadingPass::DisplaceOnly || b.pass == (int)ShadingPass::DisplaceEstimate) {
                ++displacement;
                if (b.rayType != (int)RayType::None) {
                    ++wrongDisplacement;
                    fprintf(stderr, "    %s %s rate %g: a displacement batch reports %s\n", st.name, prim.name, rate, rayTypeName(b.rayType));
                }
            }
        }
        printf("  %s / %s / rate %g: %d batch(es), %d camera, %d displacement\n", st.name, prim.name, rate, (int)batches.size(), camera, displacement);

        CT_EXPECT(wrongCamera == 0);        // SC-001
        CT_EXPECT(wrongDisplacement == 0);  // SC-002
        CT_EXPECT(wrongBranch == 0);        // FR-007

        // the cells that cannot draw are named: the implicit-surface fixture and the DSO object under a rasterizer (their dice() is empty)
        const bool drawsNothing = isRasterizer(st) && prim.pluginEnv[0] != 0;
        if (drawsNothing) {
            CT_EXPECT(camera == 0);
        }
        else {
            if (camera == 0)
                fprintf(stderr, "    %s %s rate %g: no camera batch was reported (a scene that reads nothing proves nothing)\n", st.name, prim.name, rate);
            CT_EXPECT(camera > 0);
        }

        if (strcmp(prim.name, "displaced_patch") == 0) {
            if (displacement == 0)
                fprintf(stderr, "    %s %s rate %g: no displacement batch was reported\n", st.name, prim.name, rate);
            CT_EXPECT(displacement > 0);
        }

        // the 17 time strata of an open shutter: reyes and the cells shade a moving patch once per time stratum (a grid batch carries no per-point
        // time, so the strata are counted: 17 camera batches for the one grid, against one or two for a static patch; zbuffer shades time 0 only)
        if (strcmp(prim.name, "moving_patch") == 0 && (strcmp(st.hider, "reyes") == 0 || strcmp(st.cameraHits ? st.cameraHits : "", "cells") == 0)) {
            if (camera < 17)
                fprintf(stderr, "    %s %s rate %g: %d camera batch(es) were shaded, expected one per time stratum (17)\n", st.name, prim.name, rate, camera);
            CT_EXPECT(camera >= 17);
        }
    }

} // namespace

int caseCameraRayType(int argc, char **argv) {
    if (argc >= 5 && strcmp(argv[1], "scene") == 0)
        return renderScene(argv[2], argv[3], argv[4]);
    if (argc < 2 || findSetting(argv[1]) == nullptr) {
        fprintf(stderr, "usage: test_shading_contract_camera_ray_type <reyes|zbuffer|raytrace-cells|raytrace-hits|raytrace-cells-slo|reyes-threads>\n");
        return 2;
    }
    const SSetting &st = *findSetting(argv[1]);
    printf("setting %s (hider %s, camerahits %s, format %s, %d thread(s))\n", st.name, st.hider, st.cameraHits ? st.cameraHits : "-", st.format, st.threads);
    for (const float rate : kRates) {
        for (const SPrimitive &prim : kPrimitives) {
            char rateText[32];
            snprintf(rateText, sizeof(rateText), "%g", rate);
            const std::string outFile = std::string(st.name) + "_" + prim.name + "_" + rateText + ".out";
            int status = -1;
            remove(outFile.c_str());
            CT_EXPECT(runChild(argv[0], {st.name, prim.name, rateText}, outFile, status));
            CT_EXPECT(status == 0);
            checkScene(st, prim, rate, parse(outFile));
        }
    }
    return contract_test::finish();
}
