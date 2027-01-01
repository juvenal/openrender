/**
 * Project: openRender
 *
 * File: test_hider_host_drives.cpp
 *
 * Description:
 *   Spec 064 (hider host interface): HiderHost_Drives_<hider> (argument "drives <reyes|zbuffer|raytrace|photon>") and HiderHost_NoCoreReach
 *   (argument "noreach"). Each built-in hider, built through its registered table (wrapped by hostDouble.cpp, which installs a
 *   scripted double host around the table's create and destroy), is driven by the double on a one-bucket frame (a photon bundle for the
 *   photon hider): it finishes, asks the double for work until End, hands the bucket to commitBucket once with the rectangle and the bucket
 *   the frame has, and requests the primary-visible rays from its constructor where it did before (raytrace and photon).
 *
 *   NoCoreReach runs the same four with the CRenderer statics of the clusters moved so far poisoned (research R12; the set grows with the
 *   phases, Phase 2: F work and commit, G send, W ray flags; Phase 3 adds D, the film's layout, Phase 4 adds E, the
 *   pixel filter): the dispatcher answers nothing and counts a
 *   call, the client socket is a closed descriptor, the ray flags are a value that a write would change, the layout statics say "no extra
 *   channels", the filter statics say a zero extent in the other mode with no kernel and no function. The scripted double's film holds a null-array layout with every count zero, so each hider composites a pixel with no extra
 *   channels and reads no array. A hider that still reaches the core for any of them leaves a call counted, a value moved, a bucket committed to
 *   the core, or ends the process on the closed socket.
 *
 *   Phase 3 also gives the Drives tests the layout cases (layoutCases): on an AOV frame, rendered through a recording host that forwards to the core,
 *   the film the hider reads is the double's. The images of a frame whose film is a copy of the core's layout and whose statics are poisoned equal
 *   the unpoisoned frame's; a film that says the second non-composited channel has no samples leaves that image at its defaults and changes no
 *   other. The two hiders that can output AOVs (reyes and raytrace) run both cases; zbuffer and photon have no AOV frame.
 *
 *   Phase 4 gives them the filter cases (filterCases): on the filter scenes of the three image hiders, in precomputed and in continuous mode, a
 *   film whose filter is a copy of the core's (its function counting its calls) with the filter statics poisoned gives the unpoisoned frame's image
 *   (the continuous function is called, the precomputed kernel is read with no call; zbuffer reads the kernel in both modes), and a film whose
 *   filter is a box gives another image.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "attributes.h"
#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"

using namespace regtest;

namespace {

    // The clusters moved so far (data-model.md "The 23 names"): Phase 2 moved F, G and W, Phase 3 adds D (the film's layout), Phase 4 adds E (the pixel filter)
    const unsigned kPoisonSoFar = hhtest::kF | hhtest::kG | hhtest::kW | hhtest::kD | hhtest::kE;

    std::string sceneFor(hhtest::EReal real) {
        const std::string name = hhtest::wrappedName(real);
        if (real == hhtest::kPhoton)
            return "Option \"limits\" \"numthreads\" [1]\n"
                   "Hider \"" + name + "\" \"int emit\" [200]\n"
                   "Projection \"perspective\" \"fov\" 45\n"
                   "Format 32 24 1\n"
                   "Translate 0 -1 5\n"
                   "WorldBegin\n"
                   "  LightSource \"pointlight\" 1 \"intensity\" [4] \"from\" [0 2.2 0.5]\n"
                   "  Attribute \"photon\" \"string globalmap\" [\"hh_drive_photon.gpm\"]\n"
                   "  Surface \"matte\"\n"
                   "  Polygon \"P\" [-3 0 -3  -3 0 3  3 0 3  3 0 -3]\n"
                   "  Sphere 0.6 -0.6 0.6 360\n"
                   "WorldEnd\n";
        return "Option \"limits\" \"numthreads\" [1]\n"
               "Option \"limits\" \"bucketsize\" [16 16]\n"
               "Hider \"" + name + "\"\n"
               "Format 16 16 1\n"
               "PixelSamples 1 1\n"
               "Projection \"perspective\" \"fov\" 30\n"
               "Translate 0 0 4\n"
               "Display \"hh_drive_" + std::string(hhtest::realName(real)) + ".tif\" \"file\" \"rgba\"\n"
               "WorldBegin\n"
               "  LightSource \"distantlight\" 1\n"
               "  Surface \"matte\"\n"
               "  Sphere 1 -1 1 360\n"
               "WorldEnd\n";
    }

    void drive(hhtest::EReal real, unsigned poisonClusters) {
        const char *what = hhtest::realName(real);
        const bool poisoned = poisonClusters != 0;
        const bool photon = real == hhtest::kPhoton;
        const bool asksForRays = real == hhtest::kRaytrace || photon;

        hhtest::resetSetup();
        hhtest::CScriptedHost host;
        if (photon)
            host.script.push_back({SHiderWorkUnit::PhotonBundle, 0, 0, 200, 0});
        else
            host.script.push_back({SHiderWorkUnit::Bucket, 0, 0, 0, 0});
        hhtest::CPoison poison(poisonClusters);

        hhtest::setup().mode = hhtest::SWrapSetup::Script;
        hhtest::setup().scripted = &host;
        hhtest::setup().poison = poisoned ? &poison : nullptr;

        const SSession s = renderRib(sceneFor(real), std::string("hh_drive_") + what + ".rib");
        const hhtest::SWrapSetup &w = hhtest::setup();

        REG_CHECK_MSG(s.frames.errors() == 0, "[%s] errors:\n%s", what, s.frames.text().c_str());
        REG_CHECK_MSG(w.created == 1 && w.destroyed == 1, "[%s] the hider was built %d and destroyed %d times", what, w.created, w.destroyed);
        // it finished: it asked until End, and it asked once more than it had units
        REG_CHECK_MSG(host.endAnswers >= 1 && host.workCalls == (int)host.script.size() + host.endAnswers, "[%s] %d work calls, %d End answers", what, host.workCalls, host.endAnswers);

        if (photon) {
            REG_CHECK_MSG(host.commits.empty(), "[%s] %zu commits from a photon hider", what, host.commits.size());
        }
        else {
            REG_CHECK_MSG(host.commits.size() == 1, "[%s] %zu commits", what, host.commits.size());
            if (host.commits.size() == 1) {
                const SHiderBucketCommit &c = host.commits[0].commit;
                REG_CHECK_MSG(c.left == 0 && c.top == 0 && c.xpixels == 16 && c.ypixels == 16 && c.xBucket == 0 && c.yBucket == 0,
                              "[%s] the commit is (%d, %d, %d x %d) of bucket (%d, %d)", what, c.left, c.top, c.xpixels, c.ypixels, c.xBucket, c.yBucket);
                REG_CHECK_MSG(c.pixels != nullptr, "[%s] no pixels", what);
                REG_CHECK_MSG(host.commits[0].afterFirstWork, "[%s] the commit came before the first work request", what);
            }
        }

        // the rays: asked once, from the constructor (before the first work request), by the two hiders that asked before
        REG_CHECK_MSG(host.flagRequests == (asksForRays ? 1 : 0), "[%s] %d ray-flag requests", what, host.flagRequests);
        REG_CHECK_MSG(host.flagRequestsAfterFirstWork == 0, "[%s] a ray-flag request came after the loop started", what);
        if (w.flagsBeforeCreate.size() == 1 && w.flagsAfterCreate.size() == 1 && !poisoned)
            REG_CHECK_MSG(w.flagsBeforeCreate[0] == w.flagsAfterCreate[0], "[%s] the constructor wrote raytracingFlags itself", what);

        // nothing reached the core's commit, and the poison was not touched
        REG_CHECK_MSG(static_cast<int>(CRenderer::numRenderedBuckets) == 0, "[%s] the core committed %d buckets", what, static_cast<int>(CRenderer::numRenderedBuckets));
        if (poisoned) {
            for (const std::string &r : poison.reached())
                REG_CHECK_MSG(false, "[%s] the hider reached the core: %s", what, r.c_str());
        }
        hhtest::resetSetup();
    }

    // ---- the layout cases ----------------------------------------------------------------------------------------

    // A film whose layout is the test's own copy of the core's (built in the wrapper's create, when the statics are set), optionally with the second
    // non-composited channel given no samples (its image then stays at the defaults)
    struct SFilmCopy {
            std::vector<int> sampleOrder, compOrder, nonCompOrder;
            std::vector<float> defaults;
            OrFilmLayout layout = {};
            OrTransportFilm film = {};

            template <typename T>
            static const T *dataOf(const std::vector<T> &v) {
                return v.empty() ? nullptr : v.data();
            }

            const OrTransportFilm *build(const OrTransportFilm &core, bool blankSecond) {
                sampleOrder.assign(CRenderer::sampleOrder, CRenderer::sampleOrder + 2 * CRenderer::numExtraChannels);
                compOrder.assign(CRenderer::compChannelOrder, CRenderer::compChannelOrder + 4 * CRenderer::numExtraCompChannels);
                nonCompOrder.assign(CRenderer::nonCompChannelOrder, CRenderer::nonCompChannelOrder + 4 * CRenderer::numExtraNonCompChannels);
                defaults.assign(CRenderer::sampleDefaults, CRenderer::sampleDefaults + CRenderer::numExtraSamples);
                if (blankSecond && CRenderer::numExtraNonCompChannels >= 2)
                    nonCompOrder[4 + 1] = 0; // entry 1's number of samples
                layout = *core.layout;
                layout.sampleOrder = dataOf(sampleOrder);
                layout.compChannelOrder = dataOf(compOrder);
                layout.nonCompChannelOrder = dataOf(nonCompOrder);
                layout.sampleDefaults = dataOf(defaults);
                film = core;
                film.layout = &layout;
                return &film;
            }
    };

    // One AOV frame of `kind` (mixed or noncomp) on the hider; returns the bytes of its display files in order (rgba, then the AOVs)
    std::vector<std::string> aovFrame(hhtest::EReal real, const char *kind, int numAovs, bool copyFilm, bool blank, bool poisonLayout) {
        const char *what = hhtest::realName(real);
        hhtest::resetSetup();
        SFilmCopy copy;
        hhtest::CPoison poison(hhtest::kD);
        hhtest::setup().mode = hhtest::SWrapSetup::Record;
        if (copyFilm)
            hhtest::setup().makeFilm = [&copy, blank](const OrTransportFilm &core) { return copy.build(core, blank); };
        if (poisonLayout)
            hhtest::setup().poison = &poison;

        const std::string base = std::string("aov-") + kind + "-" + what;
        const std::string rib = hhtest::wrapScene(hhtest::readText(std::string(HH_SCENES) + "/" + base + ".rib"), real);
        REG_CHECK_MSG(!rib.empty(), "[%s layout %s] the scene is missing", what, kind);
        const SSession s = renderRib(rib, "hh_layout_" + base + (copyFilm ? (blank ? "_blank" : "_copy") : "_core") + ".rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[%s layout %s] errors:\n%s", what, kind, s.frames.text().c_str());
        REG_CHECK_MSG(hhtest::setup().created == 1 && hhtest::setup().destroyed == 1, "[%s layout %s] the hider was not built once", what, kind);

        std::vector<std::string> files;
        files.push_back(hhtest::readText(base + ".tif"));
        for (int i = 0; i < numAovs; i++)
            files.push_back(hhtest::readText(base + "-" + std::to_string(i) + ".tif"));
        for (size_t i = 0; i < files.size(); i++)
            REG_CHECK_MSG(!files[i].empty(), "[%s layout %s] display file %zu is missing", what, kind, i);
        hhtest::resetSetup();
        return files;
    }

    void layoutCases(hhtest::EReal real) {
        if (real != hhtest::kReyes && real != hhtest::kRaytrace)
            return; // zbuffer and photon output no AOV: their case is the null-array layout of drive()
        const char *what = hhtest::realName(real);

        // the film is a copy of the core's and the statics say "no extra channels" while the hider works: the images are the core's own
        const std::vector<std::string> reference = aovFrame(real, "mixed", 3, false, false, false);
        const std::vector<std::string> viaFilm = aovFrame(real, "mixed", 3, true, false, true);
        REG_CHECK_MSG(reference.size() == viaFilm.size(), "[%s layout] %zu files against %zu", what, reference.size(), viaFilm.size());
        for (size_t i = 0; i < reference.size() && i < viaFilm.size(); i++)
            REG_CHECK_MSG(reference[i] == viaFilm[i], "[%s layout] display file %zu differs when the hider reads the film and the statics are poisoned", what, i);
        // the AOVs are not all the same image (the comparison above would be empty of meaning)
        REG_CHECK_MSG(reference.size() == 4 && reference[2] != reference[3], "[%s layout] the two float AOVs are the same image", what);

        // the film says the second non-composited channel has no samples: its image stays at the defaults, the colour and the first AOV do not change
        const std::vector<std::string> plain = aovFrame(real, "noncomp", 2, false, false, false);
        const std::vector<std::string> blanked = aovFrame(real, "noncomp", 2, true, true, false);
        REG_CHECK_MSG(plain.size() == 3 && blanked.size() == 3, "[%s layout] %zu and %zu files", what, plain.size(), blanked.size());
        if (plain.size() == 3 && blanked.size() == 3) {
            REG_CHECK_MSG(plain[0] == blanked[0], "[%s layout] the colour image changed with a channel left blank", what);
            REG_CHECK_MSG(plain[1] == blanked[1], "[%s layout] the first AOV changed with the second left blank", what);
            REG_CHECK_MSG(plain[2] != blanked[2], "[%s layout] the second AOV is the same with no samples in the film: the hider did not read the film's count", what);
        }
    }

    // ---- the filter cases ----------------------------------------------------------------------------------------

    RtFilterFunc gRealFilter = nullptr; // the core's filter function, captured when the test's film is built (the statics are poisoned while the hider works)
    int gCopyCalls = 0;

    float countingFilter(float x, float y, float xwidth, float ywidth) {
        ++gCopyCalls;
        return gRealFilter(x, y, xwidth, ywidth);
    }

    float boxFilter(float, float, float, float) {
        return 1.0f;
    }

    // A film whose filter is the test's own: a copy of the core's kernel and function (counting its calls), or a box (every weight equal)
    struct SFilterFilm {
            std::vector<float> kernel;
            OrFilmFilter filter = {};
            OrTransportFilm film = {};

            const OrTransportFilm *build(const OrTransportFilm &core, bool box) {
                const int floats = (CRenderer::pixelXsamples + 2 * CRenderer::xSampleOffset) * (CRenderer::pixelYsamples + 2 * CRenderer::ySampleOffset);
                gRealFilter = CRenderer::pixelFilter;
                filter = *core.filter;
                if (box) {
                    kernel.assign(floats, 1.0f / floats);
                    filter.function = boxFilter;
                }
                else {
                    kernel.assign(CRenderer::pixelFilterKernel, CRenderer::pixelFilterKernel + floats);
                    filter.function = countingFilter;
                }
                filter.kernel = kernel.data();
                film = core;
                film.filter = &filter;
                return &film;
            }
    };

    // One frame of a filter scene on the hider; returns the bytes of its display file
    std::string filterFrame(hhtest::EReal real, const char *kind, bool ownFilm, bool box, bool poisonFilter, int *calls) {
        const char *what = hhtest::realName(real);
        hhtest::resetSetup();
        SFilterFilm own;
        hhtest::CPoison poison(hhtest::kE);
        hhtest::setup().mode = hhtest::SWrapSetup::Record;
        if (ownFilm)
            hhtest::setup().makeFilm = [&own, box](const OrTransportFilm &core) { return own.build(core, box); };
        if (poisonFilter)
            hhtest::setup().poison = &poison;
        gCopyCalls = 0;

        const std::string base = std::string("filter-") + kind + "-" + what;
        const std::string rib = hhtest::wrapScene(hhtest::readText(std::string(HH_SCENES) + "/" + base + ".rib"), real);
        REG_CHECK_MSG(!rib.empty(), "[%s filter %s] the scene is missing", what, kind);
        const SSession s = renderRib(rib, "hh_filter_" + base + (ownFilm ? (box ? "_box" : "_copy") : "_core") + ".rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[%s filter %s] errors:\n%s", what, kind, s.frames.text().c_str());
        REG_CHECK_MSG(hhtest::setup().created == 1 && hhtest::setup().destroyed == 1, "[%s filter %s] the hider was not built once", what, kind);
        if (poisonFilter)
            for (const std::string &r : poison.reached())
                REG_CHECK_MSG(false, "[%s filter %s] the hider reached the core: %s", what, kind, r.c_str());
        if (calls != nullptr)
            *calls = gCopyCalls;
        hhtest::resetSetup();
        std::string file = hhtest::readText(base + ".tif");
        REG_CHECK_MSG(!file.empty(), "[%s filter %s] the display file is missing", what, kind);
        return file;
    }

    void filterCases(hhtest::EReal real) {
        if (real == hhtest::kPhoton)
            return; // the photon hider filters no image
        const char *what = hhtest::realName(real);
        for (const char *kind : {"pre", "cont"}) {
            const bool continuous = std::strcmp(kind, "cont") == 0;
            // the zbuffer hider reads the precomputed kernel in both modes: no continuous function call there
            const bool callsFunction = continuous && real != hhtest::kZbuffer;

            // the film is a copy of the core's filter and the statics say "no filter" while the hider works: the image is the core's own
            int calls = 0;
            const std::string reference = filterFrame(real, kind, false, false, false, nullptr);
            const std::string viaFilm = filterFrame(real, kind, true, false, true, &calls);
            REG_CHECK_MSG(reference == viaFilm, "[%s filter %s] the image differs when the hider reads the film and the statics are poisoned", what, kind);
            REG_CHECK_MSG(callsFunction ? calls > 0 : calls == 0, "[%s filter %s] the film's function was called %d times", what, kind, calls);

            // the film's kernel and function are what the hider uses: a box filter is another image
            const std::string boxed = filterFrame(real, kind, true, true, false, nullptr);
            REG_CHECK_MSG(reference != boxed, "[%s filter %s] the image is the same with a box filter in the film: the hider did not read the film", what, kind);
        }
    }

    hhtest::EReal parse(const char *name) {
        for (int i = 0; i < hhtest::kNumReal; i++)
            if (std::strcmp(name, hhtest::realName(static_cast<hhtest::EReal>(i))) == 0)
                return static_cast<hhtest::EReal>(i);
        return hhtest::kNumReal;
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "drives" && argc > 2 && parse(argv[2]) != hhtest::kNumReal) {
        drive(parse(argv[2]), 0);
        layoutCases(parse(argv[2]));
        filterCases(parse(argv[2]));
        return finish((std::string("HiderHost_Drives_") + argv[2]).c_str());
    }
    if (mode == "noreach") {
        for (int i = 0; i < hhtest::kNumReal; i++)
            drive(static_cast<hhtest::EReal>(i), kPoisonSoFar);
        return finish("HiderHost_NoCoreReach");
    }
    std::fprintf(stderr, "usage: test_hider_host_drives drives <reyes|zbuffer|raytrace|photon> | noreach\n");
    return 2;
}
