/**
 * Project: openRender
 *
 * File: shaderGroup.cpp
 *
 * Description:
 *   ShaderGroupBuilder and the group run helpers (spec 033, contracts/shader-group.md). With one layer, which is its own group
 *   (P-Q5), the run helpers make the calls the sites made before: prepare() and execute() of the layer's instance.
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

#include <string.h>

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

    void ShaderGroupBuilder::begin(const char *statementName, const char *handleName) {
        // A layer an earlier group bound and never ended is dropped, not detached: a light is already in the frame's light list
        // (no extra reference), so releasing it here would leave that entry dangling. The renderer always ends what it begins.
        instance = nullptr;
        staged.clear();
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
            failed = Failure::Refused;
            return false;
        }
        if (!staged.empty()) {
            // Every check passed, but the group that would hold the connections exists only from Phase 4: refuse rather than drop a connection
            error(CODE_INCAPABLE, "%s: shader networks are not available yet (spec 034, Phase 4); the references of this statement check out but nothing can assemble them, the statement is refused\n",
                  where(request).c_str());
            failed = Failure::Refused;
            return false;
        }

        // A node with no reference: bound as any shader is, with its one key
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
                return false;
            }
        }
        return true;
    }

    CShaderInstance *ShaderGroupBuilder::end() {
        CShaderInstance *group = instance;
        instance = nullptr; // handed to the caller with its one reference
        staged.clear();
        return group;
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
