/**
 * Project: openRender
 *
 * File: nullHider.cpp
 *
 * Description:
 *   The "null" hider (GitHub #553). RISpec 3.2 RiHider: the hider "null" performs no pixel computation and hence produces no
 *   output. Its table provides no capability, so the frame's traits are all false: no display is set up (nothing is opened or
 *   written) and the core submits no object to it. It is a CHider only because the core builds one hider per render thread;
 *   its rendering loop returns at once. The world block is still read, and the classic integrator (which requires nothing) is
 *   accepted; an integrator that requires capabilities is refused by the pair check.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2027, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "hider.h"
#include "hiderAbi.hpp"
#include "hiderRegistry.h"

namespace {

    class CNullHider : public CHider {
        public:
            explicit CNullHider(int thread) : CHider(thread) {}

            void renderingLoop() override {}
    };

    OrHiderInstance *nullCreate(const OrHiderCreateInfo *info) {
        return instanceOf(new CNullHider(info->thread));
    }

    void nullDestroy(OrHiderInstance *instance) {
        delete hiderOf(instance);
    }

    const OrHiderTable kNullTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION},
        "null",
        nullptr,
        0,
        nullptr,
        0,
        OR_HIDER_DISPATCH_BUCKETS,
        nullptr,
        nullCreate,
        nullDestroy,
    };

} // namespace

const OrHiderTable *orHiderTableNull() {
    return &kNullTable;
}
