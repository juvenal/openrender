/**
 * Project: openRender
 *
 * File: shaderNetwork.cpp
 *
 * Description:
 *   CShaderNetwork and the standard-global table (spec 034, data-model.md, contracts/shader-group.md).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "shaderNetwork.h"

#include <mutex>

#include "common/rendererc.h"
#include "rendererServices.h"
#include "shader.h"

namespace openrender::shading {

    const std::vector<SStandardGlobal> &standardGlobals(const CRendererServices &services) {
        static std::vector<SStandardGlobal> table;
        static std::once_flag once;
        std::call_once(once, [&services]() {
            for (int j = (int)VARIABLE_P; j <= (int)VARIABLE_DPDTIME; ++j) {
                const CVariable *declared = services.globalVariable(j);
                if (declared == nullptr)
                    continue;
                const bool uniform = declared->container == CONTAINER_UNIFORM || declared->container == CONTAINER_CONSTANT;
                table.push_back({j, uniform, declared->numFloats});
            }
        });
        return table;
    }

    namespace {

        int indexOf(const std::vector<CShaderInstance *> &layers, const CShaderInstance *layer) {
            for (size_t i = 0; i < layers.size(); ++i)
                if (layers[i] == layer)
                    return (int)i;
            return -2; // never reached for a network the builder assembled: every endpoint is a layer
        }

        bool isUniform(const CVariable *p) {
            return p->container == CONTAINER_UNIFORM || p->container == CONTAINER_CONSTANT;
        }

    } // namespace

    CShaderNetwork::CShaderNetwork(const CShaderInstance *terminal, std::vector<CShaderInstance *> layers, std::vector<SEdge> edges)
        : terminal(terminal), layers(std::move(layers)), edges(std::move(edges)), usedParameters(0), timeGlobals(0) {
        for (CShaderInstance *layer : this->layers) {
            layer->attach();
            usedParameters |= layer->requiredParameters();
            timeGlobals |= layer->timeGlobals();
        }
        for (const SEdge &e : this->edges) {
            SConnection c;
            c.sourceLayer = indexOf(this->layers, e.source);
            c.sourceEntry = e.output->entry;
            c.sourceUniform = isUniform(e.output);
            c.destLayer = (e.dest == terminal) ? kTerminal : indexOf(this->layers, e.dest);
            c.destEntry = e.parameter->entry;
            c.destUniform = isUniform(e.parameter);
            c.numFloats = e.output->numFloats;
            connections.push_back(c);
        }
    }

    CShaderNetwork::~CShaderNetwork() {
        for (CShaderInstance *layer : layers)
            layer->detach();
    }

} // namespace openrender::shading
