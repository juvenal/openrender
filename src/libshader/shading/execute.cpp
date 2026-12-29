/**
 * Project: openRender
 *
 * File: execute.cpp
 *
 * Description:
 *   This file implements the functionality for execute.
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
//  File				:	execute.cpp
//  Classes				:	-
//  Description			:	This file implements the main shader execution
//
////////////////////////////////////////////////////////////////////////
#include <float.h>
#include <math.h>
#include <stddef.h>

#include "activeContext.h"
#include "arrayOps.h"
#include "bundles.h"
#include "common/colorSpace.h"
#include "common/global.h"
#include "common/diagnostics.h"
#include "dsoHandle.h"
#include "include/logging.hpp"
#include "irradianceCalls.h"
#include "common/memory.h"
#include "noise.h"
#include "ri_config.h"
#include "rslOps.h"
#include "rslo_code.h"
#include "shader.h"
#include "shaderBackend.h"
#include "shaderPayload.h"
#include "shaderRefs.h"
#include "shaderPl.h"
#include "shading.h"
#include "diffuseTerm.h"
#include "specularTerm.h"
#include "attributes.h"
#include "textureCalls.h"
#include "texture3d.h"

// This function is defined in shader.cpp for debugging purposes
void debugFunction(float *);

// Lighting helpers
#define saveLighting(__L, __distant, __cone)                                                                                                                          \
    if (numActive != 0) {                                                                                                                                         \
        CShadedLight *cLight = NULL;                                                                                                                              \
        const int numGlobals = rslPayloadOf(*cInstance->parent)->numGlobals;                                                                                               \
        if (*freeLights != NULL) {                                                                                                                                \
            cLight = *freeLights;                                                                                                                                 \
            *freeLights = (*freeLights)->next;                                                                                                                    \
            float **savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);                                                              \
            savedState[0] = cLight->savedState[0];                                                                                                                \
            savedState[1] = cLight->savedState[1];                                                                                                                \
            cLight->savedState = savedState;                                                                                                                      \
        }                                                                                                                                                         \
        else {                                                                                                                                                    \
            cLight = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);                                                                                  \
            cLight->lightTags = (int *)ralloc(sizeof(int) * numVertices, threadMemory);                                                                           \
            cLight->savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);                                                              \
            cLight->savedState[0] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);                                                               \
            cLight->savedState[1] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);                                                               \
            cLight->savedOl = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory); /* spec 059: a recycled entry keeps it */                           \
            cLight->instance = cInstance;                                                                                                                         \
        }                                                                                                                                                         \
        cLight->next = *lights;                                                                                                                                   \
        *lights = cLight;                                                                                                                                         \
        cLight->distant = (__distant); /* spec 060: true at the end of solar; a recycled entry is written too */                                                  \
        cLight->cone = (__cone);       /* spec 041: true at the end of a cone solar; a recycled entry is written too */                                           \
        memcpy(cLight->lightTags, tagStart, sizeof(int) * numVertices);                                                                                           \
        memcpy(cLight->savedState[1], varying[VARIABLE_CL], 3 * sizeof(float) * numVertices);                                                                     \
        memcpy(cLight->savedOl, varying[VARIABLE_OL], 3 * sizeof(float) * numVertices); /* spec 059, FR-008: the light's Ol, with L and Cl */                      \
        __L = cLight->savedState[0];                                                                                                                              \
        /*save extra variables if needed*/                                                                                                                        \
        if (numGlobals != 0) {                                                                                                                                    \
            int globNum = 0;                                                                                                                                      \
            CVariable *cVariable;                                                                                                                                 \
            for (cVariable = cInstance->parameters; cVariable != NULL; cVariable = cVariable->next) {                                                             \
                const size_t itemSize = (cVariable->type == TYPE_STRING) ? sizeof(char *) : sizeof(float); /* a string is a char *, not a float (GitHub #176) */  \
                if (cVariable->storage == STORAGE_GLOBAL) {                                                                                                       \
                    /* globals come from the global varyings */                                                                                                   \
                    if ((cVariable->container == CONTAINER_UNIFORM) || (cVariable->container == CONTAINER_CONSTANT)) {                                            \
                        cLight->savedState[2 + globNum] = (float *)ralloc(itemSize * cVariable->numFloats, threadMemory);                                    \
                        memcpy(cLight->savedState[2 + globNum], varying[cVariable->entry], itemSize * cVariable->numFloats);                                 \
                    }                                                                                                                                             \
                    else {                                                                                                                                        \
                        cLight->savedState[2 + globNum] = (float *)ralloc(itemSize * cVariable->numFloats * numVertices, threadMemory);                      \
                        memcpy(cLight->savedState[2 + globNum], varying[cVariable->entry], itemSize * cVariable->numFloats * numVertices);                   \
                    }                                                                                                                                             \
                    globNum++;                                                                                                                                    \
                }                                                                                                                                                 \
                else if (cVariable->storage == STORAGE_MUTABLEPARAMETER) {                                                                                        \
                    /* mutable parameters come from the shader varyings */                                                                                        \
                    if ((cVariable->container == CONTAINER_UNIFORM) || (cVariable->container == CONTAINER_CONSTANT)) {                                            \
                        cLight->savedState[2 + globNum] = (float *)ralloc(itemSize * cVariable->numFloats, threadMemory);                                    \
                        memcpy(cLight->savedState[2 + globNum], stuff[SL_VARYING_OPERAND][cVariable->entry], itemSize * cVariable->numFloats);               \
                    }                                                                                                                                             \
                    else {                                                                                                                                        \
                        cLight->savedState[2 + globNum] = (float *)ralloc(itemSize * cVariable->numFloats * numVertices, threadMemory);                      \
                        memcpy(cLight->savedState[2 + globNum], stuff[SL_VARYING_OPERAND][cVariable->entry], itemSize * cVariable->numFloats * numVertices); \
                    }                                                                                                                                             \
                    globNum++;                                                                                                                                    \
                }                                                                                                                                                 \
            }                                                                                                                                                     \
        }                                                                                                                                                         \
    }

