/**
 * Project: openRender
 *
 * File: shaderParameters.cpp
 *
 * Description:
 *   Shading's implementation of Graphics State's shader-parameter hooks.
 *   Moved verbatim from CAttributes::checkParameters() and
 *   CAttributes::findParameter() (spec 025).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "shaderParameters.h"

#include <string.h>

#include "attributes.h"
#include "libshader/closures/bxdfInstance.h"
#include "libshader/closures/closureInterim.h"
#include "common/rendererc.h"
#include "common/variable.h"
#include "shader.h"
#include "shaderNetwork.h"
#include "shaderRefs.h"
#include "shading.h"

namespace libshader {

    // The union over every layer of every slot's group (spec 034, FR-016, FR-017): requiredParameters() of a CShaderGroup is its terminal's and its network's, so
    // a node that reads P, s or dPdu makes the batch compute it though the terminal never does. The single-instance precondition of spec 025 is closed.
    unsigned int usedShaderParameters(const CAttributes &attributes) {
        unsigned int used = 0;

        // Spec 035: when a Bxdf governs (the last-bound record says so and the slot holds a Bxdf instance), the surface slot is replaced by the
        // Bxdf's substitute, interimSurfaceFor(): the captured defaultsurface, or no shader (PARAMETER_N below). A consumer installed under a
        // Bxdf adds Cs and Os, which its trees need. A foreign object in the bxdf slot is not a Bxdf instance and changes nothing.
        const openrender::shading::CBxdfInstance *bxdf = attributes.governingMaterial() == EMaterialBinding::Bxdf ? openrender::shading::bxdfInstanceOf(attributes.bxdf()) : nullptr;
        CShaderInstance *surface = bxdf != nullptr ? openrender::shading::interimSurfaceFor(*bxdf) : shaderInstanceOf(attributes.surface());

        if (attributes.displacement())
            used |= shaderInstanceOf(attributes.displacement())->requiredParameters();
        if (surface != nullptr)
            used |= surface->requiredParameters();
        if (bxdf != nullptr && (CShadingContext::frameClosureConsumer() != nullptr || CShadingContext::defaultClosureConsumer() != nullptr)) {
            used |= PARAMETER_CS | PARAMETER_OS;
            // Spec 034 (R12, FR-017): the nodes of a Bxdf's network run only when trees are built, that is only with a consumer, so their bits count only then;
            // with none the answer is the same Bxdf's without references and the frame's "static for shading" decision is unchanged
            if (bxdf->network != nullptr)
                used |= bxdf->network->usedParameters;
        }
        if (attributes.atmosphere())
            used |= shaderInstanceOf(attributes.atmosphere())->requiredParameters();
        if (attributes.interior())
            used |= shaderInstanceOf(attributes.interior())->requiredParameters();
        if (attributes.exterior())
            used |= shaderInstanceOf(attributes.exterior())->requiredParameters();

        if (surface == nullptr)
            used |= PARAMETER_N;

        for (const CActiveLight *cLight = attributes.lightSources; cLight != NULL; cLight = cLight->next) {
            used |= lightInstanceOf(*cLight)->requiredParameters();
        }

        return used;
    }

    // Spec 060: the same walk as usedShaderParameters(), over each shader's timeGlobals() (the time bits its own reads of the globals
    // gave), so a Bxdf's substitute surface stands in for the surface here as it does there
    unsigned int shaderTimeGlobals(const CAttributes &attributes) {
        unsigned int bits = 0;

        const openrender::shading::CBxdfInstance *bxdf = attributes.governingMaterial() == EMaterialBinding::Bxdf ? openrender::shading::bxdfInstanceOf(attributes.bxdf()) : nullptr;
        CShaderInstance *surface = bxdf != nullptr ? openrender::shading::interimSurfaceFor(*bxdf) : shaderInstanceOf(attributes.surface());

        if (attributes.displacement())
            bits |= shaderInstanceOf(attributes.displacement())->timeGlobals();
        if (surface != nullptr)
            bits |= surface->timeGlobals();
        if (attributes.atmosphere())
            bits |= shaderInstanceOf(attributes.atmosphere())->timeGlobals();
        if (attributes.interior())
            bits |= shaderInstanceOf(attributes.interior())->timeGlobals();
        if (attributes.exterior())
            bits |= shaderInstanceOf(attributes.exterior())->timeGlobals();

        for (const CActiveLight *cLight = attributes.lightSources; cLight != NULL; cLight = cLight->next) {
            bits |= lightInstanceOf(*cLight)->timeGlobals();
        }

        return bits;
    }

    // A primitive variable binds to the TERMINAL's parameters only (spec 034, O-1): a CShaderGroup aliases its terminal's parameter list, so this loop
    // reaches the terminal of a group and never a node's own parameters. The connection copy of the network then runs after the dispatch and wins over it.
    CVariable *findShaderParameter(const CAttributes &attributes, const char *name) {
        CVariable *cParameter;

        if (attributes.displacement()) {
            for (cParameter = shaderInstanceOf(attributes.displacement())->parameters; cParameter != NULL; cParameter = cParameter->next) {
                if (strcmp(cParameter->name, name) == 0)
                    return cParameter;
            }
        }

        if (attributes.surface()) {
            for (cParameter = shaderInstanceOf(attributes.surface())->parameters; cParameter != NULL; cParameter = cParameter->next) {
                if (strcmp(cParameter->name, name) == 0)
                    return cParameter;
            }
        }

        if (attributes.atmosphere()) {
            for (cParameter = shaderInstanceOf(attributes.atmosphere())->parameters; cParameter != NULL; cParameter = cParameter->next) {
                if (strcmp(cParameter->name, name) == 0)
                    return cParameter;
            }
        }

        // The bxdf slot is not searched (spec 025, FR-005; spec 035). Lights are never searched.
        return NULL;
    }

    const SShaderParameterHooks &shaderParameterHooks() {
        static const SShaderParameterHooks hooks = {&usedShaderParameters, &findShaderParameter, &shaderTimeGlobals};
        return hooks;
    }

} // namespace libshader
