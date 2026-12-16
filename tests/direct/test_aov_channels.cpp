/*
 * Spec 042, Phase 3 (T068), Direct_AovChannels_raytrace (label direct; spec edge case "AOVs"): the channels of a Display work on a Bxdf object under `direct`
 * (Ci, P and N), and a channel that names a shader `output` variable has no shader to read it: it is zero, with one notice per channel per frame.
 *
 * One in-process frame of dr-plane-point.rib (Bxdf diffuse Kd 0.8 plane at z = 1, window +-0.05, a point light of intensity 10 two above it) with five custom
 * displays: the colour ("rgba"), "Ci", "P", "N" and a declared varying float `dr_out` that no shader of the scene writes. The lit colour is 0.8 * 10 / 4 on the axis, so
 *   - the Ci channel equals the colour (a Bxdf's Ci is the lit radiance the integrator wrote, opacity 1),
 *   - P is the hit point: its z is 1 and its x and y are the pixel's,
 *   - N is the plane's normal: along the z axis (its length is the classic one: a polygon's N channel is not normalised),
 *   - dr_out is 0 everywhere and one warning names it.
 *
 * Red on the Phase 2 tree: `direct` is refused on raytrace (one error, nothing rendered, the displays get no data).
 *
 * Usage: test_aov_channels [AovChannels] [raytrace|reyes|zbuffer]. The reyes row (Phase 5, T097) runs the same checks: the resolve writes the Ci-fed channel slots of its
 * fragments (T107); P and N are copied at the vertices as for any shader. The z-buffer hider has no extra samples at all, as today (hider.numExtraSamples is not read by
 * zbuffer.cpp): it also refuses arbitrary output variables (a Display of Ci, P, N or a declared variable is disabled with an error, classic frame or not), so its row asks for the colour display
 * alone and checks that the frame ran without an error and that the colour is lit.
 */
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "directHarness.h"
#include "phase3Support.h"
#include "ri.h"

using namespace directtest;

namespace {

    struct Image {
            int width = 0, height = 0, samples = 0, dataCalls = 0;
            std::vector<float> data; // `samples` floats per pixel
    };
    std::mutex g_lock;
    std::map<std::string, Image> g_images;
    int g_warnings = 0, g_errors = 0;
    std::vector<std::string> g_warningTexts;

    void *displayStart(const char *name, int width, int height, int numSamples, const char *, RtDisplayParameterFunction) {
        std::lock_guard<std::mutex> l(g_lock);
        Image &img = g_images[name];
        img.width = width;
        img.height = height;
        img.samples = numSamples;
        img.data.assign((size_t)width * height * numSamples, -1.0f);
        return &img;
    }
    int displayData(void *handle, int x, int y, int w, int h, float *data) {
        std::lock_guard<std::mutex> l(g_lock);
        Image &img = *static_cast<Image *>(handle);
        ++img.dataCalls;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                for (int k = 0; k < img.samples; ++k)
                    img.data[((size_t)(y + j) * img.width + (x + i)) * img.samples + k] = data[(j * w + i) * img.samples + k];
        return 1;
    }
    void displayFinish(void *) {}
    void errorHandler(RtInt, RtInt severity, const char *message) {
        std::lock_guard<std::mutex> l(g_lock);
        if (severity == RIE_WARNING) {
            ++g_warnings;
            g_warningTexts.push_back(message);
        }
        else if (severity >= RIE_ERROR) {
            ++g_errors;
            g_warningTexts.push_back(std::string("ERROR: ") + message);
        }
    }

    float at(const Image &img, int px, int py, int k) { return img.data[((size_t)py * img.width + px) * img.samples + k]; }

