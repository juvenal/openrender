/**
 * tests/shading_contract/case_nested_shadow.cpp
 *
 * ShadingContract_NestedTransmission and ShadingContract_NestedShadow (spec 060, T025, FR-029, GitHub #148).
 *
 * A shader run on a shadow hit with transmissionhitmode "shader" that itself casts a transmission ray, through transmission() (sit_transmit) or through a
 * traced shadow() inside illuminance (sit_traced_shadow), must run without an abort in a Debug build (the report of #148 was an assert on inShadow)
 * and the outer call's remaining hits must be shaded as shadow hits. Each scene renders in a child process (one RiBegin/RiEnd session per process,
 * GitHub #2) with the renderer's point-key observer, which reports, per shading call, the ray depth and whether the call runs inside a shadow ray.
 * The parent requires: the child exits 0 (a failed assert aborts it), at least one report at ray depth >= 1 (the nested hits were shaded), every report
 * at ray depth >= 1 in a shadow, and, for the traced shadow, that sit_traced_shadow ran on a hit (its marker at depth >= 1).
 *
 * Expected green on the starting tree (spec 056's save and restore of inShadow in shade()): #148 is then verified fixed, not fixed by spec 060.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "case_common.h"
#include "libshader/shading/shading.h"
#include "ri/parse/ri.h"

extern char **environ;

namespace {

    void onKey(const CPointKeyReport &r) {
        printf("R key dim=%d displaceOnly=%d inShadow=%d rayDepth=%d hook=%d\n", (int)r.dim, (int)r.displaceOnly, (int)r.inShadow, (int)r.rayDepth, (int)r.illuminationHook);
        fflush(stdout);
    }
    void *displayStart(const char *, int, int, int, const char *, RtDisplayParameterFunction) {
        static int token;
        return &token;
    }
    int displayData(void *, int, int, int, int, float *) { return RI_TRUE; }
    void displayFinish(void *) {}

    // the child: one scene
    int renderScene(const char *scene) {
        const char *dir = getenv("SHADING_CONTRACT_SCENES");
        if (dir == nullptr) {
            fprintf(stderr, "NestedShadow: SHADING_CONTRACT_SCENES is not set\n");
            return 2;
        }
        const std::string rib = std::string(dir) + "/" + scene + ".rib";
        RiBegin(RI_NULL);
        RiCustomDisplay("nested", RI_RGBA, displayStart, displayData, displayFinish, RI_NULL);
        CShadingContext::pointKeyObserver = &onKey;
        RiReadArchive((RtToken)rib.c_str(), NULL, NULL);
        CShadingContext::pointKeyObserver = nullptr;
        RiEnd();
        fflush(stdout);
        return 0;
    }

    bool runChild(const char *self, const std::string &scene, const std::string &outFile, int &status) {
        std::vector<std::string> args = {self, "scene", scene};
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

    int runCase(const char *self, const char *scene, bool expectTracedShadowMarker) {
        const std::string outFile = std::string(scene) + ".out";
        int status = -1;
        remove(outFile.c_str());
        CT_EXPECT(runChild(self, scene, outFile, status));
        CT_EXPECT(status == 0); // an abort (the assert of #148) is not a normal exit

        int reports = 0, deep = 0, deepNotInShadow = 0, markersDeep = 0;
        std::ifstream in(outFile);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("SITMARK", 0) == 0) {
                if (atof(line.c_str() + 7) >= 0.5)
                    ++markersDeep;
            }
            else if (line.rfind("R ", 0) == 0) {
                int dim = 0, displaceOnly = 0, inShadow = 0, rayDepth = 0, hook = 0;
                sscanf(strstr(line.c_str(), "dim="), "dim=%d displaceOnly=%d inShadow=%d rayDepth=%d hook=%d", &dim, &displaceOnly, &inShadow, &rayDepth, &hook);
                ++reports;
                if (rayDepth >= 1) {
                    ++deep;
                    if (!inShadow)
                        ++deepNotInShadow;
                }
            }
        }
        printf("  %s: %d report(s), %d at ray depth >= 1, %d of those not in a shadow, %d marker(s) at depth >= 1, exit %d\n", scene, reports, deep, deepNotInShadow, markersDeep, status);
        CT_EXPECT(deep >= 1);
        CT_EXPECT(deepNotInShadow == 0);
        if (expectTracedShadowMarker)
            CT_EXPECT(markersDeep >= 1);
        return 0;
    }

} // namespace

int caseNestedShadow(int argc, char **argv) {
    if (argc >= 3 && strcmp(argv[1], "scene") == 0)
        return renderScene(argv[2]);
    if (argc >= 2 && strcmp(argv[1], "transmission") == 0)
        runCase(argv[0], "sit_nested_transmission", false);
    else if (argc >= 2 && strcmp(argv[1], "shadow") == 0)
        runCase(argv[0], "sit_nested_shadow", true);
    else {
        fprintf(stderr, "usage: %s transmission|shadow\n", argv[0]);
        return 2;
    }
    return contract_test::finish();
}
