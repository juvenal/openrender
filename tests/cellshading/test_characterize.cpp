/**
 * tests/cellshading/test_characterize.cpp
 *
 * Spec 054 (tasks.md T018, T019): two characterisation tests that pin TODAY's behaviour. They fix nothing and change no
 * image; each is written to flip when the defect it measures is fixed (the fix is another change's, and the approved
 * expectation then changes in a PAUSE).
 *
 *   test_characterize bilinear-mesh <orender> <scenes dir> <min mesh difference> <max single-patch difference>
 *     Q11 (research R2): a bilinear patch mesh with uMult != 1. Ci = (u, v) on reyes and on raytrace, over a 2 x 2 mesh
 *     and over one patch: the largest per-pixel difference of the two renders is at least <min mesh difference> over the
 *     mesh and at most <max single-patch difference> over the single patch.
 *
 *   test_characterize static-aov <orender> <scenes dir> <max static difference> <max moving difference>
 *     Q12 (research R8, GitHub #210): in a static REYES frame an AOV and the colour built from the same variable differ
 *     inside a micropolygon (the static AOV code reads a different fourth corner); in a moving frame they agree.
 *
 * The scenes write float TIFFs into the working directory; orender runs with one thread.
 */

#include "depth_tiff.h"

#include <algorithm>
#include <cmath>
#include <string>

static bool render(const std::string &orender, const std::string &scenes, const std::string &scene, std::initializer_list<const char *> outputs) {
    for (const char *o : outputs)
        remove(o);
    const std::string command = "\"" + orender + "\" -t:1 \"" + scenes + "/" + scene + ".rib\"";
    printf("Running: %s\n", command.c_str());
    if (system(command.c_str()) != 0) {
        fprintf(stderr, "  orender failed on %s\n", scene.c_str());
        return false;
    }
    for (const char *o : outputs) {
        struct stat st;
        if (stat(o, &st) != 0) {
            fprintf(stderr, "  %s not written\n", o);
            return false;
        }
    }
    return true;
}

// The largest |a(channel ca) - b(channel cb)| over every pixel; both images must have the same size.
static bool maxDifference(const char *fileA, int ca, const char *fileB, int cb, double &out) {
    DepthImage a, b;
    if (!readFloatTiff(fileA, a) || !readFloatTiff(fileB, b))
        return false;
    if (a.width != b.width || a.height != b.height || ca >= a.channels || cb >= b.channels) {
        fprintf(stderr, "  image size or channel mismatch: %s %ux%u/%u, %s %ux%u/%u\n", fileA, a.width, a.height, a.channels, fileB, b.width, b.height, b.channels);
        return false;
    }
    out = 0;
    for (size_t i = 0; i < (size_t)a.width * a.height; ++i)
        out = std::max(out, (double)std::fabs(a.z[i * a.channels + ca] - b.z[i * b.channels + cb]));
    return true;
}

// The largest |value - ramp| of one channel, where the ramp is the pixel centre's x (alongX) or y coordinate of the
// 0..1 image the patch fills (y read in the file's row order, then bottom up; the smaller error of the two is returned).
// Informational: it says which renderer reports the true parameter. Pixel jitter of a raytrace sample is at most half a pixel.
static bool rampError(const char *file, int channel, bool alongX, double &out) {
    DepthImage img;
    if (!readFloatTiff(file, img) || channel >= img.channels)
        return false;
    double errDown = 0, errUp = 0;
    for (uint32_t y = 0; y < img.height; ++y)
        for (uint32_t x = 0; x < img.width; ++x) {
            const double value = img.z[((size_t)y * img.width + x) * img.channels + channel];
            const double pos = alongX ? (x + 0.5) / img.width : (y + 0.5) / img.height;
            errDown = std::max(errDown, std::fabs(value - pos));
            errUp = std::max(errUp, std::fabs(value - (alongX ? pos : 1.0 - pos)));
        }
    out = std::min(errDown, errUp);
    return true;
}

