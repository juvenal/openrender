/**
 * Project: openRender
 *
 * File: test_state_time_globals.cpp
 *
 * Description:
 *   Spec 060 (shadow() consistency), Phase 7 (US5, FR-023 and FR-024; research R5, data-model.md section 6): State_TimeGlobalsHook. The time globals the shaders bound in
 *   a block name themselves are Graphics State's `CAttributes::timeGlobals`, filled through the third member of SShaderParameterHooks (`timeGlobals`), recomputed wherever
 *   usedParameters is (every bind and every change of the light list) and copied with the attributes. With no hooks installed the answer is 0.
 *
 *   A State-only program (see test_state_isolation.cpp); the hooks installed are test doubles that read only the handles' presence, so the doubles of
 *   state_test_doubles.h are legal slot targets.
 *
 *   Red on the starting tree by build failure: SShaderParameterHooks::timeGlobals and CAttributes::timeGlobals do not exist.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <utility>

#include "attributes.h"
#include "common/rendererc.h"
#include "shaderParameterHooks.h"
#include "stateHandles.h"
#include "state_test_doubles.h"

namespace {

    // The doubles: a surface adds PARAMETER_TIME, a displacement PARAMETER_DTIME, every active light PARAMETER_DPDTIME; usedParameters and findParameter know nothing.
    unsigned int doubleUsed(const CAttributes &) {
        return 0;
    }
    CVariable *doubleFind(const CAttributes &, const char *) {
        return nullptr;
    }
    unsigned int doubleTimeGlobals(const CAttributes &attributes) {
        unsigned int bits = 0;
        if (attributes.surface())
            bits |= PARAMETER_TIME;
        if (attributes.displacement())
            bits |= PARAMETER_DTIME;
        if (attributes.lightSources != nullptr)
            bits |= PARAMETER_DPDTIME;
        return bits;
    }

    void testNoHooks() {
        installShaderParameterHooks(nullptr);
        CCountingShader *s = newShader();
        CAttributes attributes;
        STATE_CHECK_EQ(attributes.timeGlobals, 0);
        attributes.bindSurface(ShaderGroupRef::adopt(s));
        STATE_CHECK_EQ(attributes.timeGlobals, 0); // no hooks installed: 0, as usedParameters is
        STATE_CHECK_EQ(attributes.usedParameters, 0);
    }

    void testRecomputedWhereUsedParametersIs() {
        static const SShaderParameterHooks hooks = {&doubleUsed, &doubleFind, &doubleTimeGlobals};
        installShaderParameterHooks(&hooks);
        {
            CAttributes attributes;
            STATE_CHECK_EQ(attributes.timeGlobals, 0);
            attributes.bindSurface(ShaderGroupRef::adopt(newShader()));
            STATE_CHECK_EQ(attributes.timeGlobals, PARAMETER_TIME);
            attributes.bindDisplacement(ShaderGroupRef::adopt(newShader()));
            STATE_CHECK_EQ(attributes.timeGlobals, PARAMETER_TIME | PARAMETER_DTIME);

            // copied with the attributes
            CAttributes *copy = new CAttributes(&attributes);
            STATE_CHECK_EQ(copy->timeGlobals, PARAMETER_TIME | PARAMETER_DTIME);

            // the light list: a light adds its bits, removing it takes them off again
            CCountingShader *light = newShader();
            attributes.addLight(light);
            STATE_CHECK_EQ(attributes.timeGlobals, PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME);
            attributes.removeLight(light);
            STATE_CHECK_EQ(attributes.timeGlobals, PARAMETER_TIME | PARAMETER_DTIME);
            // the copy did not see the light
            STATE_CHECK_EQ(copy->timeGlobals, PARAMETER_TIME | PARAMETER_DTIME);
            delete copy;
        }
        installShaderParameterHooks(nullptr);
    }

} // namespace

int main() {
    testNoHooks();
    testRecomputedWhereUsedParametersIs();
    return stateTestResult("State_TimeGlobalsHook");
}
