/**
 * Project: openRender
 *
 * File: test_hider_host_default.cpp
 *
 * Description:
 *   Spec 064 (hider host interface): HiderHost_Default. Outside a frame hiderHost() and hiderFilm() answer something (never null), the
 *   default host answers End and does nothing for a commit or a ray-flag request, the default film holds nothing of a frame (zero but for its
 *   default layout and filter), and the test seam installs a host and its film and puts the defaults back (a null argument installs the default, so the slots are never null).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstring>

#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"

using namespace regtest;

int main() {
    IHiderHost *outside = &hiderHost();
    const OrTransportFilm *outsideFilm = &hiderFilm();
    REG_CHECK(outside != nullptr);
    REG_CHECK(outsideFilm != nullptr);
    REG_CHECK(outside == hhtest::defaultHost());
    REG_CHECK(outsideFilm == hhtest::defaultFilm());

    // The default host: End for every thread, and the other two calls change nothing
    for (int thread : {0, 1, 7}) {
        const SHiderWorkUnit unit = hiderHost().nextWork(thread);
        REG_CHECK_MSG(unit.kind == SHiderWorkUnit::End, "thread %d: kind %d", thread, (int)unit.kind);
    }
    const unsigned flags = CRenderer::raytracingFlags;
    const int rendered = static_cast<int>(CRenderer::numRenderedBuckets);
    float pixel = 0;
    hiderHost().commitBucket({0, 0, 16, 16, &pixel, 0, 0});
    hiderHost().requirePrimaryVisibleRays();
    REG_CHECK_MSG(CRenderer::raytracingFlags == flags, "the default host changed raytracingFlags");
    REG_CHECK_MSG(static_cast<int>(CRenderer::numRenderedBuckets) == rendered, "the default host committed a bucket");
    REG_CHECK_MSG(pixel == 0, "the default host wrote the pixels");

    // The default film holds nothing of a frame: every member zero, but the two descriptions (a default layout and filter, both all zero, the filter with a
    // function that is never null; HiderFilm_Default checks them in detail) and the structSize that says so
    REG_CHECK(outsideFilm->layout != nullptr && outsideFilm->filter != nullptr);
    OrTransportFilm rest = *outsideFilm;
    REG_CHECK(rest.structSize == sizeof(OrTransportFilm));
    rest.structSize = 0;
    rest.layout = nullptr;
    rest.filter = nullptr;
    OrTransportFilm zero;
    std::memset(&zero, 0, sizeof(zero));
    REG_CHECK(std::memcmp(&rest, &zero, sizeof(zero)) == 0);

    // The test seam: a host and a film, then the defaults back
    hhtest::CScriptedHost scripted;
    scripted.script.push_back({SHiderWorkUnit::Bucket, 3, 4, 0, 0});
    installHiderHostForTest(&scripted, &scripted.film);
    REG_CHECK(&hiderHost() == &scripted);
    REG_CHECK(&hiderFilm() == &scripted.film);
    const SHiderWorkUnit first = hiderHost().nextWork(0);
    REG_CHECK(first.kind == SHiderWorkUnit::Bucket && first.xBucket == 3 && first.yBucket == 4);
    hiderHost().requirePrimaryVisibleRays();
    REG_CHECK(scripted.flagRequests == 1);
    REG_CHECK_MSG(CRenderer::raytracingFlags == flags, "the double changed raytracingFlags");
    uninstallHiderHostForTest();
    REG_CHECK(&hiderHost() == outside);
    REG_CHECK(&hiderFilm() == outsideFilm);

    // A null host or film is the default, not a null slot
    installHiderHostForTest(&scripted, nullptr);
    REG_CHECK(&hiderHost() == &scripted && &hiderFilm() == outsideFilm);
    installHiderHostForTest(nullptr, &scripted.film);
    REG_CHECK(&hiderHost() == outside && &hiderFilm() == &scripted.film);
    uninstallHiderHostForTest();
    REG_CHECK(&hiderHost() == outside && &hiderFilm() == outsideFilm);

    return finish("HiderHost_Default");
}
