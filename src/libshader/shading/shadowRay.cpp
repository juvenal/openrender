/**
 * Project: openRender
 *
 * File: shadowRay.cpp
 *
 * Description:
 *   The far end of a ray-traced shadow(); see shadowRay.h (spec 060).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "shadowRay.h"

#include <atomic>
#include <math.h>

#include "common/algebra.h"
#include "common/diagnostics.h"
#include "shader.h"
#include "shading.h"

namespace libshader {

    ShadowSide decideShadowSide(bool executingShaderIsLight, const CShadedLight *currentLight) {
        if (executingShaderIsLight)
            return ShadowSide::Light; // a light: the photon hider runs lights outside iterateLights, so the shader's type is the test
        if (currentLight != nullptr)
            return ShadowSide::Receiver; // a surface's or volume's illuminance pass: L is the loop's light
        return ShadowSide::None;
    }

    ShadowSide shadowSide(const CShadingState *state) {
        bool isLight = false;
        const CShadedLight *currentLight = nullptr;
        if (state != nullptr) {
            currentLight = state->currentLight;
            const CShaderInstance *running = state->currentShaderInstance;
            const CShader *description = running != nullptr ? running->shaderDescription() : nullptr;
            isLight = (description != nullptr && description->type == SL_LIGHTSOURCE);
        }
        const ShadowSide side = decideShadowSide(isLight, currentLight);
        if (side == ShadowSide::None) {
            static std::atomic<bool> s_warned{false};
            if (!s_warned.exchange(true))
                warning(CODE_BADTOKEN, "shadow(\"raytrace\") outside a light shader and outside illuminance has no light direction: it returns 0 (not shadowed)\n");
        }
        return side;
    }

    void warnDeprecatedShadowName(const CShadingState *state) {
        const CShaderInstance *running = state != nullptr ? state->currentShaderInstance : nullptr;
        const CShader *description = running != nullptr ? running->shaderDescription() : nullptr;
        if (description == nullptr || description->firstDeprecation(CShader::DEPRECATED_SHADOW_NAME))
            warning(CODE_BADTOKEN, "shadow(\"shadow\", ...) is deprecated: use \"raytrace\" (shader %s)\n", running != nullptr ? const_cast<CShaderInstance *>(running)->getName() : "?");
    }

    float worldDiagonal(const float *boundMin, const float *boundMax) {
        if (boundMin == nullptr || boundMax == nullptr)
            return 1.0f;
        vector R;
        subvv(R, boundMax, boundMin);
        const float lengthSquared = dotvv(R, R);
        return lengthSquared > 0 ? sqrtf(lengthSquared) : 1.0f;
    }

    void shadowFarEnds(ShadowSide side, const CShadedLight *currentLight, float diagonal, int numVertices, const float *Ps, const float *L, float *end) {
        if (side == ShadowSide::Light) {
            for (int v = 0; v < numVertices; ++v, end += 3, Ps += 3, L += 3)
                subvv(end, Ps, L);
        }
        else if (side == ShadowSide::Receiver) {
            if (currentLight != nullptr && currentLight->distant) {
                for (int v = 0; v < numVertices; ++v, end += 3, Ps += 3, L += 3) {
                    vector reach;
                    mulvf(reach, L, diagonal);
                    addvv(end, Ps, reach);
                }
            }
            else {
                for (int v = 0; v < numVertices; ++v, end += 3, Ps += 3, L += 3)
                    addvv(end, Ps, L);
            }
        }
    }

    ShadowSide shadowEndpoints(const CShadingState *state, float diagonal, float *end, float *endDu, float *endDv, const GridDerivative &du, const GridDerivative &dv) {
        const ShadowSide side = shadowSide(state);
        if (side == ShadowSide::None)
            return side;
        const int numVertices = state->numVertices;
        shadowFarEnds(side, state->currentLight, diagonal, numVertices, state->varying[VARIABLE_PS], state->varying[VARIABLE_L], end);
        if (du.apply != nullptr)
            du.apply(du.context, endDu, end);
        if (dv.apply != nullptr)
            dv.apply(dv.context, endDv, end);
        return side;
    }

} // namespace libshader