#define clearLighting()                              \
    {                                                \
        currentShadingState->lightsExecuted = FALSE; \
        *freeLights = *lights;                       \
        *lights = NULL;                              \
    }

#define enterLightingConditional()                                   \
    {                                                                \
        const int *lightTags = (*currentLight)->lightTags;           \
        tags = tagStart;                                             \
        for (int i = numVertices; i > 0; --i, ++tags, ++lightTags) { \
            const int tmpTag = (*tags == 0);                         \
            *tags += *lightTags;                                     \
            if (tmpTag && *tags) {                                   \
                --numActive;                                         \
                ++numPassive;                                        \
            }                                                        \
        }                                                            \
        tags = tagStart;                                             \
    }

#define exitLightingConditional()                                    \
    {                                                                \
        const int *lightTags = (*currentLight)->lightTags;           \
        tags = tagStart;                                             \
        for (int i = numVertices; i > 0; --i, ++tags, ++lightTags) { \
            const int tmpTag = *tags;                                \
            *tags -= *lightTags;                                     \
            if (tmpTag && (*tags == 0)) {                            \
                ++numActive;                                         \
                --numPassive;                                        \
            }                                                        \
        }                                                            \
        tags = tagStart;                                             \
    }

#define enterFastLightingConditional()                     \
    {                                                      \
        const int *lightTags = (*currentLight)->lightTags; \
        tags = tagStart;                                   \
        for (int i = numVertices; i > 0; --i) {            \
            (*tags++) += (*lightTags++);                   \
        }                                                  \
        tags = tagStart;                                   \
    }

