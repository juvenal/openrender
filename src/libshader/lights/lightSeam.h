/**
 * Project: openRender
 *
 * File: lightSeam.h
 *
 * Description:
 *   The seam of the light service (spec 041, contracts/light-service.md "The seam", FR-027): seam lights are C++ light kinds made by a test and handed to the frame by a
 *   process-wide provider, null in production. Not installed (not in OPENRENDER_PUBLIC_HEADERS). Nothing reachable from a scene sets the provider (LightService_NoRibRoute).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTSEAM_H
#define LIGHTSEAM_H

#include <cstdint>

#include "lightAbi.h"

namespace openrender::shading {

    // A light of a registered kind, in camera space, that does not move. `instance` is null when its create failed (the rsl2 slot): the kind is kept, so the
    // service can say NOT_WIRED and substitute nothing.
    struct SeamLight {
            const OrLightKindTable *kind;
            OrLightInstance *instance;
            uint64_t key;
    };

    // Makes the instance through the kind's create (parameters in camera space). An unknown kind reports one error and returns {nullptr, nullptr, key}; a kind whose
    // create fails keeps its table with a null instance, and its create has already reported its one diagnostic.
    SeamLight makeSeamLight(const char *kindName, int numParams, const OrLightParam *params, uint64_t key);
    void destroySeamLight(SeamLight &light);

    class ISeamLightProvider {
        public:
            virtual ~ISeamLightProvider() = default;
            // The seam lights of the frame, owned by the provider (valid until the frame ends); returns their number
            virtual int seamLights(const SeamLight **out) = 0;
    };

    void setSeamLightProvider(ISeamLightProvider *provider); // a process-wide test hook; null in production
    ISeamLightProvider *seamLightProvider();

} // namespace openrender::shading

#endif
