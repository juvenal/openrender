/**
 * Project: openRender
 *
 * File: meshLight.cpp
 *
 * Description:
 *   The mesh light kind (spec 041, contracts/light-abi.md): a one-sided emitter that samples the emitter set of a bound light through the unchanged
 *   IAreaLightSampler. Phase 3 gives it its parameters (intensity, lightcolor, emitters: the identity of a bound light) and a stub that answers
 *   OR_LIGHT_STATUS_UNSUPPORTED; tasks.md Phase 9 writes the sampling.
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

        const SParamSpec kMeshParams[] = {kIntensity, kLightColor, {"emitters", OR_LIGHT_PARAM_HANDLE, 1}};

        OrLightInstance *createMesh(int n, const OrLightParam *p) { return checkParams("mesh", n, p, kMeshParams) ? makeInstance("mesh") : nullptr; }

        OR_LIGHT_STUB_TABLE(kMesh, "mesh", createMesh, Unsupported);

    } // namespace

    const OrLightKindTable *meshLightTable() { return &kMesh; }

} // namespace openrender::shading
