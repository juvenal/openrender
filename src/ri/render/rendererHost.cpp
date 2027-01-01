/**
 * Project: openRender
 *
 * File: rendererHost.cpp
 *
 * Description:
 *   The renderer core's implementation of the hider host (spec 064). Each call forwards to the CRenderer function the hiders called before the
 *   spec, with the same arguments, in the same order, so the work, the bytes and the locks are the ones of the starting tree.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rendererHost.h"

#include "attributes.h" // ATTRIBUTES_FLAGS_PRIMARY_VISIBLE (Graphics State)
#include "hiderHost.h"
#include "renderer.h"
#include "rendererFilm.h"

namespace {

    class CCoreHiderHost final : public IHiderHost {
        public:
            // CRenderer::dispatchJob is the frame's dispatcher (dispatchReyes or dispatchPhoton, set in beginFrame)
            SHiderWorkUnit nextWork(int thread) override {
                SHiderWorkUnit unit = {};
                CRenderer::dispatchJob(thread, unit);
                return unit;
            }

            // The commit, then, for a `-P:N` client, the bucket's remote channels: commit() sends the pixels under the network lock and unlocks it
            // before it returns, so nothing runs between the two calls (spec 064, research R3). With no client sendBucketDataChannels would end the
            // process on a closed socket, so the test stays
            void commitBucket(const SHiderBucketCommit &bucket) override {
                CRenderer::commit(bucket.left, bucket.top, bucket.xpixels, bucket.ypixels, bucket.pixels);

                if (CRenderer::netClient != INVALID_SOCKET) {
                    CRenderer::sendBucketDataChannels(bucket.xBucket, bucket.yBucket);
                }
            }

            // The same |= at the same moment (the hider's constructor): beginGeometryFrame() copies the static after the hiders are built
            void requirePrimaryVisibleRays() override {
                CRenderer::raytracingFlags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
            }
    };

    CCoreHiderHost coreHost;

} // namespace

void beginHiderHost() {
    buildFrameFilm(); // after beginDisplays() wrote the layout statics, before the first hider reads the film
    installHiderHost(&coreHost, &frameFilm().film);
}

void endHiderHost() {
    uninstallHiderHost();
}