static int bilinearMesh(const std::string &orender, const std::string &scenes, double minMesh, double maxSingle) {
    for (const char *scene : {"bilinear-mesh-uv-reyes", "bilinear-mesh-uv-raytrace", "bilinear-single-uv-reyes", "bilinear-single-uv-raytrace"}) {
        const std::string tif = std::string(scene) + ".tif";
        if (!render(orender, scenes, scene, {tif.c_str()}))
            return 1;
    }
    double meshU = 0, meshV = 0, singleU = 0, singleV = 0;
    if (!maxDifference("bilinear-mesh-uv-reyes.tif", 0, "bilinear-mesh-uv-raytrace.tif", 0, meshU) ||
        !maxDifference("bilinear-mesh-uv-reyes.tif", 1, "bilinear-mesh-uv-raytrace.tif", 1, meshV) ||
        !maxDifference("bilinear-single-uv-reyes.tif", 0, "bilinear-single-uv-raytrace.tif", 0, singleU) ||
        !maxDifference("bilinear-single-uv-reyes.tif", 1, "bilinear-single-uv-raytrace.tif", 1, singleV))
        return 1;
    for (const char *scene : {"bilinear-mesh-uv-reyes", "bilinear-mesh-uv-raytrace"}) {
        const std::string tif = std::string(scene) + ".tif";
        double eu = 0, ev = 0;
        if (!rampError(tif.c_str(), 0, true, eu) || !rampError(tif.c_str(), 1, false, ev))
            return 1;
        printf("  %s: largest distance from the true (x, y) ramp: u %g, v %g\n", scene, eu, ev);
    }
    const double mesh = std::max(meshU, meshV), single = std::max(singleU, singleV);
    printf("  2 x 2 mesh: largest |reyes - raytrace| of (u, v) = %g (u %g, v %g); single patch: %g (u %g, v %g)\n", mesh, meshU, meshV, single, singleU, singleV);
    int rc = 0;
    if (!(mesh >= minMesh)) {
        fprintf(stderr, "  FAIL: the mesh difference %g is below %g: the suspected defect is gone or never existed (Q11)\n", mesh, minMesh);
        rc = 1;
    }
    if (!(single <= maxSingle)) {
        fprintf(stderr, "  FAIL: the single patch differs by %g, above %g\n", single, maxSingle);
        rc = 1;
    }
    return rc;
}

static int staticAov(const std::string &orender, const std::string &scenes, double maxStatic, double maxMoving) {
    double staticDiff = 0, movingDiff = 0;
    for (const char *scene : {"static-aov-corner", "moving-aov-corner"}) {
        const std::string rgba = std::string(scene) + "-rgba.tif", s = std::string(scene) + "-s.tif", t = std::string(scene) + "-t.tif";
        if (!render(orender, scenes, scene, {rgba.c_str(), s.c_str(), t.c_str()}))
            return 1;
        double ds = 0, dt = 0;
        // Ci = (s, t, s t): the AOV s is Ci.r and the AOV t is Ci.g
        if (!maxDifference(s.c_str(), 0, rgba.c_str(), 0, ds) || !maxDifference(t.c_str(), 0, rgba.c_str(), 1, dt))
            return 1;
        const double d = std::max(ds, dt);
        printf("  %s: largest |AOV - colour| = %g (s %g, t %g)\n", scene, d, ds, dt);
        (std::string(scene) == "static-aov-corner" ? staticDiff : movingDiff) = d;
    }
    int rc = 0;
    if (!(staticDiff <= maxStatic)) { // #210 fixed the static fourth corner (sync 3): the static frame agrees like the moving one (maintainer, sync3 pins)
        fprintf(stderr, "  FAIL: the static frame differs by %g, above %g: the fourth-corner defect of #210 is back\n", staticDiff, maxStatic);
        rc = 1;
    }
    if (!(movingDiff <= maxMoving)) {
        fprintf(stderr, "  FAIL: the moving frame differs by %g, above %g\n", movingDiff, maxMoving);
        rc = 1;
    }
    return rc;
}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        fprintf(stderr, "usage: %s bilinear-mesh|static-aov <orender> <scenes dir> <min mesh difference | max static difference> <max single-patch | max moving difference>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    const double lo = atof(argv[4]), hi = atof(argv[5]);
    if (mode == "bilinear-mesh")
        return bilinearMesh(argv[2], argv[3], lo, hi);
    if (mode == "static-aov")
        return staticAov(argv[2], argv[3], lo, hi);
    fprintf(stderr, "unknown mode %s\n", mode.c_str());
    return 2;
}
