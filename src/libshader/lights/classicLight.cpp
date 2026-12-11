/**
 * Project: openRender
 *
 * File: classicLight.cpp
 *
 * Description:
 *   The classic adapter, the bound classic area light and the RSL 2.0 slot (spec 041, contracts/light-abi.md and classic-adapter.md). Phase 3 gives
 *   classic and boundarea their parameters and stubs that answer OR_LIGHT_STATUS_UNSUPPORTED (tasks.md Phases 8 and 9 write them). The rsl2 slot is real:
 *   registered, its create reports CODE_INCAPABLE naming spec 047 and returns NULL, and the service maps that to OR_LIGHT_STATUS_NOT_WIRED (FR-013);
 *   nothing is created in its place, and its query entries answer OR_LIGHT_STATUS_NOT_WIRED.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "lightKindSupport.h"
#include "lightRegistry.h"

namespace openrender::shading {

    namespace {

        using namespace lightkind;

        const SParamSpec kClassicParams[] = {{"shader", OR_LIGHT_PARAM_HANDLE, 1}};
        const SParamSpec kBoundAreaParams[] = {{"shader", OR_LIGHT_PARAM_HANDLE, 1}, {"info", OR_LIGHT_PARAM_HANDLE, 1}};

        OrLightInstance *createClassic(int n, const OrLightParam *p) { return checkParams("classic", n, p, kClassicParams) ? makeInstance("classic") : nullptr; }
        OrLightInstance *createBoundArea(int n, const OrLightParam *p) { return checkParams("boundarea", n, p, kBoundAreaParams) ? makeInstance("boundarea") : nullptr; }

        // The RSL 2.0 plausible light has no implementation before spec 047: it refuses, and nothing else is created in its place
        OrLightInstance *createRsl2(int, const OrLightParam *) {
            error(CODE_INCAPABLE, "RSL 2.0 plausible lights are not available in this build (spec 047)\n");
            return nullptr;
        }

        OR_LIGHT_STUB_TABLE(kClassic, "classic", createClassic, Unsupported);
        OR_LIGHT_STUB_TABLE(kBoundArea, "boundarea", createBoundArea, Unsupported);
        OR_LIGHT_STUB_TABLE(kRsl2, "rsl2", createRsl2, NotWired);

    } // namespace

    const OrLightKindTable *classicLightTable() { return &kClassic; }
    const OrLightKindTable *boundAreaLightTable() { return &kBoundArea; }
    const OrLightKindTable *rsl2LightTable() { return &kRsl2; }

} // namespace openrender::shading
