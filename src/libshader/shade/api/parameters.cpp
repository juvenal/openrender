/**
 * Project: openRender
 *
 * File: api/parameters.cpp
 *
 * Description:
 *   orRslsShaderParameterCount / orRslsShaderParameter (spec 052, tasks T101; FR-014): filled from the engine's description of the loaded
 *   shader (CShader::parameters), never through libRSLInfo. A colour crosses as three floats (D18).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/handles.h"
#include "api/parameters.h"

#include <cstring>

#include "common/variable.h"
#include "libshader/shading/shader.h"

namespace openrender::rsls::internal {

    uint32_t channelsOf(OrRslsVarType type) {
        switch (type) {
            case OR_RSLS_VAR_FLOAT:
                return 1;
            case OR_RSLS_VAR_COLOR:
            case OR_RSLS_VAR_POINT:
            case OR_RSLS_VAR_VECTOR:
            case OR_RSLS_VAR_NORMAL:
                return 3;
            case OR_RSLS_VAR_MATRIX:
                return 16;
            case OR_RSLS_VAR_STRING:
                return 0;
        }
        return 0;
    }

    void buildParameters(const CShader &description, std::vector<SParamInfo> &out) {
        out.clear();
        for (const CVariable *v = description.parameters; v != nullptr; v = v->next) {
            if (v->storage != STORAGE_PARAMETER && v->storage != STORAGE_MUTABLEPARAMETER)
                continue;
            SParamInfo p;
            p.name = v->name;
            switch (v->type) {
                case TYPE_COLOR:
                    p.type = OR_RSLS_VAR_COLOR;
                    break;
                case TYPE_POINT:
                    p.type = OR_RSLS_VAR_POINT;
                    break;
                case TYPE_VECTOR:
                    p.type = OR_RSLS_VAR_VECTOR;
                    break;
                case TYPE_NORMAL:
                    p.type = OR_RSLS_VAR_NORMAL;
                    break;
                case TYPE_MATRIX:
                case TYPE_MPOINT:
                    p.type = OR_RSLS_VAR_MATRIX;
                    break;
                case TYPE_STRING:
                    p.type = OR_RSLS_VAR_STRING;
                    break;
                default:
                    p.type = OR_RSLS_VAR_FLOAT;
                    break;
            }
            p.varying = v->container == CONTAINER_UNIFORM || v->container == CONTAINER_CONSTANT ? 0 : 1;
            p.arraySize = v->numItems > 1 ? (uint32_t)v->numItems : 0u;
            p.output = v->storage == STORAGE_MUTABLEPARAMETER ? 1 : 0;
            p.channels = channelsOf(p.type);
            for (const auto &named : description.parameterSpaces) // the named space of the default (E10): only a .rslo vector default has one
                if (named.first == p.name)
                    p.space = named.second;
            const size_t items = v->numItems > 0 ? (size_t)v->numItems : 1u;
            if (v->defaultValue != nullptr) {
                if (p.type == OR_RSLS_VAR_STRING) {
                    const char *const *strings = static_cast<const char *const *>(v->defaultValue);
                    for (size_t k = 0; k < items; ++k)
                        p.defaultStrings.push_back(strings[k] != nullptr ? strings[k] : "NULL");
                }
                else {
                    const float *floats = static_cast<const float *>(v->defaultValue);
                    // items x the channels of the type: CVariable::numFloats of an array is the array's total, not its item's
                    p.defaultFloats.assign(floats, floats + items * (size_t)p.channels);
                }
            }
            for (const std::string &s : p.defaultStrings)
                p.defaultStringPointers.push_back(s.c_str());
            out.push_back(std::move(p));
        }
    }

} // namespace openrender::rsls::internal

extern "C" {

OR_RSLS_API size_t orRslsShaderParameterCount(const OrRslsShader *sh) {
    const OrRslsShader *o = openrender::rsls::internal::resolve(sh);
    return o != nullptr ? o->parameters.size() : 0;
}

OR_RSLS_API OrStatus orRslsShaderParameter(const OrRslsShader *shaderHandle, size_t index, OrRslsParameter *out) {
    using namespace openrender::rsls::internal;
    if (CCallScope::refuseReentry("orRslsShaderParameter"))
        return OR_STATUS_ERROR;
    const OrRslsShader *sh = resolve(shaderHandle);
    if (sh == nullptr || out == nullptr || out->structSize == 0 || index >= sh->parameters.size())
        return OR_STATUS_BAD_ARGUMENT;
    const SParamInfo &p = sh->parameters[index];
    OrRslsParameter filled;
    std::memset(&filled, 0, sizeof(filled));
    filled.structSize = sizeof(filled);
    filled.name = p.name.c_str();
    filled.type = p.type;
    filled.varying = p.varying;
    filled.arraySize = p.arraySize;
    filled.output = p.output;
    filled.space = p.space.c_str();
    filled.numFloats = (uint32_t)p.defaultFloats.size();
    filled.defaultFloats = p.defaultFloats.empty() ? nullptr : p.defaultFloats.data();
    filled.numStrings = (uint32_t)p.defaultStrings.size();
    filled.defaultStrings = p.defaultStringPointers.empty() ? nullptr : p.defaultStringPointers.data();
    writeStruct(out, filled);
    return OR_STATUS_OK;
}

} // extern "C"
