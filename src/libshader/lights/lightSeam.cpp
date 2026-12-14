/**
 * Project: openRender
 *
 * File: lightSeam.cpp
 *
 * Description:
 *   The seam of the light service (lightSeam.h).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "lightSeam.h"

#include <atomic>

#include "common/diagnostics.h"
#include "lightRegistry.h"

namespace openrender::shading {

    namespace {
        std::atomic<ISeamLightProvider *> g_provider{nullptr};
    }

    SeamLight makeSeamLight(const char *kindName, int numParams, const OrLightParam *params, uint64_t key) {
        SeamLight light{nullptr, nullptr, key};
        light.kind = findLightKind(kindName);
        if (light.kind == nullptr) {
            error(CODE_BADTOKEN, "Unknown light kind \"%s\"\n", kindName != nullptr ? kindName : "");
            return light;
        }
        light.instance = light.kind->create(numParams, params);
        return light;
    }

    void destroySeamLight(SeamLight &light) {
        if (light.kind != nullptr && light.instance != nullptr)
            light.kind->destroy(light.instance);
        light.instance = nullptr;
    }

    void setSeamLightProvider(ISeamLightProvider *provider) {
        g_provider.store(provider, std::memory_order_release);
    }

    ISeamLightProvider *seamLightProvider() {
        return g_provider.load(std::memory_order_acquire);
    }

} // namespace openrender::shading