#define exitFastLightingConditional()                      \
    {                                                      \
        const int *lightTags = (*currentLight)->lightTags; \
        tags = tagStart;                                   \
        for (int i = numVertices; i > 0; --i) {            \
            (*tags++) -= (*lightTags++);                   \
        }                                                  \
        tags = tagStart;                                   \
    }

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	execute
// Description			:	Execute a shader instance: the dispatcher (spec 033, FR-010)
// Return Value			:	-
// Comments				:	The instance's description names the backend that runs it: the interpreter's interpret() below, the JIT's
//							entry (sloBackend.cpp), or a backend a test registered. Every caller passes the instance it has.
void CShadingContext::execute(CShaderInstance *cInstance, float **locals) {
    cInstance->shaderDescription()->backend->execute(*this, *cInstance, locals);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	interpret
// Description			:	Run the bytecode of a shader instance (the interpreter's execute)
// Return Value			:	-
// Comments				:	Called by the interpreter backend; no JIT code lives here
void CShadingContext::interpret(CProgrammableShaderInstance *cInstance, float **locals) {
    // At this point, the shader sends us the arrays for parameters/constants/variables/uniforms for the shader

#define scripterror(mes)                                                                         \
    {                                                                                            \
        rendererSetOffendingObject(objectHandle());                                              \
        error(CODE_SCRIPT, "\"%s\", in shader \"%s\" (nullified)\n", mes, cInstance->getName()); \
        rsloPayloadOf(*cInstance->parent)->codeEntryPoint = -1;                                  \
        rsloPayloadOf(*cInstance->parent)->initEntryPoint = -1;                                  \
        goto execEnd;                                                                            \
    }
//	Allocate temporary memory for the string and save it
#define savestring(r, n)                                      \
    {                                                         \
        const int strLen = (int)strlen(n) + 1;                \
        const int strSize = (strLen & ~3) + 4;                \
        char *strmem = (char *)ralloc(strSize, threadMemory); \
        strcpy(strmem, n);                                    \
        r = strmem;                                           \
    }

//	Begin a conditional block execution
#define beginConditional()                \
    if (conditionals == NULL) {           \
        conditionals = new CConditional;  \
        conditionals->next = NULL;        \
        conditionals->prev = NULL;        \
    }                                     \
                                          \
    conditionals->prev = lastConditional; \
    lastConditional = conditionals;       \
    conditionals = lastConditional->next; \
    lastConditional->forHook = NULL;      \
    lastConditional->forBase = NULL;

//	End a conditional block execution
#define endConditional()                  \
    lastConditional->next = conditionals; \
    conditionals = lastConditional;       \
    lastConditional = lastConditional->prev;

//	Retrieve a pointer to an operand and obtain it's size
#define operand(i, n, t)                            \
    {                                               \
        const TArgument *ref = code->arguments + i; \
        n = (t)stuff[ref->accessor][ref->index];    \
    }

//	Retrieve an operand's size
#define operandSize(i, n, s, t)                     \
    {                                               \
        const TArgument *ref = code->arguments + i; \
        n = (t)stuff[ref->accessor][ref->index];    \
        s = ref->numItems;                          \
    }

#define operandNumItems(i) code->arguments[i].numItems

#define operandBytesPerItem(i) code->arguments[i].bytesPerItem

#define operandVaryingStep(i) code->arguments[i].varyingStep

// Use this macro to start processing a parameter list
#define plBegin(__class, __start) /* Create a hash key using shader and instruction */                                                     \
    const uintptr_t hashKey = ((uintptr_t)cInstance + (uintptr_t)code / sizeof(TCode)) & (PL_HASH_SIZE - 1);                               \
    __class *lookup = NULL;                                                                                                                \
    CPLLookup *prev = NULL;                                                                                                                \
    CPLLookup *current;                                                                                                                    \
    for (current = plHash[hashKey]; current != NULL; prev = current, current = current->next) {                                            \
        /* Is this a hit ?*/                                                                                                               \
        if ((current->instance == cInstance) && (current->code == code)) {                                                                 \
            lookup = (__class *)current;                                                                                                   \
            /* Move the hit to the beginning of the list */                                                                                \
            if (prev != NULL) {                                                                                                            \
                prev->next = current->next;                                                                                                \
                current->next = plHash[hashKey];                                                                                           \
                plHash[hashKey] = current;                                                                                                 \
            }                                                                                                                              \
            break;                                                                                                                         \
        }                                                                                                                                  \
    }                                                                                                                                      \
                                                                                                                                           \
    /* Look at the hash to see if we've computed this before	*/                                                                            \
    if (lookup == NULL) {                                                                                                                  \
                                                                                                                                           \
        /* Get the number of arguments we have */                                                                                          \
        const int num = code->numArguments;                                                                                                \
                                                                                                                                           \
        /* Allocate temporary memory */                                                                                                    \
        CPLLookup::TParamBinding *uniforms = (CPLLookup::TParamBinding *)ralloc(num * 2 * sizeof(CPLLookup::TParamBinding), threadMemory); \
        CPLLookup::TParamBinding *varyings = uniforms + num;                                                                               \
                                                                                                                                           \
        /* Create a new lookup	*/                                                                                                          \
        lookup = new __class;                                                                                                              \
        lookup->instance = cInstance;                                                                                                      \
        lookup->code = code;                                                                                                               \
        lookup->uniforms = uniforms;                                                                                                       \
        lookup->varyings = varyings;                                                                                                       \
        lookup->next = plHash[hashKey];                                                                                                    \
        plHash[hashKey] = lookup;                                                                                                          \
                                                                                                                                           \
        /* Decode the PL */                                                                                                                \
        for (int i = __start; i < num; ++i) {                                                                                              \
            /* Get the parameter name */                                                                                                   \
            const char **param;                                                                                                            \
            operand(i, param, const char **);                                                                                              \
            /* Get the parameter info */                                                                                                   \
            ++i;                                                                                                                           \
            const int uniform = operandVaryingStep(i) == 0;                                                                                \
            const int step = operandBytesPerItem(i) * operandNumItems(i);                                                                  \
            /* Decode the data only for uniform parameters */                                                                              \
            void *data = NULL;                                                                                                             \
            if (uniform) {                                                                                                                 \
                operand(i, data, void *);                                                                                                  \
            }                                                                                                                              \
                                                                                                                                           \
            /* Ask the lookup to find the variable */                                                                                      \
            lookup->bind(*param, i, step, data, cInstance);                                                                                \
        }                                                                                                                                  \
                                                                                                                                           \
        /* Allocate the final memory for the bound variables */                                                                            \
        lookup->uniforms = new CPLLookup::TParamBinding[lookup->numUniforms + lookup->numVaryings];                                        \
        lookup->varyings = lookup->uniforms + lookup->numUniforms;                                                                         \
        /* Copy the saved data over to the final resting place */                                                                          \
        memcpy(lookup->uniforms, uniforms, lookup->numUniforms * sizeof(CPLLookup::TParamBinding));                                        \
        memcpy(lookup->varyings, varyings, lookup->numVaryings * sizeof(CPLLookup::TParamBinding));                                        \
    }                                                                                                                                      \
                                                                                                                                           \
    /* Get a local copy of the scratch */                                                                                                  \
    CShadingScratch *scratch = &(currentShadingState->scratch);                                                                            \
                                                                                                                                           \
    /* Overwrite some of the initial values from the attributes */                                                                         \
    /* With no object (FR-027) the lookups take the attribute defaults: a null attribute set is valid for init() */                      \
    const CAttributes *cAttributes = objectAttributes();                                                                                   \
    lookup->init(scratch, cAttributes);                                                                                                    \
                                                                                                                                           \
    /* Init the varyings	*/                                                                                                                \
    char **PL_VARIABLES = (char **)ralloc(lookup->numVaryings * sizeof(char *), threadMemory);                                             \
    const CPLLookup::TParamBinding *cBinding = lookup->varyings;                                                                           \
    for (int var = 0; var < lookup->numVaryings; ++var, ++cBinding) {                                                                      \
        operand(cBinding->opIndex, PL_VARIABLES[var], char *);                                                                             \
    }                                                                                                                                      \
                                                                                                                                           \
    /* Init the uniforms	*/                                                                                                                \
    cBinding = lookup->uniforms;                                                                                                           \
    for (int var = 0; var < lookup->numUniforms; ++var, ++cBinding) {                                                                      \
        char *tmp;                                                                                                                         \
        operand(cBinding->opIndex, tmp, char *);                                                                                           \
        memcpy((char *)scratch + cBinding->dest, tmp, cBinding->step);                                                                     \
    }                                                                                                                                      \
                                                                                                                                           \
    /* let the lookup do any massaging needed */                                                                                           \
    lookup->postBind(scratch);

// Use this macro to get the scratch variables updated
#define plReady()                                                                    \
    cBinding = lookup->varyings;                                                     \
    for (int var = 0; var < lookup->numVaryings; ++var, ++cBinding) {                \
        memcpy((char *)scratch + cBinding->dest, PL_VARIABLES[var], cBinding->step); \
    }

// Use this variable to step over the variables defined in the parameter list
#define plStep()                                          \
    for (int var = 0; var < lookup->numVaryings; ++var) { \
        PL_VARIABLES[var] += lookup->varyings[var].step;  \
    }

// Use this macro to restore the scratch variables that have been overwritten
#define plEnd()

//	Retrieve an integer operand (label references are integer)
#define argument(i) code->arguments[i].index

//	Retrieve the number of arguments
#define argumentcount(n) n = code->numArguments

//	Control transfer
#define jmp(n)                              \
    {                                       \
        code = payload->codeArea + n;       \
        goto execStart;                     \
    }

//	Expand the results from primary shading points to all
#define expandVector(__res)                                                  \
    if (numVertices != currentShadingState->numRealVertices) {               \
        const float *src = __res - currentShadingState->numRealVertices * 3; \
        for (int i = currentShadingState->numRealVertices; i > 0; --i) {     \
            movvv(__res, src);                                               \
            __res += 3;                                                      \
            src += 3;                                                        \
            movvv(__res, src);                                               \
            __res += 3;                                                      \
            src += 3;                                                        \
        }                                                                    \
    }

//	Expand the results from primary shading points to all
#define expandFloat(__res)                                               \
    if (numVertices != currentShadingState->numRealVertices) {           \
        const float *src = __res - currentShadingState->numRealVertices; \
        for (int i = currentShadingState->numRealVertices; i > 0; --i) { \
            *__res++ = *src++;                                           \
            *__res++ = *src++;                                           \
        }                                                                \
    }

//	Run the ambient light source shaders for the lP
#define runAmbientLights()                                                                                                       \
    if (!currentShadingState->ambientLightsExecuted) {                                                                           \
        const CAttributes *currentAttributes = objectAttributes();                                                               \
        float *Clsave;                                                                                                           \
                                                                                                                                 \
        assert((numActive + numPassive) == numVertices);                                                                         \
        assert(numVertices == currentShadingState->numVertices);                                                                 \
        currentShadingState->numActive = numActive;                                                                              \
        currentShadingState->numPassive = numPassive;                                                                            \
        if (!lightingGateClosed()) /* GitHub #490: a closed gate leaves the ambient lights unrun for a later call that can run them */ \
            currentShadingState->ambientLightsExecuted = TRUE;                                                                   \
                                                                                                                                 \
        if (*alights == NULL) {                                                                                                  \
            *alights = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);                                               \
            (*alights)->savedState = (float **)ralloc(2 * sizeof(CShadedLight), threadMemory);                                   \
            (*alights)->savedState[1] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);                          \
            (*alights)->savedState[0] = NULL; /* ambient lights do not use tags or save L */                                     \
            (*alights)->savedOl = NULL;       /* nor Ol: never copied in (spec 059); ralloc does not zero */                        \
            (*alights)->distant = false;      /* never a currentLight (spec 060); ralloc does not zero */                            \
            (*alights)->cone = false;         /* spec 041: not a solar block */                                                      \
            (*alights)->lightTags = NULL;                                                                                        \
            (*alights)->instance = NULL;                                                                                         \
            (*alights)->next = NULL;                                                                                             \
                                                                                                                                 \
            Clsave = (*alights)->savedState[1];                                                                                  \
            for (int i = numVertices; i > 0; --i, Clsave += 3) {                                                                 \
                initv(Clsave, 0);                                                                                                \
            }                                                                                                                    \
        }                                                                                                                        \
                                                                                                                                 \
        if (inShadow == FALSE && !lightingGateClosed()) { /* spec 035: the shared ambient gate check */                          \
                                                                                                                                 \
            for (CActiveLight *cLight = (currentAttributes != nullptr ? currentAttributes->lightSources : nullptr); cLight != NULL; cLight = cLight->next) { /* no object: no light, GitHub #146 */ \
                CShaderInstance *light = lightInstanceOf(*cLight);                                                                             \
                if (!(light->flags & SHADERFLAGS_NONAMBIENT)) {                                                                  \
                    memBegin(shaderStateMemory);                                                                                 \
                    currentShadingState->currentLightInstance = light;                                                           \
                    currentShadingState->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, varying, numVertices); \
                    light->refreshMovingDefaults(currentShadingState->locals[ACCESSOR_LIGHTSOURCE], numVertices, currentShadingState->shutterFraction); /* GitHub #294 */ \
                    clearLightGlobals(varying, numVertices); /* spec 059: L = 0, Cl = 0, Ol = 1 before an ambient light, as the JIT's runners */ \
                    light->illuminate(this, currentShadingState->locals[ACCESSOR_LIGHTSOURCE]);                                  \
                    memEnd(shaderStateMemory);                                                                                   \
                }                                                                                                                \
            }                                                                                                                    \
        }                                                                                                                        \
        assert(currentShadingState->numActive == numActive);                                                                     \
        assert(currentShadingState->numPassive == numPassive);                                                                   \
                                                                                                                                 \
        currentShadingState->currentShaderInstance = cInstance;                                                                  \
    }

