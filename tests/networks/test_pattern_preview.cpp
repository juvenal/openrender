/**
 * Project: openRender
 *
 * File: test_pattern_preview.cpp
 *
 * Description:
 *   Spec 034 (Pattern and Bxdf shader networks), tasks.md T025, Pattern_PreviewIgnores (contracts/pattern-statement.md "Back-ends": the base
 *   CRiInterface::RiPatternV ignores the statement, with no diagnostic). Modelled on tests/preview/test_arealight_preview.cpp: ribpreview_load of a
 *   scene with Pattern statements (one with a literal, one with a reference) accepts them and extracts exactly what the same scene extracts without
 *   them. Pre-declared, for each of two scenes (examples/rib/tests/arealight-probe-quad-raytrace.rib and arealight-softshadow-quad-raytrace.rib):
 *     1 ribpreview_load returns a scene for the original and for the copy with the two Pattern lines added after WorldBegin;
 *     2 loading the copy writes nothing to stdout or stderr (no error and no warning: errors go to stderr, warnings to stdout);
 *     3 the extraction text (vertex count, camera, bounds, every vertex and colour) of the two is equal, and the vertex count is not 0.
 *   No per-platform reference is captured: the two extractions of one build are compared with each other.
 *   Run from the repository root; argv[1] is a scratch directory for the copy.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

#include "ribpreview_api.h"

namespace {

    int g_fail = 0;
#define CHECK(cond, ...)                                \
    do {                                                \
        if (!(cond)) {                                  \
            std::fprintf(stderr, "FAIL: " __VA_ARGS__); \
            std::fprintf(stderr, "\n");                 \
            ++g_fail;                                   \
        }                                               \
    } while (0)

    std::string floats(const float *values, int count) {
        std::string out;
        char buffer[32];
        for (int i = 0; i < count; ++i) {
            std::snprintf(buffer, sizeof(buffer), "%s%.9g", i == 0 ? "" : " ", values[i]);
            out += buffer;
        }
        return out;
    }

    std::string extractionText(const PreviewSceneC &scene) {
        std::string text = "vertexCount " + std::to_string(scene.vertexCount) + "\n";
        text += "projMatrix " + floats(scene.camera.projMatrix, 16) + "\n";
        text += "viewMatrix " + floats(scene.camera.viewMatrix, 16) + "\n";
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "near %.9g far %.9g projectionType %d fov %.9g aspect %.9g\n", scene.camera.nearPlane, scene.camera.farPlane,
                      scene.camera.projectionType, scene.camera.fov, scene.camera.frameAspectRatio);
        text += buffer;
        text += "boundsMin " + floats(scene.bounds.sceneBoundsMin, 3) + "\n";
        text += "boundsMax " + floats(scene.bounds.sceneBoundsMax, 3) + "\n";
        for (int i = 0; i < scene.vertexCount; ++i)
            text += "v " + floats(scene.vertices + 3 * i, 3) + " c " + floats(scene.colors + 3 * i, 3) + "\n";
        return text;
    }

    std::string readFile(const std::string &path) {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    // Loads `path` with stdout and stderr redirected to `capture` (the diagnostics go there: errors to stderr, warnings and info to stdout, so a
    // parse warning is seen only by watching both); returns the scene and leaves what the load wrote in `written`
    PreviewSceneC *loadCapturing(const std::string &path, const std::string &capture, std::string &written) {
        std::fflush(stdout);
        std::fflush(stderr);
        const int savedOut = dup(1);
        const int savedErr = dup(2);
        const int fd = open(capture.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        dup2(fd, 1);
        dup2(fd, 2);
        close(fd);
        PreviewSceneC *scene = ribpreview_load(path.c_str());
        std::fflush(stdout);
        std::fflush(stderr);
        dup2(savedOut, 1);
        dup2(savedErr, 2);
        close(savedOut);
        close(savedErr);
        written = readFile(capture);
        return scene;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <scratch directory>\n", argv[0]);
        return 2;
    }
    const std::string scratch = argv[1];
    const char *const scenes[] = {"examples/rib/tests/arealight-probe-quad-raytrace.rib", "examples/rib/tests/arealight-softshadow-quad-raytrace.rib"};
    int n = 0;
    for (const char *scene : scenes) {
        const std::string text = readFile(scene);
        CHECK(!text.empty(), "%s: cannot read the scene", scene);
        // the copy: two Pattern statements right after WorldBegin (a literal and a reference)
        std::string copy;
        std::istringstream lines(text);
        std::string line;
        int added = 0;
        while (std::getline(lines, line)) {
            copy += line + "\n";
            if (line.compare(0, 10, "WorldBegin") == 0) {
                copy += "Pattern \"nw_s\" \"a\" \"float f\" [1]\n";
                copy += "Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]\n";
                added += 2;
            }
        }
        CHECK(added == 2, "%s: expected one WorldBegin line, added %d Pattern lines", scene, added);
        const std::string copyPath = scratch + "/with-pattern-" + std::to_string(n++) + ".rib";
        {
            std::ofstream out(copyPath);
            out << copy;
        }
        std::string writtenOriginal, writtenCopy;
        PreviewSceneC *original = loadCapturing(scene, scratch + "/stderr-original.txt", writtenOriginal);
        PreviewSceneC *withPattern = loadCapturing(copyPath, scratch + "/stderr-copy.txt", writtenCopy);
        CHECK(original != nullptr, "%s: ribpreview_load returned NULL", scene);
        CHECK(withPattern != nullptr, "%s: ribpreview_load returned NULL for the copy with Pattern statements", scene);
        CHECK(writtenCopy.empty(), "%s: the load of the copy wrote to stdout or stderr: %s", scene, writtenCopy.c_str());
        if (original != nullptr && withPattern != nullptr) {
            CHECK(original->vertexCount > 0, "%s: no vertex extracted", scene);
            CHECK(extractionText(*original) == extractionText(*withPattern), "%s: the extraction differs from the scene without Pattern (%d and %d vertices)", scene,
                  original->vertexCount, withPattern->vertexCount);
        }
        if (original != nullptr)
            ribpreview_free(original);
        if (withPattern != nullptr)
            ribpreview_free(withPattern);
    }
    if (g_fail != 0) {
        std::printf("Pattern_PreviewIgnores: FAILED (%d)\n", g_fail);
        return 1;
    }
    std::printf("Pattern_PreviewIgnores: %d scenes OK\n", n);
    return 0;
}
