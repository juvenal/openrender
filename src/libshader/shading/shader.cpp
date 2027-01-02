/**
 * Project: openRender
 *
 * File: shader.cpp
 *
 * Description:
 *   This file implements the functionality for shader.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	shader.cpp
//  Classes				:	CShader
//							CShaderInstance
//  Description			:	Implementation
//
////////////////////////////////////////////////////////////////////////
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "attributes.h"
#include "common/align.h"
#include "common/diagnostics.h"
#include "common/memory.h"
#include "serviceLookup.h"
#include "shader.h"
#include "shaderBackend.h"
#include "shaderPayload.h"
#include "shading.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CShader
// Method				:	CShader
// Description			:	Constructor
// Return Value			:	-
// Comments				:
CShader::CShader(const char *name) : CFileResource(name) {
    atomicIncrement(stats.numShaders);

    name = NULL;
    parameters = NULL;
    usedParameters = 0;
    timeGlobals = 0;
    lightVisibilityEvidence = false;
    flags = 0;
    data = NULL;
    backend = nullptr;
    payload = nullptr;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShader
// Method				:	~CShader
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CShader::~CShader() {
    CVariable *cParameter;

    atomicDecrement(stats.numShaders);

    // Ditch the parameters
    while ((cParameter = parameters) != NULL) {
        parameters = parameters->next;

        // Delete the default values, as the type they were allocated with: both
        // loaders give a string a char *[] (the strings themselves are in strings[])
        if (cParameter->defaultValue != NULL) {
            if (cParameter->type == TYPE_STRING)
                delete[] (char **)cParameter->defaultValue;
            else
                delete[] (float *)cParameter->defaultValue;
        }

        // Delete the parameter
        delete cParameter;
    }

    // Delete additional data
    if (data != NULL)
        delete data;

    // Ditch the payload: the backend's own tables, and for an RSL shader the strings and the memory they live in
    delete payload;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShader
// Method				:	analyse
// Description			:	work out if there are special parameters
// Return Value			:	-
// Comments				:
void CShader::analyse(int numGlobals) {
    CVariable *cVariable;
    int varIndex = numGlobals - 1;

    // BEWARE that this is reversed compareed to the instance order
    // hence the reversed counting of globalIndex
    for (cVariable = parameters; cVariable != NULL; cVariable = cVariable->next) {
        // Check for special parameters
        if (cVariable->storage == STORAGE_MUTABLEPARAMETER || cVariable->storage == STORAGE_GLOBAL) {
            if (type == SL_LIGHTSOURCE) {
                if (!strcmp(cVariable->name, "__nondiffuse")) {
                    if ((cVariable->numItems == 1) && cVariable->type == TYPE_FLOAT) {
                        flags |= SHADERFLAGS_NONDIFFUSE;

                        if (data == NULL)
                            data = new CLightShaderData;
                        CLightShaderData *lightData = (CLightShaderData *)data;

                        lightData->nonDiffuseIndex = varIndex;
                        lightData->nonDiffuseStep = ((cVariable->container == CONTAINER_CONSTANT) || (cVariable->container == CONTAINER_UNIFORM)) ? 0 : 1;
                    }
                    else {
                        warning(CODE_BADTOKEN, "warning type mismatch for expected definition of __nondiffuse in shader \"%s\"", name);
                    }
                }
                else if (!strcmp(cVariable->name, "__nonspecular")) {
                    if ((cVariable->numItems == 1) && cVariable->type == TYPE_FLOAT) {
                        flags |= SHADERFLAGS_NONSPECULAR;

                        if (data == NULL)
                            data = new CLightShaderData;
                        CLightShaderData *lightData = (CLightShaderData *)data;

                        lightData->nonSpecularIndex = varIndex;
                        lightData->nonSpecularStep = ((cVariable->container == CONTAINER_CONSTANT) || (cVariable->container == CONTAINER_UNIFORM)) ? 0 : 1;
                    }
                    else {
                        warning(CODE_BADTOKEN, "warning type mismatch for expected definition of __nonspecular in shader \"%s\"", name);
                    }
                }
            }
            varIndex--;
        }
    }

    if (usedParameters & PARAMETER_NONAMBIENT)
        flags |= SHADERFLAGS_NONAMBIENT;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderInstance
// Method				:	CShaderInstance
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CShaderInstance::CShaderInstance(CAttributes *, CXform *x) {
    atomicIncrement(stats.numShaderInstances);

    attach();

    xform = x;
    xform->attach();

    categories = NULL;
    parameters = NULL; // The children class may want to clone the parent's parameters here
    instanceKey = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderInstance
// Method				:	CShaderInstance
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CShaderInstance::~CShaderInstance() {
    atomicDecrement(stats.numShaderInstances);

    xform->detach();

    if (categories != NULL)
        delete[] categories;

    // Note: data is not owned by the instance

    // The children class must clear the parameter list here
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderInstance
// Method				:	CShaderInstance
// Description			:	Ctor
// Return Value			:	-
// Comments				:
void CShaderInstance::createCategories() {
    char *categoryString, *tmp;
    int numCategories;

    // Rebuilt after the RIB's parameters are set (ShaderGroupBuilder::shader, GitHub #199): drop the list built from the default
    delete[] categories;
    categories = NULL;

    if (getParameter("__category", &categoryString, NULL, NULL) == TRUE) {
        tmp = categoryString = strdup(categoryString);

        numCategories = 2;
        while (*tmp != '\0') {
            if (*tmp == ',')
                numCategories++;
            tmp++;
        }

        categories = new int[numCategories];

        // Skips a category that has no ID (no renderer services), so 0 is never
        // stored before the terminator
        libshader::parseCategories(categoryString, categories);

        free(categoryString);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	CProgrammableShaderInstance
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CProgrammableShaderInstance::CProgrammableShaderInstance(CShader *p, CAttributes *a, CXform *x) : CShaderInstance(a, x) {
    CVariable *cVariable;

    strings = NULL;
    parent = p;
    flags = parent->flags;
    data = parent->data;

    // Clone the parent's parameter list
    // BEWARE that this reverses the order (which matters when counting the globalIndex)
    for (cVariable = parent->parameters; cVariable != NULL; cVariable = cVariable->next) {
        CVariable *nVariable = new CVariable;

        *nVariable = *cVariable;
        nVariable->next = parameters;
        parameters = nVariable;

        // Allocate a new default value
        if (nVariable->type == TYPE_STRING) {
            nVariable->defaultValue = new char *[nVariable->numFloats];
            memcpy(nVariable->defaultValue, cVariable->defaultValue, nVariable->numFloats * sizeof(char *));
        }
        else {
            nVariable->defaultValue = new float[nVariable->numFloats];
            memcpy(nVariable->defaultValue, cVariable->defaultValue, nVariable->numFloats * sizeof(float));
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	~CProgrammableShaderInstance
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CProgrammableShaderInstance::~CProgrammableShaderInstance() {
    CVariable *cParameter;
    CAllocatedString *cString;

    // Ditch the parameters
    while ((cParameter = parameters) != NULL) {
        parameters = parameters->next;

        // Delete the default values
        if (cParameter->defaultValue != NULL) {
            if (cParameter->type == TYPE_STRING)
                delete[] (char **)cParameter->defaultValue;
            else
                delete[] (float *)cParameter->defaultValue;
        }

        // Delete the parameter
        delete cParameter;
    }

    // Ditch the allocated strings
    while ((cString = strings) != NULL) {
        strings = cString->next;

        free(cString->string);
        delete cString;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	persistString
// Description			:	Keep a copy of a string for the life of the instance
// Return Value			:	The copy
// Comments				:
const char *CProgrammableShaderInstance::persistString(const char *s) {
    CAllocatedString *nString = new CAllocatedString;
    nString->string = strdup(s);
    nString->next = strings;
    strings = nString;
    return nString->string;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	setParameters
// Description			:	Set the values of the parameters
// Return Value			:	-
// Comments				:
int CProgrammableShaderInstance::setParameter(const char *param, const void *val) {
    CVariable *cParameter;

    for (cParameter = parameters; cParameter != NULL; cParameter = cParameter->next) {

        if (strcmp(param, cParameter->name) == 0) {
            setByStatement.push_back(cParameter); // the value is the statement's (refreshMovingDefaults leaves it alone, GitHub #285)
            switch (cParameter->type) {
                case TYPE_FLOAT:
                {
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;
                    memcpy(dest, src, cParameter->numItems * sizeof(float));
                } break;
                case TYPE_COLOR:
                {
                    int p;
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;

                    for (p = cParameter->numItems; p > 0; p--, dest += 3, src += 3) {
                        movvv(dest, src);
                    }
                } break;
                case TYPE_VECTOR:
                {
                    int p;
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;

                    for (p = cParameter->numItems; p > 0; p--, dest += 3, src += 3) {
                        mulmv(dest, xform->from, src);
                    }
                } break;
                case TYPE_NORMAL:
                {
                    int p;
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;

                    for (p = cParameter->numItems; p > 0; p--, dest += 3, src += 3) {
                        mulmn(dest, xform->to, src);
                    }
                } break;
                case TYPE_POINT:
                {
                    int p;
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;

                    for (p = cParameter->numItems; p > 0; p--, dest += 3, src += 3) {
                        mulmp(dest, xform->from, src);
                    }
                } break;
                case TYPE_MATRIX:
                case TYPE_MPOINT:
                {
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;
                    memcpy(dest, src, cParameter->numItems * sizeof(matrix));
                } break;
                case TYPE_QUAD:
                {
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;
                    memcpy(dest, src, cParameter->numItems * sizeof(float) * 4);
                } break;
                case TYPE_DOUBLE:
                {
                    const float *src = (const float *)val;
                    float *dest = (float *)cParameter->defaultValue;
                    memcpy(dest, src, cParameter->numItems * sizeof(float) * 2);
                } break;
                case TYPE_STRING:
                {
                    const char **src = (const char **)val;
                    char **dest = (char **)cParameter->defaultValue;
                    int t;
                    CAllocatedString *nString;

                    for (t = cParameter->numItems; t > 0; t--) {

                        nString = new CAllocatedString;
                        nString->string = strdup(*src++);
                        nString->next = strings;
                        strings = nString;

                        *dest++ = nString->string;
                    }
                } break;
                case TYPE_INTEGER:
                {
                    // This should not be possible
                    error(CODE_BUG, "Integer shader variable in shader \"%s\"\n", parent->name);
                    const int *src = (const int *)val;
                    int *dest = (int *)cParameter->defaultValue;
                    memcpy(dest, src, cParameter->numItems * sizeof(int));
                } break;
                default:
                    break;
            }

            break;
        }
    }

    return cParameter != NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	setParameters
// Description			:	Set the values of the parameters
// Return Value			:	-
// Comments				:
void CProgrammableShaderInstance::setParameters(int np, const char **params, const void **vals) {
    int i;

    // Set the parameter defaults
    for (i = 0; i < np; i++) {
        if (setParameter(params[i], vals[i]) == FALSE) {
            CVariable var;

            if (parseVariable(&var, NULL, params[i]) == TRUE) {
                if (setParameter(var.name, vals[i]) == FALSE) {
                    error(CODE_BADTOKEN, "Parameter \"%s\" not found in the shader\n", var.name);
                }
            }
            else {
                error(CODE_BADTOKEN, "Parameter \"%s\" not found in the shader\n", params[i]);
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	getParameter
// Description			:	Get the current value of a parameter
// Return Value			:	TRUE if successful, FALSE othervise
// Comments				:	The second void * must be float *
//							if the type of the parameter is float/vector/matrix
//							and char ** if the type of the parameter is string.
//							iff var or globalIndex is NULL, we skip any parameters
//							which are mutable
int CProgrammableShaderInstance::getParameter(const char *name, void *dest, CVariable **var, int *globalIndex) {
    int j;
    int globalNumber = 0;
    float *destFloat;
    const float *srcFloat;
    const char **destString;
    const char **srcString;
    int *destInt;
    const int *srcInt;
    CVariable *cParameter;

    // BEWARE!
    // the instance parameters are stored in the opposite order to the
    // parent shader parameters.  The counting scheme for globals used here must
    // match that used when saving lights.  In both cases, we loop the instance
    // not the parent parameters

    for (cParameter = parameters; cParameter != NULL; cParameter = cParameter->next) {

        // retrieve the storage in which the parameter lives
        const int storage = cParameter->storage;
        if (strcmp(name, cParameter->name) == 0) {

            // Note: all parameters have storage, but for lights
            // all we have to save in the light cache are the mutable ones
            // We also only return defaults for interior and exterior (var == NULL)
            if (!(storage == STORAGE_PARAMETER && parent->type == SL_LIGHTSOURCE) && (var != NULL) && (globalIndex != NULL)) {
                *var = cParameter;
                *globalIndex = globalNumber;
                return TRUE;
            }

            switch (cParameter->type) {
                case TYPE_FLOAT:
                    destFloat = (float *)dest;
                    srcFloat = (const float *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--)
                        *destFloat++ = *srcFloat++;
                    break;
                case TYPE_COLOR:
                case TYPE_VECTOR:
                case TYPE_NORMAL:
                case TYPE_POINT:
                    destFloat = (float *)dest;
                    srcFloat = (const float *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--, destFloat += 3, srcFloat += 3)
                        movvv(destFloat, srcFloat);
                    break;
                case TYPE_MATRIX:
                case TYPE_MPOINT:
                    destFloat = (float *)dest;
                    srcFloat = (const float *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--, destFloat += 16, srcFloat += 16)
                        movmm(destFloat, srcFloat);
                    break;
                case TYPE_QUAD:
                    destFloat = (float *)dest;
                    srcFloat = (const float *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--, destFloat += 4, srcFloat += 4)
                        movqq(destFloat, srcFloat);
                    break;
                case TYPE_DOUBLE:
                    destFloat = (float *)dest;
                    srcFloat = (const float *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--) {
                        *destFloat++ = *srcFloat++;
                        *destFloat++ = *srcFloat++;
                    }
                    break;
                case TYPE_STRING:
                    destString = (const char **)dest;
                    srcString = (const char **)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--)
                        *destString++ = *srcString++;
                    break;
                case TYPE_INTEGER:
                    // This should not be possible
                    error(CODE_BUG, "Integer shader variable in shader \"%s\"\n", name);
                    destInt = (int *)dest;
                    srcInt = (const int *)cParameter->defaultValue;
                    for (j = cParameter->numItems; j > 0; j--)
                        *destInt++ = *srcInt++;
                    break;
                default:
                    break;
            }

            return TRUE;
        }
        else {
            if (!(storage == STORAGE_PARAMETER && parent->type == SL_LIGHTSOURCE))
                globalNumber++;
        }
    }

    return FALSE;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	getParameterShape
// Description			:	The stored type of a parameter and the floats it holds, writing nothing
// Return Value			:	TRUE if the instance has such a parameter
// Comments				:	The same loop over the parameters as getParameter()
bool CProgrammableShaderInstance::getParameterShape(const char *name, EVariableType &type, int &numFloats) const {
    for (const CVariable *cParameter = parameters; cParameter != NULL; cParameter = cParameter->next) {
        if (strcmp(name, cParameter->name) != 0)
            continue;

        type = cParameter->type;
        int perItem = 1;
        switch (cParameter->type) {
            case TYPE_COLOR:
            case TYPE_VECTOR:
            case TYPE_NORMAL:
            case TYPE_POINT:
                perItem = 3;
                break;
            case TYPE_MATRIX:
            case TYPE_MPOINT:
                perItem = 16;
                break;
            case TYPE_QUAD:
                perItem = 4;
                break;
            case TYPE_DOUBLE:
                perItem = 2;
                break;
            default:
                perItem = 1;
                break;
        }
        numFloats = cParameter->numItems * perItem;
        return true;
    }
    return false;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	execute
// Description			:	Actually execute the shader
// Return Value			:	-
// Comments				:
void CProgrammableShaderInstance::execute(CShadingContext *context, float **locals) {
    context->execute(this, locals);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	requiredParameters
// Description			:	Return the required parameters
// Return Value			:	-
// Comments				:
unsigned int CProgrammableShaderInstance::requiredParameters() {
    return parent->usedParameters;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	getName
// Description			:	Get the name of the shader
// Return Value			:	-
// Comments				:
const char *CProgrammableShaderInstance::getName() {
    return parent->name;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	illuminate
// Description			:	Illuminate the shading state is a lightsource shader
// Return Value			:	-
// Comments				:
void CProgrammableShaderInstance::illuminate(CShadingContext *context, float **locals) {

    // This function should never be called for non-light shaders
    assert(parent->type == SL_LIGHTSOURCE);
    context->execute(this, locals);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	prepare
// Description			:	Allocate the cache and set the parameter defaults
// Return Value			:	-
// Comments				:
float **CProgrammableShaderInstance::prepare(CMemPage *&namedMemory, float **varying, int numVertices) {
    CVariable *cVariable;
    char *data;
    float **locals;
    int totalVaryingSize;
    int i;

    // Get const pointers for fast access
    const CRslPayload *frame = rslPayloadOf(*parent);
    const int numVariables = frame->numVariables;
    const int *varyingSizes = frame->varyingSizes;

    // Compute the total memory we will need for the shader parameters
    for (totalVaryingSize = 0, i = 0; i < numVariables; i++) {
        if (varyingSizes[i] < 0)
            totalVaryingSize += -varyingSizes[i];
        else
            totalVaryingSize += varyingSizes[i] * numVertices * 3;
    }

    // Allocate memory for the temporary shader variables
    // Allocate some extra space for alignment
    data = (char *)ralloc(totalVaryingSize + numVariables * (sizeof(float *) + sizeof(float)), namedMemory);
    // The arena is reused without being cleared: a local the shader reads before it assigns it
    // would hold whatever an earlier shading pass left (GitHub #191). Zero the block, and give
    // every unset string slot the empty string, which `==`, printf and the trace labels can read.
    memset(data, 0, totalVaryingSize + numVariables * (sizeof(float *) + sizeof(float)));
    locals = (float **)data;
    data += numVariables * sizeof(float *);

    // Save the memory
    for (i = 0; i < numVariables; i++) {

        // Align the data to 64 bits
        data = align64Ptr(data);

        locals[i] = (float *)data;
        if (varyingSizes[i] < 0)
            data += -varyingSizes[i];
        else
            data += varyingSizes[i] * numVertices * 3;
    }

    {
        static const char *const emptyString = "";
        const bool haveSlots = (int)frame->stringSlot.size() == numVariables;
        for (i = 0; haveSlots && i < numVariables; i++) {
            if (!frame->stringSlot[i])
                continue;
            const int bytes = (varyingSizes[i] < 0) ? -varyingSizes[i] : varyingSizes[i] * numVertices * 3;
            const char **slot = (const char **)locals[i];
            for (int n = bytes / (int)sizeof(char *); n > 0; n--)
                *slot++ = emptyString;
        }
    }

    // A parameter that is a declared global variable (GitHub #261) is that variable's storage: its slot is the global's buffer, for every backend.
    // The interpreter reads the global through its own accessor, so this changes nothing for it; a JIT module reads and writes the slot.
    for (cVariable = parameters; cVariable != NULL; cVariable = cVariable->next) {
        if (cVariable->storage == STORAGE_GLOBAL && cVariable->slot >= 0 && cVariable->slot < numVariables)
            locals[cVariable->slot] = (float *)varying[cVariable->entry];
    }

    // For each parameter, copy over the default value of the parameter
    for (cVariable = parameters; cVariable != NULL; cVariable = cVariable->next) {
        float *destf;
        const float *srcf;
        const char **dests;
        const char **srcs;

        // Find where we're writing
        if (cVariable->storage == STORAGE_GLOBAL) {
            destf = (float *)varying[cVariable->entry];
            dests = (const char **)varying[cVariable->entry];
        }
        else {
            assert(cVariable->entry < numVariables);
            destf = (float *)locals[cVariable->entry];
            dests = (const char **)locals[cVariable->entry];
        }

        // This is the repetition amount
        if ((cVariable->container == CONTAINER_UNIFORM) || (cVariable->container == CONTAINER_CONSTANT)) {

            // assert(cVariable->numFloats == -parent->varyingSizes[cVariable->entry]);

            if (cVariable->type == TYPE_STRING) {
                if ((srcs = (const char **)cVariable->defaultValue) != NULL) {
                    int i;
                    // A NULL entry is a default nothing computed (GitHub #192): keep the "" set above, never copy the NULL over it
                    for (i = cVariable->numFloats; i > 0; i--, dests++, srcs++)
                        if (*srcs != nullptr)
                            *dests = *srcs;
                }
            }
            else {
                if ((srcf = (const float *)cVariable->defaultValue) != NULL) {
                    int i;
                    for (i = cVariable->numFloats; i > 0; i--)
                        *destf++ = *srcf++;
                }
            }
        }
        else {

            // assert(cVariable->numFloats == parent->varyingSizes[cVariable->entry]);

            if (cVariable->type == TYPE_STRING) {
                if ((srcs = (const char **)cVariable->defaultValue) != NULL) {
                    int n;
                    const int c = cVariable->numFloats;

                    // FIXME: We may want to unroll these two loops
                    for (n = numVertices * 3; n > 0; n--) {
                        for (i = 0; i < c; i++, dests++)
                            if (srcs[i] != nullptr)
                                *dests = srcs[i];
                    }
                }
            }
            else {
                if ((srcf = (const float *)cVariable->defaultValue) != NULL) {
                    int n;
                    const int c = cVariable->numFloats;

                    // FIXME: We may want to unroll these two loops
                    for (n = numVertices * 3; n > 0; n--) {
                        for (i = 0; i < c; i++)
                            *destf++ = srcf[i];
                    }
                }
            }
        }
    }

    // jitInitEntry is called once at shader-bind time by the JIT backend's init (sloInit.cpp),
    // where context->getXform() correctly reflects the shader's
    // bind-time transform (e.g. light position in "shader" space).  The results
    // are written directly into each parameter's defaultValue and copied into
    // locals by the loop above, so nothing extra is needed here.

    return (float **)locals;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Method				:	refreshMovingDefaults
// Description			:	Give the defaults that read a moving coordinate system the value they have at each point's time (GitHub #285)
// Return Value			:	-
// Comments				:	The bind-time init computed the defaults at shutter open and prepare() copied them to every point. For an instance
//							that bind marked (a lookup in its init answered a second key) the init runs again, on this thread, into scratch for
//							each distinct shutter fraction and the point takes the result: a varying parameter at its own point's time, a
//							uniform one at the first point's (the rule of an all-uniform instruction, GitHub #278). A parameter a RIB
//							statement gave a value for and a string keep what prepare() put there. A point at fraction 0 already holds the
//							shutter-open default, so a batch with no other time (every point of a frame static for shading) costs nothing.
void CProgrammableShaderInstance::refreshMovingDefaults(float **locals, int numVertices, const float *fraction) {
    if (!movingDefaults || fraction == nullptr || numVertices <= 0)
        return;

    bool anyTime = false;
    for (int i = 0; i < numVertices && !anyTime; i++)
        anyTime = fraction[i] != 0.0f;
    if (!anyTime)
        return;

    const IShaderBackend *const backend = parent->backend;
    if (backend == nullptr)
        return;

    // One scratch buffer per parameter, as large as its default, seeded with the current default (the init leaves a parameter it does not
    // compute as it finds it)
    std::vector<CVariable *> list;
    std::vector<std::vector<unsigned long long>> buffers;
    std::vector<void *> storage;
    for (CVariable *p = parameters; p != nullptr; p = p->next) {
        const size_t bytes = (size_t)p->numFloats * (p->type == TYPE_STRING ? sizeof(char *) : sizeof(float));
        buffers.emplace_back((bytes + sizeof(unsigned long long) - 1) / sizeof(unsigned long long) + 1, 0ull);
        if (p->defaultValue != nullptr)
            memcpy(buffers.back().data(), p->defaultValue, bytes);
        storage.push_back(buffers.back().data());
        list.push_back(p);
    }

    float lastTime = -1.0f;
    for (int i = 0; i < numVertices; i++) {
        const float t = fraction[i];
        if (t == 0.0f)
            continue; // holds the shutter-open default already
        if (t != lastTime) {
            const SInitRerun rerun = {t, storage.data()};
            if (!backend->initialiseAt(*this, rerun))
                return;
            lastTime = t;
        }

        // A parameter's results at the time of point i
        for (size_t k = 0; k < list.size(); k++) {
            const CVariable *p = list[k];
            if (p->type == TYPE_STRING || p->storage != STORAGE_PARAMETER || p->numFloats <= 0)
                continue;
            if (std::find(setByStatement.begin(), setByStatement.end(), p) != setByStatement.end())
                continue;

            const bool uniform = (p->container == CONTAINER_UNIFORM) || (p->container == CONTAINER_CONSTANT);
            if (uniform) {
                if (i != 0)
                    continue; // one value, at the first point's time
                if (fraction[0] == 0.0f)
                    continue;
                memcpy(locals[p->entry], storage[k], (size_t)p->numFloats * sizeof(float));
            }
            else
                memcpy((float *)locals[p->entry] + (size_t)i * p->numFloats, storage[k], (size_t)p->numFloats * sizeof(float));
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	debugFunction
// Description			:	This function is used to debugging purposes
// Return Value			:	-
// Comments				:	You can trigger this function from the compiled shader
//							code by debug ("f=o")
void debugFunction(float *) {
    engineText(ENGINE_TEXT_DEBUG, "Debug\n", 6, stderr);
}