//	Run the light source shaders for the lP — delegates to the converged
//	CShadingContext::iterateLights (shading.cpp), shared with the JIT's
//	call*/prepare*/setupIlluminance/jitIlluminanceBegin call sites. See
//	specs/012-jit-parity-followups contracts/light-iteration.md.
#define runLightsTemplate(lP, lN, lT, lightCategoryPre) \
    lightCategoryPre;                                   \
    iterateLights(lP, lN, lT, numVertices, tagStart, numActive, numPassive, saveCat, inShadow, varying, cInstance)

// The sign of saveCat carries the invert-match flag through to
// CShadingContext::iterateLights (shading.cpp), which re-derives
// invertCatMatch itself via `saveCat < 0` — no local copy needed here.
#define CATEGORYLIGHT_PRE(lC)                                   \
    int runCat = 0, saveCat = 0;                                \
    if (*(*lC) != '\0') {                                       \
        if (*(*lC) == '-') {                                    \
            saveCat = -(runCat = rendererGetGlobalID(*lC + 1)); \
        }                                                       \
        else {                                                  \
            saveCat = runCat = rendererGetGlobalID(*lC);        \
        }                                                       \
    }

#define runCategoryLights(lP, lN, lT, lC) runLightsTemplate(lP, lN, lT, CATEGORYLIGHT_PRE(lC))