    void sectionAovChannels(const std::string &hider) {
        const std::string rib = readSceneFile("dr-plane-point.rib");
        DR_CHECK(!rib.empty());
        auto dir = scratchDir("aov");
        const std::string path = dir->path() + "/scene.rib";
        {
            std::ofstream f(path);
            f << rib;
        }
        g_images.clear();
        g_warnings = g_errors = 0;
        g_warningTexts.clear();
        const int before = renderCount();

        RtInt threads = 1;
        const char *format = "rslo";
        RtString hitsMode = (RtString) "cells";
        RiBegin(RI_NULL);
        RiErrorHandler(errorHandler);
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        RiOption(RI_SHADERFORMAT, "default", &format, RI_NULL);
        RiHider(const_cast<RtToken>(hider.c_str()), RI_NULL);
        if (hider == "raytrace")
            RiOption((RtToken) "shadingrate", (RtToken) "string camerahits", &hitsMode, RI_NULL);
        RiFormat(8, 8, 1);
        RiPixelSamples(4, 4);
        RiPixelFilter(RiBoxFilter, 1, 1);
        RiDeclare((RtToken) "dr_out", (RtToken) "varying float");
        RiCustomDisplay("aov-rgba", RI_RGBA, displayStart, displayData, displayFinish, RI_NULL);
        // the z-buffer hider cannot handle arbitrary output variables (its own, older limit: "Hider zbuffer cannot handle arbitrary output variables"), so its row asks for the colour display alone
        if (hider != "zbuffer") {
            RiCustomDisplay("+aov-ci", (RtToken) "Ci", displayStart, displayData, displayFinish, RI_NULL);
            RiCustomDisplay("+aov-p", (RtToken) "P", displayStart, displayData, displayFinish, RI_NULL);
            RiCustomDisplay("+aov-n", (RtToken) "N", displayStart, displayData, displayFinish, RI_NULL);
            RiCustomDisplay("+aov-out", (RtToken) "dr_out", displayStart, displayData, displayFinish, RI_NULL);
        }
        RiReadArchive(const_cast<RtString>(path.c_str()), nullptr, RI_NULL);
        RiEnd();

        DR_CHECK_INT(g_errors, 0);
        DR_CHECK(renderCount() - before > 0); // the body ran: the integrator rendered
        const Image &rgba = g_images["aov-rgba"], &ci = g_images["+aov-ci"], &p = g_images["+aov-p"], &n = g_images["+aov-n"], &out = g_images["+aov-out"];
        const bool delivered = rgba.dataCalls > 0 && (hider == "zbuffer" || (ci.dataCalls > 0 && p.dataCalls > 0 && n.dataCalls > 0 && out.dataCalls > 0));
        DR_CHECK(delivered);
        if (!delivered) {
            for (const auto &entry : g_images)
                std::printf("  display \"%s\": %d data call(s), %d sample(s)\n", entry.first.c_str(), entry.second.dataCalls, entry.second.samples);
            for (const std::string &t : g_warningTexts)
                std::printf("  %s", t.c_str());
            return;
        }
        DR_CHECK_INT(rgba.samples, 4);
        if (hider == "zbuffer") {
            int litZ = 0;
            for (int py = 0; py < 8; ++py)
                for (int px = 0; px < 8; ++px)
                    litZ += at(rgba, px, py, 0) > 0.0f ? 1 : 0;
            std::printf("AovChannels zbuffer: lit %d of 64\n", litZ);
            DR_CHECK_INT(litZ, 64);
            return;
        }
        DR_CHECK_INT(ci.samples, 3);
        DR_CHECK_INT(p.samples, 3);
        DR_CHECK_INT(n.samples, 3);
        DR_CHECK_INT(out.samples, 1);
        double worstCi = 0, worstPz = 0, worstN = 0, worstOut = 0;
        int lit = 0;
        for (int py = 0; py < 8; ++py)
            for (int px = 0; px < 8; ++px) {
                lit += at(rgba, px, py, 0) > 0.0f ? 1 : 0;
                for (int k = 0; k < 3; ++k)
                    worstCi = std::max(worstCi, (double)std::fabs(at(ci, px, py, k) - at(rgba, px, py, k)));
                worstPz = std::max(worstPz, (double)std::fabs(at(p, px, py, 2) - 1.0f));
                const double nx = at(n, px, py, 0), ny = at(n, px, py, 1), nz = at(n, px, py, 2);
                const double len = std::sqrt(nx * nx + ny * ny + nz * nz); // a polygon's N channel is not normalised (the classic matte plane writes the same length): the direction is what is checked
                worstN = std::max(worstN, len > 0.0 ? std::fabs(std::fabs(nz) / len - 1.0) : 1.0);
                worstOut = std::max(worstOut, (double)std::fabs(at(out, px, py, 0)));
            }
        std::printf("AovChannels: lit %d, max |Ci - rgb| %.3e, max |P.z - 1| %.3e, N defect %.3e, max |dr_out| %.3e\n", lit, worstCi, worstPz, worstN, worstOut);
        DR_CHECK_INT(lit, 64);
        DR_CHECK(worstCi <= 1e-6);
        DR_CHECK(worstPz <= 1e-5);
        DR_CHECK(worstN <= 1e-5);
        DR_CHECK(worstOut == 0.0);
        int named = 0;
        for (const std::string &t : g_warningTexts)
            named += t.find("dr_out") != std::string::npos ? 1 : 0;
        DR_CHECK_INT(named, 1); // one notice per channel per frame
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "AovChannels";
    const std::string hider = argc > 2 ? argv[2] : "raytrace";
    if (which != "AovChannels" || (hider != "raytrace" && hider != "reyes" && hider != "zbuffer")) {
        std::printf("usage: test_aov_channels [AovChannels] [raytrace|reyes|zbuffer]\n");
        return 2;
    }
    sectionAovChannels(hider);
    return DR_RESULT(("Direct_AovChannels_" + hider).c_str());
}
