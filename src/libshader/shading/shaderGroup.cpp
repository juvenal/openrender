/**
 * Project: openRender
 *
 * File: shaderGroup.cpp
 *
 * Description:
 *   ShaderGroupBuilder, CShaderGroup and the group run helpers (spec 033, spec 034, contracts/shader-group.md). With one layer, which is its own group
 *   (P-Q5), the run helpers make the calls the sites made before: prepare() and execute() of the layer's instance. With references (spec 034) end()
 *   assembles a CShaderGroup: the terminal behind the network of the nodes it reads.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "shaderGroup.h"

#include <assert.h>
#include <string.h>

#include <atomic>
#include <memory>

#include "common/diagnostics.h"
#include "shaderRefs.h"
#include "shading.h"

namespace openrender::shading {

    namespace {

        const char *shaderTypeName(int type) {
            switch (type) {
                case SL_SURFACE:
                    return "surface";
                case SL_LIGHTSOURCE:
                    return "light";
                case SL_DISPLACEMENT:
                    return "displacement";
                case SL_ATMOSPHERE:
                    return "atmosphere";
                case SL_IMAGER:
                    return "imager";
                default:
                    return "unknown";
            }
        }
        const char *articleFor(const char *noun) {
            return strchr("aeiou", noun[0]) != nullptr ? "an" : "a";
        }
        // color and one of point, vector, normal: the pair a connection accepts with a warning, in either direction (research R9)
        bool isPointLike(EVariableType t) {
            return t == TYPE_POINT || t == TYPE_VECTOR || t == TYPE_NORMAL;
        }
        bool isConversionPair(EVariableType a, EVariableType b) {
            return (a == TYPE_COLOR && isPointLike(b)) || (b == TYPE_COLOR && isPointLike(a));
        }
        const CVariable *findParameter(const CVariable *list, const char *name) {
            for (const CVariable *p = list; p != nullptr; p = p->next)
                if (strcmp(p->name, name) == 0)
                    return p;
            return nullptr;
        }

        std::atomic<NetworkRunObserver> g_networkRunObserver{nullptr};

    } // namespace

    const char *variableTypeName(EVariableType type) {
        switch (type) {
            case TYPE_FLOAT:
                return "float";
            case TYPE_COLOR:
                return "color";
            case TYPE_POINT:
                return "point";
            case TYPE_VECTOR:
                return "vector";
            case TYPE_NORMAL:
                return "normal";
            case TYPE_MATRIX:
                return "matrix";
            case TYPE_STRING:
                return "string";
            case TYPE_INTEGER:
                return "integer";
            case TYPE_QUAD:
                return "htpoint";
            case TYPE_DOUBLE:
                return "double";
            case TYPE_MPOINT:
                return "mpoint";
            default:
                return "unknown";
        }
    }

    CShaderInstance *terminalOf(CShaderInstance *instance) {
        CShaderGroup *group = dynamic_cast<CShaderGroup *>(instance);
        return group != nullptr ? group->terminal() : instance;
    }

    void setNetworkRunObserver(NetworkRunObserver observer) {
        g_networkRunObserver.store(observer);
    }

    NetworkRunObserver networkRunObserver() {
        return g_networkRunObserver.load();
    }

    void ShaderGroupBuilder::begin(const char *statementName, const char *handleName) {
        // A layer an earlier group bound and never ended is dropped, not detached: a light is already in the frame's light list
        // (no extra reference), so releasing it here would leave that entry dangling. The renderer always ends what it begins.
        instance = nullptr;
        staged.clear();
        resolved.clear();
        statement = statementName != nullptr ? statementName : "";
        handle = handleName != nullptr ? handleName : "";
        failed = Failure::None;
    }

    std::string ShaderGroupBuilder::where(const ShaderRequest &request) const {
        std::string text = statement.empty() ? "Shader group" : statement;
        text += std::string(" \"") + request.name + "\"";
        if (!handle.empty())
            text += " \"" + handle + "\"";
        return text;
    }

    bool ShaderGroupBuilder::connect(const char *fromLayer, const char *fromParameter, const char *toLayer, const char *toParameter, EVariableType declaredType) {
        if (toLayer != nullptr && toLayer[0] != '\0') {
            error(CODE_BUG, "ShaderGroupBuilder: connect() feeds the layer bound next; toLayer must be null or empty\n");
            return false;
        }
        staged.push_back({fromLayer != nullptr ? fromLayer : "", fromParameter != nullptr ? fromParameter : "", toParameter != nullptr ? toParameter : "", declaredType});
        return true;
    }

    bool ShaderGroupBuilder::shader(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                                    const void **values) {
        return bindLayer(false, request, attributes, xform, host, np, tokens, values);
    }

    bool ShaderGroupBuilder::node(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                                  const void **values) {
        return bindLayer(true, request, attributes, xform, host, np, tokens, values);
    }

    bool ShaderGroupBuilder::bindLayer(bool asNode, const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np,
                                       const char **tokens, const void **values) {
        if (instance != nullptr) {
            // A second layer (O-6): a group binds one shader, its other layers are pattern nodes named through connect(). Refused before anything is
            // located, loaded, instantiated or keyed
            error(CODE_BUG, "ShaderGroupBuilder: a group binds one shader; its other layers are pattern nodes named through connect()\n");
            failed = Failure::Refused;
            return false;
        }
        failed = Failure::None;

        if (!asNode && staged.empty()) {
            // No reference: the binding of spec 033, byte for byte
            CShaderInstance *layer = system.bind(request, attributes, xform, host);
            if (layer == nullptr) {
                failed = Failure::NotBound;
                return false; // the shading system gave the diagnostic
            }

            layer->setParameters(np, tokens, values);
            // bind() built a light's categories from the shader's default __category; the RIB's own __category is set only now (GitHub #199)
            if (request.type == SL_LIGHTSOURCE)
                layer->createCategories();
            instance = layer;
            return true;
        }

        // A node, or a statement with references: look at the description first (no instance, no key)
        const CShader *description = system.find(request);
        if (description == nullptr) {
            error(CODE_NOSHADER, "Failed to find shader \"%s\"\n", request.name);
            failed = Failure::NotBound;
            return false;
        }
        if (request.type != kAnyShaderType && description->type != request.type) {
            error(CODE_NOSHADER, "Shader \"%s\" is not of the expected type\n", request.name);
            failed = Failure::NotBound;
            return false;
        }
        if (asNode && !checkNodeRules(description, request)) {
            failed = Failure::Refused;
            return false;
        }
        if (!checkReferences(description, request, attributes)) {
            resolved.clear();
            failed = Failure::Refused;
            return false;
        }
        // A node, or a statement whose references all checked out: bound as any shader is, with its one key (the references are assembled by end())
        CShaderInstance *layer = system.bind(request, attributes, xform, host);
        if (layer == nullptr) {
            failed = Failure::NotBound;
            return false;
        }
        layer->setParameters(np, tokens, values);
        instance = layer;
        return true;
    }

    // The node rules of contracts/pattern-statement.md step 6, on the description: a surface shader, and no parameter that is a declared global (R4)
    bool ShaderGroupBuilder::checkNodeRules(const CShader *description, const ShaderRequest &request) {
        if (description->type != SL_SURFACE) {
            const char *type = shaderTypeName(description->type);
            error(CODE_NOSHADER, "%s: shader \"%s\" is %s %s shader; a pattern node must be a surface shader whose output parameters are its results\n",
                  where(request).c_str(), request.name, articleFor(type), type);
            return false;
        }
        for (const CVariable *p = description->parameters; p != nullptr; p = p->next) {
            if (p->storage == STORAGE_GLOBAL) {
                error(CODE_CONSISTENCY, "%s: parameter \"%s\" of shader \"%s\" has the name and type of a declared global variable; a pattern node may not write a global, rename the parameter\n",
                      where(request).c_str(), p->name, request.name);
                return false;
            }
        }
        return true;
    }

    // Rows 6 to 13 of contracts/reference-parameters.md, in order, for each staged reference in statement order: the first failure is the one reported
    bool ShaderGroupBuilder::checkReferences(const CShader *description, const ShaderRequest &request, CAttributes *attributes) {
        const std::string at = where(request);
        resolved.clear();
        for (const SStagedReference &r : staged) {
            // 6: the handle resolves in this block now (a forward reference, a closed scope and a cycle all fail here)
            const ShaderGroupRef *entry = attributes->patterns.lookup(r.handle.c_str());
            CShaderInstance *source = entry != nullptr ? patternNodeOf(*entry) : nullptr;
            if (source == nullptr) {
                error(CODE_BADHANDLE, "%s: parameter \"%s\": no pattern node \"%s\" is defined in this scope at this statement\n", at.c_str(), r.parameter.c_str(),
                      r.handle.c_str());
                return false;
            }

            // 7: the node has that output
            // The parameter list is the loader's, last declared first: the outputs are listed in the shader's own order
            const CVariable *output = nullptr;
            std::vector<const char *> outputNames;
            for (const CVariable *p = source->parameters; p != nullptr; p = p->next) {
                if (p->storage != STORAGE_MUTABLEPARAMETER)
                    continue;
                outputNames.insert(outputNames.begin(), p->name);
                if (output == nullptr && r.output == p->name && p->numItems == 1)
                    output = p;
            }
            std::string outputs;
            for (const char *name : outputNames)
                outputs += (outputs.empty() ? "" : ", ") + std::string(name);
            if (output == nullptr) {
                if (outputs.empty())
                    error(CODE_BADTOKEN, "%s: node \"%s\" (shader \"%s\") has no output parameters\n", at.c_str(), r.handle.c_str(), source->getName());
                else
                    error(CODE_BADTOKEN, "%s: node \"%s\" (shader \"%s\") has no output \"%s\"; its outputs are: %s\n", at.c_str(), r.handle.c_str(), source->getName(),
                          r.output.c_str(), outputs.c_str());
                return false;
            }

            // 8 and 9: the consumer has the parameter and it can be fed
            const CVariable *parameter = findParameter(description->parameters, r.parameter.c_str());
            if (parameter == nullptr) {
                error(CODE_BADTOKEN, "%s: shader \"%s\" has no parameter \"%s\"\n", at.c_str(), request.name, r.parameter.c_str());
                return false;
            }
            if (parameter->storage == STORAGE_MUTABLEPARAMETER) {
                error(CODE_BADTOKEN, "%s: parameter \"%s\" of shader \"%s\" is an output; an output cannot be connected\n", at.c_str(), r.parameter.c_str(), request.name);
                return false;
            }
            if (parameter->numItems != 1) {
                error(CODE_BADTOKEN, "%s: parameter \"%s\" of shader \"%s\" is an array; arrays cannot be connected\n", at.c_str(), r.parameter.c_str(), request.name);
                return false;
            }
            if (parameter->storage == STORAGE_GLOBAL) {
                error(CODE_BADTOKEN, "%s: parameter \"%s\" of shader \"%s\" is a declared global variable (an AOV); a reference cannot feed it\n", at.c_str(),
                      r.parameter.c_str(), request.name);
                return false;
            }

            // 11: the declaration agrees with the shader
            if (r.declaredType != parameter->type) {
                error(CODE_BADTOKEN, "%s: declared reference %s but parameter \"%s\" of \"%s\" is %s\n", at.c_str(), variableTypeName(r.declaredType),
                      r.parameter.c_str(), request.name, variableTypeName(parameter->type));
                return false;
            }

            // 12: the output's type: equal, or the colour / point-like pair (accepted, with one warning)
            if (output->type != parameter->type) {
                if (!isConversionPair(output->type, parameter->type)) {
                    error(CODE_BADTOKEN, "%s: output \"%s\" of \"%s\" is %s, parameter \"%s\" of \"%s\" is %s: the types must match\n", at.c_str(), r.output.c_str(),
                          r.handle.c_str(), variableTypeName(output->type), r.parameter.c_str(), request.name, variableTypeName(parameter->type));
                    return false;
                }
                warning(CODE_CONSISTENCY,
                        "%s: implicit conversion between %s output \"%s\" of \"%s\" and %s parameter \"%s\": the three values are copied as they are and may not give the desired result\n",
                        at.c_str(), variableTypeName(output->type), r.output.c_str(), r.handle.c_str(), variableTypeName(parameter->type), r.parameter.c_str());
            }

            // 13: a varying output into a uniform parameter has no single value to give
            if (output->container != CONTAINER_UNIFORM && parameter->container == CONTAINER_UNIFORM) {
                error(CODE_BADTOKEN, "%s: output \"%s\" of \"%s\" is varying; parameter \"%s\" of \"%s\" is uniform and must be declared varying to be connected\n", at.c_str(),
                      r.output.c_str(), r.handle.c_str(), r.parameter.c_str(), request.name);
                resolved.clear();
                return false;
            }
            resolved.push_back({source, output, r.parameter, output->type != parameter->type ? SEdge::Pair::ColorPointLike : SEdge::Pair::Exact});
        }
        return true;
    }

    CShaderInstance *ShaderGroupBuilder::end() {
        CShaderInstance *group = instance;
        instance = nullptr; // handed to the caller with its one reference
        std::vector<SResolvedReference> references;
        references.swap(resolved);
        staged.clear();
        if (group == nullptr || references.empty())
            return group; // no reference: the plain instance, as in spec 033
        return assemble(group, references);
    }

    // contracts/shader-group.md "Assembly": the transitive closure of the referenced nodes, depth first in statement order, each instance once; the edges
    // deduplicated; the group takes over the terminal's reference
    CShaderInstance *ShaderGroupBuilder::assemble(CShaderInstance *terminal, const std::vector<SResolvedReference> &references) {
        std::vector<CShaderInstance *> layers;
        std::vector<SEdge> edges;
        auto addLayer = [&layers](CShaderInstance *layer) {
            for (const CShaderInstance *l : layers)
                if (l == layer)
                    return;
            layers.push_back(layer);
        };
        auto addEdge = [&edges](const SEdge &edge) {
            for (const SEdge &e : edges)
                if (e == edge)
                    return;
            edges.push_back(edge);
        };
        for (const SResolvedReference &r : references) {
            if (CShaderGroup *node = dynamic_cast<CShaderGroup *>(r.source)) {
                // a node that is itself a group: its layers are already in dependency order, its edges are copied as they are (endpoints are instances), and its
                // own terminal becomes an ordinary layer of this network
                for (CShaderInstance *layer : node->network().layers)
                    addLayer(layer);
                for (const SEdge &e : node->network().edges)
                    addEdge(e);
                addLayer(node->terminal());
            }
            else
                addLayer(r.source);
            CShaderInstance *const source = terminalOf(r.source);
            addEdge({source, r.output, terminal, findParameter(terminal->parameters, r.parameter.c_str()), r.pair});
        }
        auto network = std::make_shared<const CShaderNetwork>(terminal, std::move(layers), std::move(edges));
        return new CShaderGroup(terminal, std::move(network));
    }

} // namespace openrender::shading

namespace libshader {

    float **groupPrepare(const CShaderGroupRefTarget *group, CMemPage *&memory, float **varying, int numVertices) {
        return shaderInstanceOf(group)->prepare(memory, varying, numVertices);
    }

    void groupRefreshMovingDefaults(const CShaderGroupRefTarget *group, float **locals, int numVertices, const float *fraction) {
        shaderInstanceOf(group)->refreshMovingDefaults(locals, numVertices, fraction);
    }

    void groupExecute(CShadingContext &context, const CShaderGroupRefTarget *group, float **locals) {
        shaderInstanceOf(group)->execute(&context, locals);
    }

} // namespace libshader

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderGroup
// Description			:	The terminal behind its network (spec 034, R1)
// Comments				:	The group is the terminal's identity: it copies the terminal's flags, data and instance key, aliases its parameter list and shares its
//							transform, and takes no key of its own. It counts as one more shader instance, as any instance does.
CShaderGroup::CShaderGroup(CShaderInstance *terminal, std::shared_ptr<const openrender::shading::CShaderNetwork> network)
    : CShaderInstance(nullptr, terminal->xform), terminalInstance(terminal), networkOf(std::move(network)) {
    flags = terminal->flags;
    data = terminal->data;
    instanceKey = terminal->instanceKey;
    parameters = terminal->parameters; // aliased, not owned: a primitive variable, a message and shadername() reach the terminal (O-1, FR-018)
}

CShaderGroup::~CShaderGroup() {
    parameters = nullptr;
    networkOf.reset(); // releases the layers it holds before the terminal goes
    terminalInstance->detach();
}

void CShaderGroup::illuminate(CShadingContext *, float **) {
    assert(false && "a light never has references (FR-013)");
}

void CShaderGroup::execute(CShadingContext *context, float **locals) {
    context->runShaderNetwork(*networkOf, locals);
    terminalInstance->execute(context, locals);
}