#define NORMALLIGHT_PRE int saveCat = 0;

#define runLights(lP, lN, lT) runLightsTemplate(lP, lN, lT, NORMALLIGHT_PRE)

// The misc macros
#define DEFLINKOPCODE(name, text, nargs) case OPCODE_##name:
#define DEFLINKFUNC(name, text, prototype, par) case FUNCTION_##name:

// Break the shader execution
#define BREAK goto execEnd;

    // Uninitialized local variables
    // Aliases currentShadingState->currentGather (persisted across separate JIT
    // op_gather_begin/op_gather_else/op_gather_end calls) so the interpreter and
    // JIT share the same gather cursor, mirroring the currentLight precedent below.
    CGatherBundle *&lastGather = currentShadingState->currentGather;

    // This is the current shader we're executing
    CShader *currentShader = cInstance->parent;
    CRsloPayload *payload = rsloPayloadOf(*currentShader);

    assert((currentShadingState->numActive + currentShadingState->numPassive) == currentShadingState->numVertices);

    currentShadingState->currentShaderInstance = cInstance;
    const TCode *code = payload->codeArea + payload->codeEntryPoint;
    int *tagStart = currentShadingState->tags;

    // Save this stuff for fast access
    int numVertices = currentShadingState->numVertices;
    float **varying = currentShadingState->varying;
    CShadedLight **lights = &currentShadingState->lights;
    CShadedLight **alights = &currentShadingState->alights;
    CShadedLight **currentLight = &currentShadingState->currentLight;
    CShadedLight **freeLights = &currentShadingState->freeLights;

    // Set the access arrays
    void **stuff[3];
    stuff[SL_IMMEDIATE_OPERAND] = payload->constantEntries; // Immediate operands
    stuff[SL_GLOBAL_OPERAND] = (void **)varying;            // Global variables
    stuff[SL_VARYING_OPERAND] = (void **)locals;            // Local variables

    int numActive = currentShadingState->numActive;
    int numPassive = currentShadingState->numPassive;
    CConditional *lastConditional = NULL; // The last conditional block

