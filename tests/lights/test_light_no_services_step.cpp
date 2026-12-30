/*
 * Spec 041, Phase 3 (T025), LightService_NoServicesStep (labels light_service, shading): FR-023. The light service adds no CRendererServices member
 * and no ITracer member, so kRendererServicesVersion stays 2.9.0 (CLAUDE.md gotcha 28).
 *
 * A compile-time assertion and a runtime echo. It does not pin the headers' bytes: that rendererServices.h, tracer.h and areaLightSampler.h are
 * untouched is a validation step (tasks.md T152, a diff against the starting tree). Failure capability (T035): the mutation changes
 * kRendererServicesVersion ITSELF in src/libshader/shading/rendererServices.h to {2, 9, 1} and this file must fail to build; the constant is not
 * a copy in this test.
 *
 * Green on arrival (the services version is 2.9.0 on the starting tree): its evidence is that mutation, not a red run.
 */
#include <cstdio>

#include "libshader/shading/rendererServices.h"
#include "lightHarness.h"

using openrender::shading::kRendererServicesVersion;

static_assert(kRendererServicesVersion.major == 2 && kRendererServicesVersion.minor == 10 && kRendererServicesVersion.patch == 2,
              "spec 041 steps no services version (FR-023); spec 042 steps it to 2.10.0 by decision M2, 2026-12-15 (IAreaLightSampler::intersectEmitters), GitHub #504 to 2.10.1 (a PATCH step: destBytes is the destination's exact size) and GitHub #505 to 2.10.2 (a PATCH step: an array destination is copied whole)");

int main() {
    std::printf("kRendererServicesVersion = %d.%d.%d\n", kRendererServicesVersion.major, kRendererServicesVersion.minor, kRendererServicesVersion.patch);
    LT_CHECK_INT(kRendererServicesVersion.major, 2);
    LT_CHECK_INT(kRendererServicesVersion.minor, 10);
    LT_CHECK_INT(kRendererServicesVersion.patch, 2);
    return LT_RESULT("LightService_NoServicesStep");
}
