/**
 * Project: openRender
 *
 * File: test_hider_film.cpp
 *
 * Description:
 *   Spec 064 (hider host interface), the film of label hider_film (argument: default | layout | filter | integrator).
 *
 *   default     HiderFilm_Default: the default film of no frame holds a default layout (every count zero, every array null) and a default filter
 *               (a function that is never null); the deep output is null; a film whose structSize stops after writeSamples (the 2.1.0 shape)
 *               has no layout, no filter and no deep output, and a 2.1.0 writer still works.
 *   layout      HiderFilm_Layout: in six AOV configurations the layout the hiders read (hiderFilm().layout, seen by an integrator's prepare, which
 *               runs after the hiders are built) has the pointers and counts of the CRenderer layout statics, and the same contents.
 *   filter      HiderFilm_Filter (spec 064 phase 4): in seven frames (both modes, square and non-square supports, one to six samples per pixel) the filter
 *               the hiders read has the width, height, mode, kernel pointer and function of the CRenderer statics, the kernel holds
 *               (pixelXsamples + 2 xSampleOffset) * (pixelYsamples + 2 ySampleOffset) floats equal to the static's, and the function answers as the static does.
 *   integrator  HiderFilm_IntegratorFrame: the OrIntegratorFrame an integrator is given (numExtraSamples, numCiChannels, ciChannelOffset) equals
 *               what the film's layout says, with the arithmetic of the core's attach step done here independently, and rendererTransport.cpp holds
 *               no read of a layout static (SC-005).
 *
 *   A frame is a real reyes frame rendered through the C API (16 x 16, one thread); the AOV channel layout comes from its Display statements.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <regex>
#include <string>
#include <vector>

#include "common/rendererc.h" // VARIABLE_CI
#include "filmDouble.h"
#include "options.h" // COptions::FILTER_MODE_*
#include "hiderHost.h"
#include "registry_testing.h"
#include "renderer.h"

using namespace regtest;

namespace {

    struct SConfig {
            const char *name;
            std::vector<const char *> aovs; // the extra Display statements
            bool matte;                     // a Matte 1 object among the geometry
            int comp, nonComp;              // the channels the layout must hold
    };

    // The six configurations of the layout test: none, one composited, one not, matte, mixed, three displays
    const std::vector<SConfig> kConfigs = {
        {"none", {}, false, 0, 0},
        {"comp", {"varying color Cs"}, false, 1, 0},
        {"noncomp", {"varying float s"}, false, 0, 1},
        {"matte", {"varying color Cs"}, true, 1, 0},
        {"mixed", {"varying color Cs", "varying float s", "varying float t"}, true, 1, 2},
        {"three", {"varying color Cs", "varying float s"}, false, 1, 1},
    };

    std::string sceneOf(const SConfig &c, int index) {
        std::string rib = "Option \"limits\" \"numthreads\" [1]\n"
                          "Option \"limits\" \"bucketsize\" [16 16]\n"
                          "Hider \"reyes\"\n"
                          "Integrator \"" FILM_DOUBLE_INTEGRATOR "\"\n"
                          "Format 16 16 1\n"
                          "PixelSamples 1 1\n"
                          "Projection \"perspective\" \"fov\" 30\n"
                          "Translate 0 0 4\n";
        const std::string base = "hf_" + std::to_string(index) + "_" + c.name;
        rib += "Display \"" + base + ".tif\" \"file\" \"rgba\"\n";
        int n = 0;
        for (const char *aov : c.aovs)
            rib += "Display \"+" + base + "_" + std::to_string(n++) + ".tif\" \"file\" \"" + aov + "\"\n";
        rib += "WorldBegin\n"
               "  LightSource \"distantlight\" 1\n"
               "  Surface \"matte\"\n";
        if (c.matte)
            rib += "  AttributeBegin\n    Matte 1\n    Translate 0.6 0 0\n    Sphere 0.5 -0.5 0.5 360\n  AttributeEnd\n";
        rib += "  Sphere 1 -1 1 360\n"
               "WorldEnd\n";
        return rib;
    }

    // The core's own rule of attachFrameTransport(), written out from a layout
    struct SCi {
            int count = 0;
            int offset[OR_INTEGRATOR_MAX_CI_CHANNELS] = {};
    };

    SCi ciOf(const std::vector<int> &comp, const std::vector<int> &nonComp) {
        SCi ci;
        for (size_t es = 0; es * 4 < comp.size() && ci.count < OR_INTEGRATOR_MAX_CI_CHANNELS; ++es)
            if (comp[es * 4 + 3] == VARIABLE_CI && comp[es * 4 + 1] == 3)
                ci.offset[ci.count++] = comp[es * 4];
        for (size_t es = 0; es * 4 < nonComp.size() && ci.count < OR_INTEGRATOR_MAX_CI_CHANNELS; ++es)
            if (nonComp[es * 4 + 3] == VARIABLE_CI && nonComp[es * 4 + 1] == 3)
                ci.offset[ci.count++] = nonComp[es * 4];
        return ci;
    }

    // Renders one frame and returns its snapshot (null when the frame did not prepare the integrator)
    const hftest::SFrameSnapshot *renderFrame(const SConfig &c, int index) {
        hftest::clearSnapshots();
        const SSession s = renderRib(sceneOf(c, index), "hf_" + std::to_string(index) + "_" + c.name + ".rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[%s] errors:\n%s", c.name, s.frames.text().c_str());
        REG_CHECK_MSG(hftest::snapshots().size() == 1, "[%s] %zu snapshots, one frame", c.name, hftest::snapshots().size());
        return hftest::snapshots().size() == 1 ? &hftest::snapshots()[0] : nullptr;
    }

    // ---- HiderFilm_Default ---------------------------------------------------------------------------------------

    void defaultFilm() {
        // the read rule: a member is there only when structSize covers it
        auto covers = [](const OrTransportFilm &f, size_t offset, size_t size) { return f.structSize >= offset + size; };

        const OrTransportFilm &film = hiderFilm(); // outside a frame
        REG_CHECK(covers(film, offsetof(OrTransportFilm, layout), sizeof(film.layout)));
        REG_CHECK(covers(film, offsetof(OrTransportFilm, filter), sizeof(film.filter)));
        REG_CHECK(covers(film, offsetof(OrTransportFilm, deepOutput), sizeof(film.deepOutput)));
        REG_CHECK(film.layout != nullptr);
        REG_CHECK(film.filter != nullptr);
        REG_CHECK_MSG(film.deepOutput == nullptr, "the default film has a deep output");

        if (film.layout != nullptr) {
            const OrFilmLayout &l = *film.layout;
            REG_CHECK(l.structSize >= offsetof(OrFilmLayout, sampleDefaults) + sizeof(l.sampleDefaults));
            REG_CHECK(l.numExtraChannels == 0 && l.numExtraCompChannels == 0 && l.numExtraNonCompChannels == 0);
            REG_CHECK(l.sampleOrder == nullptr && l.compChannelOrder == nullptr && l.nonCompChannelOrder == nullptr && l.sampleDefaults == nullptr);
        }
        if (film.filter != nullptr) {
            const OrFilmFilter &f = *film.filter;
            REG_CHECK(f.structSize >= offsetof(OrFilmFilter, function) + sizeof(f.function));
            REG_CHECK(f.width == 0.0f && f.height == 0.0f && f.mode == 0 && f.kernel == nullptr);
            REG_CHECK_MSG(f.function != nullptr, "the default filter has no function");
            if (f.function != nullptr)
                REG_CHECK(std::isfinite(f.function(0.0f, 0.0f, 0.0f, 0.0f))); // a defined function, whatever it answers
        }

        // a film of the 2.1.0 shape: its structSize stops after writeSamples, so it has no layout, no filter and no deep output
        struct SCount {
                int calls = 0, samples = 0;
        } counts;
        OrTransportFilm old;
        std::memset(&old, 0, sizeof(old));
        old.structSize = static_cast<uint32_t>(offsetof(OrTransportFilm, layout));
        old.context = &counts;
        old.writeSamples = [](void *context, int, int n, const float *, const float *) {
            SCount &c = *static_cast<SCount *>(context);
            ++c.calls;
            c.samples += n;
        };
        REG_CHECK(old.structSize == 24);
        REG_CHECK(!covers(old, offsetof(OrTransportFilm, layout), sizeof(old.layout)));
        REG_CHECK(!covers(old, offsetof(OrTransportFilm, filter), sizeof(old.filter)));
        REG_CHECK(!covers(old, offsetof(OrTransportFilm, deepOutput), sizeof(old.deepOutput)));
        const float radiance[6] = {0.5f, 0.5f, 0.5f, 0.25f, 0.25f, 0.25f};
        const float opacity[6] = {1, 1, 1, 1, 1, 1};
        old.writeSamples(old.context, 0, 2, radiance, opacity);
        REG_CHECK(counts.calls == 1 && counts.samples == 2);

        // a frame installs its own film and the default comes back afterwards
        const OrTransportFilm *before = &hiderFilm();
        const SConfig &c = kConfigs[1];
        renderFrame(c, 0);
        REG_CHECK_MSG(&hiderFilm() == before, "the default film is not back after the frame");
    }

    // ---- HiderFilm_Layout ----------------------------------------------------------------------------------------

    void layout() {
        int index = 0;
        for (const SConfig &c : kConfigs) {
            const hftest::SFrameSnapshot *s = renderFrame(c, index++);
            if (s == nullptr)
                continue;
            REG_CHECK_MSG(s->filmStructSize >= offsetof(OrTransportFilm, layout) + sizeof(void *), "[%s] the film's structSize %u does not cover the layout", c.name, s->filmStructSize);
            REG_CHECK_MSG(s->haveLayout, "[%s] the film has no layout", c.name);
            if (!s->haveLayout)
                continue;
            const OrFilmLayout &l = s->layout;
            REG_CHECK_MSG(l.structSize == sizeof(OrFilmLayout), "[%s] layout.structSize %u", c.name, l.structSize);

            // the description equals the statics: counts, pointers and what the pointers hold
            REG_CHECK_MSG(l.numExtraChannels == s->numExtraChannels, "[%s] numExtraChannels %d, static %d", c.name, l.numExtraChannels, s->numExtraChannels);
            REG_CHECK_MSG(l.numExtraCompChannels == s->numExtraCompChannels, "[%s] numExtraCompChannels %d, static %d", c.name, l.numExtraCompChannels, s->numExtraCompChannels);
            REG_CHECK_MSG(l.numExtraNonCompChannels == s->numExtraNonCompChannels, "[%s] numExtraNonCompChannels %d, static %d", c.name, l.numExtraNonCompChannels,
                          s->numExtraNonCompChannels);
            REG_CHECK_MSG(l.sampleOrder == s->pSampleOrder, "[%s] sampleOrder is not the static's array", c.name);
            REG_CHECK_MSG(l.compChannelOrder == s->pCompOrder, "[%s] compChannelOrder is not the static's array", c.name);
            REG_CHECK_MSG(l.nonCompChannelOrder == s->pNonCompOrder, "[%s] nonCompChannelOrder is not the static's array", c.name);
            REG_CHECK_MSG(l.sampleDefaults == s->pDefaults, "[%s] sampleDefaults is not the static's array", c.name);
            REG_CHECK_MSG(s->sampleOrder == s->sSampleOrder, "[%s] sampleOrder differs in content", c.name);
            REG_CHECK_MSG(s->compOrder == s->sCompOrder, "[%s] compChannelOrder differs in content", c.name);
            REG_CHECK_MSG(s->nonCompOrder == s->sNonCompOrder, "[%s] nonCompChannelOrder differs in content", c.name);
            REG_CHECK_MSG(s->defaults == s->sDefaults, "[%s] sampleDefaults differs in content", c.name);

            // the invariant of the display set-up, and the configuration's own counts
            REG_CHECK_MSG(l.numExtraCompChannels + l.numExtraNonCompChannels == l.numExtraChannels, "[%s] %d + %d != %d", c.name, l.numExtraCompChannels,
                          l.numExtraNonCompChannels, l.numExtraChannels);
            REG_CHECK_MSG(l.numExtraCompChannels == c.comp && l.numExtraNonCompChannels == c.nonComp, "[%s] %d composited and %d not composited channels, expected %d and %d", c.name,
                          l.numExtraCompChannels, l.numExtraNonCompChannels, c.comp, c.nonComp);
            REG_CHECK_MSG((s->numExtraSamples > 0) == (c.comp + c.nonComp > 0), "[%s] numExtraSamples %d", c.name, s->numExtraSamples);
        }
    }

    // ---- HiderFilm_Filter ----------------------------------------------------------------------------------------

    struct SFilterConfig {
            const char *name;
            const char *pixelFilter; // the PixelFilter statement's arguments
            const char *samples;     // PixelSamples
            bool continuous;         // Option "hider" "filter" "continuous"
    };

    // Both modes, a square and a non-square support, one and several samples per pixel
    const std::vector<SFilterConfig> kFilters = {
        {"default-pre", "\"gaussian\" 2 2", "1 1", false},   {"gaussian3-pre", "\"gaussian\" 3 3", "2 2", false},
        {"sinc-pre", "\"sinc\" 4 3", "2 3", false},          {"box-pre", "\"box\" 1 1", "1 1", false},
        {"gaussian3-cont", "\"gaussian\" 3 3", "2 2", true}, {"sinc-cont", "\"sinc\" 4 3", "2 2", true},
        {"catmull-cont", "\"catmull-rom\" 2 2", "1 1", true},
    };

    const hftest::SFrameSnapshot *renderFilterFrame(const SFilterConfig &c, int index) {
        std::string rib = "Option \"limits\" \"numthreads\" [1]\n"
                          "Option \"limits\" \"bucketsize\" [16 16]\n"
                          "Hider \"reyes\"\n"
                          "Integrator \"" FILM_DOUBLE_INTEGRATOR "\"\n";
        if (c.continuous)
            rib += "Option \"hider\" \"filter\" \"continuous\"\n";
        rib += "Format 16 16 1\n"
               "PixelSamples " +
               std::string(c.samples) + "\nPixelFilter " + c.pixelFilter +
               "\nProjection \"perspective\" \"fov\" 30\nTranslate 0 0 4\n"
               "Display \"hf_filter_" + std::to_string(index) + ".tif\" \"file\" \"rgba\"\n"
               "WorldBegin\n  LightSource \"distantlight\" 1\n  Surface \"matte\"\n  Sphere 1 -1 1 360\nWorldEnd\n";
        hftest::clearSnapshots();
        const SSession s = renderRib(rib, "hf_filter_" + std::to_string(index) + ".rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[%s] errors:\n%s", c.name, s.frames.text().c_str());
        REG_CHECK_MSG(hftest::snapshots().size() == 1, "[%s] %zu snapshots, one frame", c.name, hftest::snapshots().size());
        return hftest::snapshots().size() == 1 ? &hftest::snapshots()[0] : nullptr;
    }

    void filter() {
        int index = 0;
        bool sawPre = false, sawCont = false;
        for (const SFilterConfig &c : kFilters) {
            const hftest::SFrameSnapshot *s = renderFilterFrame(c, index++);
            if (s == nullptr)
                continue;
            REG_CHECK_MSG(s->filmStructSize >= offsetof(OrTransportFilm, filter) + sizeof(void *), "[%s] the film's structSize %u does not cover the filter", c.name, s->filmStructSize);
            REG_CHECK_MSG(s->haveFilter, "[%s] the film has no filter", c.name);
            if (!s->haveFilter)
                continue;
            const OrFilmFilter &f = s->filter;
            REG_CHECK_MSG(f.structSize == sizeof(OrFilmFilter), "[%s] filter.structSize %u", c.name, f.structSize);
            REG_CHECK_MSG(f.width == s->sWidth && f.height == s->sHeight, "[%s] the filter is %g x %g, the statics %g x %g", c.name, f.width, f.height, s->sWidth, s->sHeight);
            REG_CHECK_MSG(f.width > 0 && f.height > 0, "[%s] a zero filter extent (%g x %g)", c.name, f.width, f.height);
            REG_CHECK_MSG(f.mode == s->sMode, "[%s] mode %d, static %d", c.name, f.mode, s->sMode);
            REG_CHECK_MSG(f.mode == (c.continuous ? COptions::FILTER_MODE_CONTINUOUS : COptions::FILTER_MODE_PRECOMPUTED), "[%s] mode %d is not the scene's", c.name, f.mode);
            REG_CHECK_MSG(f.kernel == s->pKernel && f.kernel != nullptr, "[%s] kernel is not the static's array", c.name);
            REG_CHECK_MSG(f.function != nullptr && s->sFunctionSet, "[%s] the function is null", c.name);
            REG_CHECK_MSG(s->sameFunction, "[%s] the function is not the static's", c.name);

            // the kernel: the size the core builds (pixelXsamples + 2 xSampleOffset) * (pixelYsamples + 2 ySampleOffset), the same floats as the static's, summing to 1
            const size_t floats = (size_t)(s->sXSamples + 2 * s->sXOffset) * (size_t)(s->sYSamples + 2 * s->sYOffset);
            REG_CHECK_MSG(s->kernel.size() == floats && s->sKernel.size() == floats, "[%s] %zu kernel floats, expected %zu", c.name, s->kernel.size(), floats);
            REG_CHECK_MSG(s->kernel == s->sKernel, "[%s] the kernel differs from the static's in content", c.name);
            double sum = 0;
            for (float w : s->kernel)
                sum += w;
            REG_CHECK_MSG(std::fabs(sum - 1.0) < 1e-3, "[%s] the kernel sums to %g", c.name, sum);

            REG_CHECK_MSG(s->filmResponse.size() == 5 && s->filmResponse == s->staticResponse, "[%s] the film's function answers differently from the static's", c.name);
            (c.continuous ? sawCont : sawPre) = true;
        }
        REG_CHECK_MSG(sawPre && sawCont, "both modes must be exercised");
    }

    // ---- HiderFilm_IntegratorFrame -------------------------------------------------------------------------------

    void integratorFrame() {
        std::vector<SConfig> configs = kConfigs;
        configs.push_back({"ci", {"Ci"}, false, -1, -1});      // Ci as an AOV: a three-sample channel of VARIABLE_CI
        configs.push_back({"ci-mixed", {"varying color Cs", "Ci", "varying float s"}, false, -1, -1});

        bool anyCi = false;
        int index = 0;
        for (const SConfig &c : configs) {
            const hftest::SFrameSnapshot *s = renderFrame(c, index++);
            if (s == nullptr || !s->haveLayout)
                continue;
            const SCi want = ciOf(s->compOrder, s->nonCompOrder);
            const OrIntegratorFrame &f = s->frame;
            REG_CHECK_MSG(f.numCiChannels == want.count, "[%s] numCiChannels %d, the layout gives %d", c.name, f.numCiChannels, want.count);
            for (int k = 0; k < want.count && k < OR_INTEGRATOR_MAX_CI_CHANNELS; ++k)
                REG_CHECK_MSG(f.ciChannelOffset[k] == want.offset[k], "[%s] ciChannelOffset[%d] %d, the layout gives %d", c.name, k, f.ciChannelOffset[k], want.offset[k]);
            REG_CHECK_MSG(f.numExtraSamples == s->numExtraSamples, "[%s] numExtraSamples %d, static %d", c.name, f.numExtraSamples, s->numExtraSamples);
            anyCi = anyCi || want.count > 0;
        }
        REG_CHECK_MSG(anyCi, "no configuration had a Ci channel: the offsets were never compared");

        // SC-005: the attach step reads the film's layout, not the layout statics
        const std::string path = std::string(HF_SOURCE_ROOT) + "/src/ri/render/rendererTransport.cpp";
        std::string text;
        if (FILE *fp = std::fopen(path.c_str(), "rb")) {
            char buf[4096];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0)
                text.append(buf, n);
            std::fclose(fp);
        }
        REG_CHECK_MSG(!text.empty() && text.find("attachFrameTransport") != std::string::npos, "rendererTransport.cpp is not readable");
        const std::regex reads("CRenderer::(numExtraChannels|numExtraCompChannels|numExtraNonCompChannels|sampleOrder|compChannelOrder|nonCompChannelOrder|sampleDefaults)\\b");
        std::smatch m;
        if (std::regex_search(text, m, reads))
            REG_CHECK_MSG(false, "rendererTransport.cpp reads the layout static %s", m.str().c_str());
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "default") {
        defaultFilm();
        return finish("HiderFilm_Default");
    }
    if (mode == "layout") {
        layout();
        return finish("HiderFilm_Layout");
    }
    if (mode == "filter") {
        filter();
        return finish("HiderFilm_Filter");
    }
    if (mode == "integrator") {
        integratorFrame();
        return finish("HiderFilm_IntegratorFrame");
    }
    std::fprintf(stderr, "usage: test_hider_film default|layout|filter|integrator\n");
    return 2;
}
