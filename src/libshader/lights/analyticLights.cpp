/**
 * Project: openRender
 *
 * File: analyticLights.cpp
 *
 * Description:
 *   The six analytic light kinds (spec 041, contracts/light-abi.md): point, spot, distant, rect, sphere and environment, each one table defined here
 *   and registered by registerBuiltinLights(). Phase 3 gives them their parameters and a create that refuses what it does not know; every query is a
 *   stub answering OR_LIGHT_STATUS_UNSUPPORTED until tasks.md Phase 4 writes the math (lightSampling.{h,cpp}).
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

        const SParamSpec kPointParams[] = {kIntensity, kLightColor, kFrom};
        const SParamSpec kSpotParams[] = {kIntensity,
                                          kLightColor,
                                          kFrom,
                                          kTo,
                                          {"coneangle", OR_LIGHT_PARAM_FLOAT, 1},
                                          {"conedeltaangle", OR_LIGHT_PARAM_FLOAT, 1},
                                          {"beamdistribution", OR_LIGHT_PARAM_FLOAT, 1}};
        const SParamSpec kDistantParams[] = {kIntensity, kLightColor, kFrom, kTo};
        const SParamSpec kRectParams[] = {kIntensity,
                                          kLightColor,
                                          {"P0", OR_LIGHT_PARAM_POINT, 3},
                                          {"edge1", OR_LIGHT_PARAM_VECTOR, 3},
                                          {"edge2", OR_LIGHT_PARAM_VECTOR, 3},
                                          {"twosided", OR_LIGHT_PARAM_FLOAT, 1}};
        const SParamSpec kSphereParams[] = {kIntensity, kLightColor, {"center", OR_LIGHT_PARAM_POINT, 3}, {"radius", OR_LIGHT_PARAM_FLOAT, 1}};
        const SParamSpec kEnvironmentParams[] = {kIntensity, kLightColor};

        OrLightInstance *createPoint(int n, const OrLightParam *p) { return checkParams("point", n, p, kPointParams) ? makeInstance("point") : nullptr; }
        OrLightInstance *createSpot(int n, const OrLightParam *p) { return checkParams("spot", n, p, kSpotParams) ? makeInstance("spot") : nullptr; }
        OrLightInstance *createDistant(int n, const OrLightParam *p) { return checkParams("distant", n, p, kDistantParams) ? makeInstance("distant") : nullptr; }
        OrLightInstance *createRect(int n, const OrLightParam *p) { return checkParams("rect", n, p, kRectParams) ? makeInstance("rect") : nullptr; }
        OrLightInstance *createSphere(int n, const OrLightParam *p) { return checkParams("sphere", n, p, kSphereParams) ? makeInstance("sphere") : nullptr; }
        OrLightInstance *createEnvironment(int n, const OrLightParam *p) { return checkParams("environment", n, p, kEnvironmentParams) ? makeInstance("environment") : nullptr; }

        OR_LIGHT_STUB_TABLE(kPoint, "point", createPoint, Unsupported);
        OR_LIGHT_STUB_TABLE(kSpot, "spot", createSpot, Unsupported);
        OR_LIGHT_STUB_TABLE(kDistant, "distant", createDistant, Unsupported);
        OR_LIGHT_STUB_TABLE(kRect, "rect", createRect, Unsupported);
        OR_LIGHT_STUB_TABLE(kSphere, "sphere", createSphere, Unsupported);
        OR_LIGHT_STUB_TABLE(kEnvironment, "environment", createEnvironment, Unsupported);

    } // namespace

    const OrLightKindTable *pointLightTable() { return &kPoint; }
    const OrLightKindTable *spotLightTable() { return &kSpot; }
    const OrLightKindTable *distantLightTable() { return &kDistant; }
    const OrLightKindTable *rectLightTable() { return &kRect; }
    const OrLightKindTable *sphereLightTable() { return &kSphere; }
    const OrLightKindTable *environmentLightTable() { return &kEnvironment; }

} // namespace openrender::shading