// GitHub #437: a loop whose body holds a `continue` is armed (FORBEGIN3EXPR_PRE): the lanes are normalised from the loop's own record when the
// code reaches the loop's continue label, before the update expression
#define OR_CONT_HOOK 1
    const void *contHook = NULL; // the continue label of the innermost armed loop, NULL when none

    // Execute
execStart:
    const TRSLObjectCode opcode = (TRSLObjectCode)code->opcode; // Get the opcode
    int *tags = tagStart;                                       // Set the tags to the start

    if (code == contHook) {
        // every lane's tag at the continue label: a lane that is running is active (this wakes the lanes that took the continue and the lanes an
        // `if` the jump skipped had switched off); a lane that left the loop or was not in it keeps the tag the record says
        const int *base = lastConditional->forBase;
        const int ec = lastConditional->forExecCount;
        numActive = 0;
        numPassive = 0;
        for (int i = 0; i < numVertices; ++i) {
            if (base[i] < 0) {
                tagStart[i] = 0;
                ++numActive;
            }
            else {
                tagStart[i] = base[i] + ec;
                ++numPassive;
            }
        }
    }

// GitHub #439: inside a loop or a light block an instruction classified uniform runs once, and only while a lane is running it, as the JIT's collapseArgs
// does inside a conditional (n = 1 only when numActive != 0). A `break` or `continue` can switch off the last lane of an `if` body while other lanes wait
// at its endif; the code cannot jump past the rest of the body then, and the uniform statements left in it must not run. Outside every conditional
// block (lastConditional is NULL) it runs as it always did, as under the JIT at depth 0. The PRE and POST parts (control flow, operands) always run.
#define DEFOPCODE(name, text, nargs, expr_pre, expr, expr_update, expr_post, params)            \
    case OPCODE_##name:                                                                         \
    {                                                                                           \
        expr_pre;                                                                               \
        if (code->uniform) {                                                                    \
            if (numActive != 0 || lastConditional == NULL) { expr; }                            \
        }                                                                                       \
        else if (numPassive != 0) {                                                             \
            for (int currentVertex = numVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                               \
                    expr;                                                                       \
                }                                                                               \
                expr_update;                                                                    \
            }                                                                                   \
        }                                                                                       \
        else {                                                                                  \
            for (int currentVertex = numVertices; currentVertex > 0; --currentVertex) {         \
                expr;                                                                           \
                expr_update;                                                                    \
            }                                                                                   \
        }                                                                                       \
        expr_post;                                                                              \
        code++;                                                                                 \
        goto execStart;                                                                         \
    }

