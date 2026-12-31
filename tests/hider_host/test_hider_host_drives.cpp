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
 *   phases, Phase 2: F work and commit, G send, W ray flags): the dispatcher answers nothing and counts a call, the client socket is a closed
 *   descriptor, the ray flags are a value that a write would change. A hider that still reaches the core for any of them leaves a call
 *   counted, a value moved, a bucket committed to the core, or ends the process on the closed socket.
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
#include <string>

#include "attributes.h"
#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"

using namespace regtest;

namespace {

    // The clusters this phase moved (data-model.md "The 23 names")
    const unsigned kPhase2Poison = hhtest::kF | hhtest::kG | hhtest::kW;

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
        return finish((std::string("HiderHost_Drives_") + argv[2]).c_str());
    }
    if (mode == "noreach") {
        for (int i = 0; i < hhtest::kNumReal; i++)
            drive(static_cast<hhtest::EReal>(i), kPhase2Poison);
        return finish("HiderHost_NoCoreReach");
    }
    std::fprintf(stderr, "usage: test_hider_host_drives drives <reyes|zbuffer|raytrace|photon> | noreach\n");
    return 2;
}
