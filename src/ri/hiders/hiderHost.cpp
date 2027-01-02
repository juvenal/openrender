/**
 * Project: openRender
 *
 * File: hiderHost.cpp
 *
 * Description:
 *   See hiderHost.h. Defines the two slots, the null host and the default film. Compiled into libRIBVector as well as libRIBRender, and names no
 *   CRenderer and includes no render/ file.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "hiderHost.h"

namespace {

    // The host of no frame: nothing to do, no work
    class NullHiderHost final : public IHiderHost {
        public:
            constexpr NullHiderHost() = default;
            SHiderWorkUnit nextWork(int) override { return SHiderWorkUnit{}; }
            void commitBucket(const SHiderBucketCommit &) override {}
            void requirePrimaryVisibleRays() override {}
    };

    NullHiderHost nullHost;

    // The film of no frame: every member zero but the two descriptions it points at. The layout has no extra channel (every count 0, every array
    // null) and the filter a function that is never null (a defined one, answering 0), so a reader in libRIBVector, which has no renderer core,
    // composites a pixel with no extra channels and reads no array
    float defaultFilterFunction(float, float, float, float) {
        return 0.0f;
    }

    const OrFilmLayout defaultLayout = {sizeof(OrFilmLayout), 0, 0, 0, nullptr, nullptr, nullptr, nullptr};
    const OrFilmFilter defaultFilter = {sizeof(OrFilmFilter), 0.0f, 0.0f, 0, nullptr, defaultFilterFunction};
    const OrTransportFilm defaultFilm = {sizeof(OrTransportFilm), nullptr, nullptr, &defaultLayout, &defaultFilter, nullptr};

} // namespace

namespace detail {

    // Constant-initialised: a pointer to a static object
    IHiderHost *hiderHostSlot = &nullHost;
    const OrTransportFilm *hiderFilmSlot = &defaultFilm;

} // namespace detail

void installHiderHost(IHiderHost *host, const OrTransportFilm *film) {
    detail::hiderHostSlot = host != nullptr ? host : &nullHost;
    detail::hiderFilmSlot = film != nullptr ? film : &defaultFilm;
}

void uninstallHiderHost() {
    detail::hiderHostSlot = &nullHost;
    detail::hiderFilmSlot = &defaultFilm;
}

void installHiderHostForTest(IHiderHost *host, const OrTransportFilm *film) {
    installHiderHost(host, film);
}

void uninstallHiderHostForTest() {
    uninstallHiderHost();
}