#define DEFSHORTOPCODE(name, text, nargs, expr_pre, expr, expr_update, expr_post, params)                                \
    case OPCODE_##name:                                                                                                  \
    {                                                                                                                    \
        expr_pre;                                                                                                        \
        if (code->uniform) {                                                                                             \
            if (numActive != 0 || lastConditional == NULL) { expr; }                                                     \
        }                                                                                                                \
        else if (numPassive != 0) {                                                                                      \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                                                        \
                    expr;                                                                                                \
                }                                                                                                        \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        else {                                                                                                           \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex) {         \
                expr;                                                                                                    \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        expr_post;                                                                                                       \
        code++;                                                                                                          \
        goto execStart;                                                                                                  \
    }

#define DEFFUNC(name, text, prototype, expr_pre, expr, expr_update, expr_post, par)             \
    case FUNCTION_##name:                                                                       \
    {                                                                                           \
        expr_pre;                                                                               \
        if (code->uniform) {                                                                    \
            if (numActive != 0 || lastConditional == NULL) { expr; }                            \
        }                                                                                       \
        else if (numPassive != 0) {                                                             \
            for (int currentVertex = numVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                               \
                    expr;                                                                       \
                }                                                                               \
                expr_update;                                                                    \
            }                                                                                   \
        }                                                                                       \
        else {                                                                                  \
            for (int currentVertex = numVertices; currentVertex > 0; --currentVertex) {         \
                expr;                                                                           \
                expr_update;                                                                    \
            }                                                                                   \
        }                                                                                       \
        expr_post;                                                                              \
        code++;                                                                                 \
        goto execStart;                                                                         \
    }

// DEFPRINTFUNC: like DEFFUNC, but the "if (code->uniform) { expr; }" fast
// path loops numRealVertices times instead of firing once (GitHub #13).
// printf() is a side-effecting statement, not a value computation -- a
// uniform classification (every OPERAND statically uniform) must not
// collapse it to firing once, since RISpec still requires one print per
// shading point regardless of argument uniformity.
//
// The uniform branch deliberately does NOT call expr_update between
// iterations, unlike the non-uniform branches below. A uniform operand's
// storage is a single value, not a per-vertex array -- PRINTF_UPDATE's
// pointer-advance arithmetic (opf[i] += opSteps[i], etc.) is only valid
// for a real per-vertex buffer. Calling it on a uniform operand walks off
// the end of that single value into whatever memory happens to follow it
// (confirmed via a crash reading a neighboring literal's bit pattern as a
// pointer, one iteration after a correct first print). Not advancing is
// safe AND correct: PRINTFEXPR's own internal `vertexN < numRealVertices`
// gate never sees vertexN move past 0, so it re-reads and re-prints the
// same unchanged uniform value on every iteration -- exactly the RISpec-
// correct behavior (the same value, once per shading point).
//
// Known limitation (not fixed here, scoped like GitHub #8's family): a
// printf() instruction that is itself statically uniform but sits inside
// a varying-conditioned `if` block takes this branch unconditionally --
// it does not consult `tags`, so it fires for every real vertex
// regardless of which ones the surrounding branch masked off. Fixing that
// would require tracking vertex position without relying on expr_update,
// which is a bigger change than this issue's scope.
//
// Non-uniform branches unchanged from DEFFUNC except the loop bound
// (currentShadingState->numRealVertices, like DEFSHORTFUNC, excluding
// raytrace-tier derivative ghost vertices, rather than numVertices).
// Printf-only: DEFFUNC's own fast path stays correct and intentional for
// every other, value-computing user of that macro.
#define DEFPRINTFUNC(name, text, prototype, expr_pre, expr, expr_update, expr_post, par)                                 \
    case FUNCTION_##name:                                                                                                \
    {                                                                                                                    \
        expr_pre;                                                                                                        \
        if (code->uniform) {                                                                                            \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex) {        \
                expr;                                                                                                    \
            }                                                                                                            \
        }                                                                                                                \
        else if (numPassive != 0) {                                                                                      \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                                                        \
                    expr;                                                                                                \
                }                                                                                                        \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        else {                                                                                                           \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex) {         \
                expr;                                                                                                    \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        expr_post;                                                                                                       \
        code++;                                                                                                          \
        goto execStart;                                                                                                  \
    }

#define DEFLIGHTFUNC(name, text, prototype, expr_pre, expr, expr_update, expr_post, par)        \
    case FUNCTION_##name:                                                                       \
    {                                                                                           \
        if (code->uniform) {                                                                    \
            scripterror("Invalid uniform lighting call");                                       \
        }                                                                                       \
        else {                                                                                  \
            expr_pre;                                                                           \
            for (int currentVertex = numVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                               \
                    expr;                                                                       \
                }                                                                               \
                expr_update;                                                                    \
            }                                                                                   \
            expr_post;                                                                          \
        }                                                                                       \
        code++;                                                                                 \
        goto execStart;                                                                         \
    }

#define DEFSHORTFUNC(name, text, prototype, expr_pre, expr, expr_update, expr_post, par)                                 \
    case FUNCTION_##name:                                                                                                \
    {                                                                                                                    \
        expr_pre;                                                                                                        \
        if (code->uniform) {                                                                                             \
            if (numActive != 0 || lastConditional == NULL) { expr; }                                                     \
        }                                                                                                                \
        else if (numPassive != 0) {                                                                                      \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex, ++tags) { \
                if (*tags == 0) {                                                                                        \
                    expr;                                                                                                \
                }                                                                                                        \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        else {                                                                                                           \
            for (int currentVertex = currentShadingState->numRealVertices; currentVertex > 0; --currentVertex) {         \
                expr;                                                                                                    \
                expr_update;                                                                                             \
            }                                                                                                            \
        }                                                                                                                \
        expr_post;                                                                                                       \
        code++;                                                                                                          \
        goto execStart;                                                                                                  \
    }

    switch (opcode) {

#include "scriptOpcodes.h"

#include "scriptFunctions.h"

        default:
            error(CODE_BUG, "Opcode conflict in shader \"%s\"", cInstance->getName());
            goto execEnd;
    }

    // Resume executing instructions
    code++;
    goto execStart;

#undef DEFOPCODE
#undef DEFSHORTOPCODE
#undef DEFFUNC
#undef DEFPRINTFUNC
#undef DEFLIGHTFUNC
#undef DEFSHORTFUNC

execEnd:

    // Make sure we save the ambient contribution if there has been no illuminate/solar executed
    if (currentShader->type == SL_LIGHTSOURCE) {
        if (!(currentShader->usedParameters & PARAMETER_NONAMBIENT) && *alights != nullptr) {
            const float *Cl = varying[VARIABLE_CL];
            float *Clsave;

            // Save the ambient junk
            Clsave = (*alights)->savedState[1];
            tags = tagStart;
            for (int i = numVertices; i > 0; --i, Cl += 3, Clsave += 3, ++tags) {
                if (*tags == 0) {
                    addvv(Clsave, Cl);
                }
            }
        }
    }

// Undefine junk
#undef savestring
#undef allocbuffer
#undef freebuffer
#undef OR_CONT_HOOK
#undef beginConditional
#undef endConditional
#undef operand
#undef parameterlist
#undef argument
#undef argumentcount
#undef jmp
#undef runAmbientLights
#undef runLightsTemplate
#undef CATEGORYLIGHT_PRE
#undef runCategoryLights
#undef NORMALLIGHT_PRE
#undef runLights
#undef firstLight
#undef nextLight
#undef allLights
#undef currentLight
#undef saveLight
#undef uniformGlobal
#undef varyingGlobal
#undef DEFOPCODE
#undef DEFFUNC
#undef DEFLINKOPCODE
#undef DEFLINKFUNC
#undef BREAK
}
