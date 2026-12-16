/**
 * Project: openRender
 *
 * File: attributes.cpp
 *
 * Description:
 *   This file implements the functionality for attributes.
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
//  File				:	attributes.cpp
//  Classes				:	CAttributes
//  Description			:	Implementation
//
////////////////////////////////////////////////////////////////////////
#include <math.h>
#include <string.h>

#include "common/atomic.h"
#include "attributes.h"
#include "common/diagnostics.h"
#include "common/riVocabulary.h"
#include "ri_config.h"
#include "shaderParameterHooks.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Function				:	copyLightList
// Description			:	Copy an active-light list, entry for entry, in the source's order
// Return Value			:	The new list (NULL if the source is empty)
// Comments				:	The entries are non-owning, so the lights themselves are shared. The list
//							is built with a tail pointer: O(n), and it is never reversed (spec 025,
//							FR-025). An attribute push, a copy-on-write clone and a shading restore
//							all copy through here, so every block lists its lights in RIB order.
static CActiveLight *copyLightList(const CActiveLight *source) {
    CActiveLight *head = NULL;
    CActiveLight **tail = &head;

    for (const CActiveLight *cLight = source; cLight != NULL; cLight = cLight->next) {
        CActiveLight *nLight = new CActiveLight;
        nLight->light = cLight->light;
        nLight->next = NULL;
        *tail = nLight;
        tail = &nLight->next;
    }

    return head;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	CAttributes
// Description			:	The constructor, the default values for
//							attributes are given here
// Return Value			:	-
// Comments				:
CAttributes::CAttributes() {
    next = NULL;

    atomicIncrement(stats.numAttributes);

    usedParameters = 0;
    timeGlobals = 0;

    initv(surfaceColor, 1, 1, 1);
    initv(surfaceOpacity, 1, 1, 1);

    s[0] = 0.0;
    s[1] = 1.0;
    s[2] = 0.0;
    s[3] = 1.0;
    t[0] = 0.0;
    t[1] = 0.0;
    t[2] = 1.0;
    t[3] = 1.0;

    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);
    bexpand = 0.00001f; // Epsilon

    {
        int i, j;

        for (i = 0; i < 4; i++)
            for (j = 0; j < 4; j++) {
                uBasis[element(i, j)] = RiBezierBasis[i][j];
                vBasis[element(i, j)] = RiBezierBasis[i][j];
            }
    }

    uStep = 3;
    vStep = 3;

    flags = 0;
    flags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
    flags |= ATTRIBUTES_FLAGS_DOUBLE_SIDED;
    // Raytrace displaces by default, matching reyes (spec
    // 008-hider-parity-convergence, S2/T049); `Attribute "trace"
    // "displacements" [0]` remains the opt-out (rendererContext.cpp).
    flags |= ATTRIBUTES_FLAGS_DISPLACEMENTS;

    maxDisplacement = 0;
    maxDisplacementSpace = NULL;

    lightSources = NULL;

    areaLight = nullptr;
    areaLightSamples = 0;
    areaLightMode = EAreaLightMode::Unset;

    shadingRate = 1.0f;
    focusFactor = 0.0f;
    motionFactor = 0.0f;

    name = NULL;

    numUProbes = 4;
    numVProbes = 4;
    minSplits = 0;       // This should no longer be needed with convergent dicing
    rasterExpand = 0.5f; // This could be significantly lowered for many primitives
    bias = 0.01f;

    tessellationTolerance = 0; // Retired (spec 021, FR-023): accepted for compatibility, has no effect

    transmissionHitMode = 'p';
    diffuseHitMode = 'p';
    cameraHitMode = 's';
    specularHitMode = 's';

    emit = -1;
    relativeEmit = 1;

    shadingModel = SM_MATTE;

    shaderFormat = nullptr; // No per-object override; falls through to option/compile-time default
    closureMode = EClosureMode::Unset;
    surfaceFallback = SurfaceFallback::Unset;
    blobbyTolerance = -1;   // Unset: derive the cell size from the field extent (FR-025)

    globalMapName = NULL;
    causticMapName = NULL;
    irradianceHandle = strdup("");
    irradianceHandleMode = strdup("w");
    irradianceMaxError = 0.6f;
    irradianceMaxPixelDistance = 20.0f;
    photonEstimator = 100;
    photonIor[0] = 1.5;
    photonIor[1] = 1.5;
    maxDiffuseDepth = 1;
    maxSpecularDepth = 2;

    shootStep = 1000; // Shoot 1000 rays at a time

    lodRange[0] = -C_INFINITY;
    lodRange[1] = -C_INFINITY;
    lodRange[2] = C_INFINITY;
    lodRange[3] = C_INFINITY;
    lodSize = 0;
    lodImportance = 1;

    numPendingTrimLoops = 0;
    pendingTrimLoops = NULL;
    trimSense = TS_INSIDE;

    checkParameters();
}

///////////////////////////////////////////////////////////////////////
// Function				:	copyTrimLoop
// Description			:	Deep-copies a single CTrimLoop (all of its
//							heap-owned per-curve arrays) from src into dst
// Return Value			:	-
// Comments				:	-
static void copyTrimLoop(CTrimLoop &dst, const CTrimLoop &src) {
    int curveCount = src.curveCount;

    dst.curveCount = curveCount;
    dst.order = new int[curveCount];
    dst.min = new double[curveCount];
    dst.max = new double[curveCount];
    dst.n = new int[curveCount];
    memcpy(dst.order, src.order, sizeof(int) * curveCount);
    memcpy(dst.min, src.min, sizeof(double) * curveCount);
    memcpy(dst.max, src.max, sizeof(double) * curveCount);
    memcpy(dst.n, src.n, sizeof(int) * curveCount);

    int knotCount = 0, ptCount = 0;
    for (int c = 0; c < curveCount; c++) {
        knotCount += src.n[c] + src.order[c];
        ptCount += src.n[c];
    }

    dst.knot = new double[knotCount];
    dst.u = new double[ptCount];
    dst.v = new double[ptCount];
    dst.w = new double[ptCount];
    memcpy(dst.knot, src.knot, sizeof(double) * knotCount);
    memcpy(dst.u, src.u, sizeof(double) * ptCount);
    memcpy(dst.v, src.v, sizeof(double) * ptCount);
    memcpy(dst.w, src.w, sizeof(double) * ptCount);
}

///////////////////////////////////////////////////////////////////////
// Function				:	freeTrimLoops
// Description			:	Frees a heap-allocated array of CTrimLoop and all
//							of its nested per-curve heap arrays
// Return Value			:	-
// Comments				:	-
static void freeTrimLoops(CTrimLoop *loops, int numLoops) {
    for (int i = 0; i < numLoops; i++) {
        delete[] loops[i].order;
        delete[] loops[i].knot;
        delete[] loops[i].min;
        delete[] loops[i].max;
        delete[] loops[i].n;
        delete[] loops[i].u;
        delete[] loops[i].v;
        delete[] loops[i].w;
    }
    delete[] loops;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	CAttributes
// Description			:	This functions creates an exact replica of
//							another attribute set
// Return Value			:	-
// Comments				:
CAttributes::CAttributes(const CAttributes *a) {
    atomicIncrement(stats.numAttributes);

    this[0] = a[0];

    /**
     *   Note: The assignment here also invokes the assignment operator of userAttributes
     *         so there's no need for a separate copy for that
     */

    refCount = 0;

    if (globalMapName != NULL)
        globalMapName = strdup(a->globalMapName);
    if (causticMapName != NULL)
        causticMapName = strdup(a->causticMapName);

    irradianceHandle = (a->irradianceHandle == NULL ? NULL : strdup(a->irradianceHandle));
    irradianceHandleMode = (a->irradianceHandleMode == NULL ? NULL : strdup(a->irradianceHandleMode));

    if (a->maxDisplacementSpace != NULL)
        maxDisplacementSpace = strdup(a->maxDisplacementSpace);

    // Copy the light sources, in order
    lightSources = copyLightList(a->lightSources);

    name = (a->name != NULL ? strdup(a->name) : NULL);

    shaderFormat = (a->shaderFormat != NULL ? strdup(a->shaderFormat) : nullptr);
    blobbyTolerance = a->blobbyTolerance;

    if (numPendingTrimLoops > 0) {
        pendingTrimLoops = new CTrimLoop[numPendingTrimLoops];
        for (int i = 0; i < numPendingTrimLoops; i++)
            copyTrimLoop(pendingTrimLoops[i], a->pendingTrimLoops[i]);
    }

    if (a->next != NULL)
        next = new CAttributes(a->next);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	~CAttributes
// Description			:	Deallocate everything
// Return Value			:	-
// Comments				:
CAttributes::~CAttributes() {
    CActiveLight *cLight;

    atomicDecrement(stats.numAttributes);

    if (globalMapName != NULL)
        free(globalMapName);
    if (causticMapName != NULL)
        free(causticMapName);
    if (irradianceHandle != NULL)
        free(irradianceHandle);
    if (irradianceHandleMode != NULL)
        free(irradianceHandleMode);

    if (name != NULL)
        free(name);

    if (shaderFormat != NULL)
        free(shaderFormat);

    if (maxDisplacementSpace != NULL)
        free(maxDisplacementSpace);

    if (pendingTrimLoops != NULL)
        freeTrimLoops(pendingTrimLoops, numPendingTrimLoops);

    while ((cLight = lightSources) != NULL) {
        lightSources = cLight->next;
        delete cLight;
    }

    if (next != NULL)
        delete next;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	bindSurface, bindDisplacement, bindAtmosphere, bindInterior,
//							bindExterior, setDefaultSurface
// Description			:	Store a shader handle in a slot (releasing the old one) and
//							recompute the used parameters. Binding an empty handle empties the slot.
// Return Value			:	-
// Comments				:	The caller passes a handle that already owns its reference
//							(ShaderGroupRef::adopt of the freshly created instance), so a bind adds no count.
void CAttributes::bindSurface(ShaderGroupRef shader) {
    surfaceSlot = std::move(shader);
    lastMaterialBinding = EMaterialBinding::Surface; // even when the handle is empty (Surface "null")
    checkParameters();
}

void CAttributes::bindBxdf(ShaderGroupRef shader) {
    bxdfSlot = std::move(shader);
    lastMaterialBinding = EMaterialBinding::Bxdf; // even when the handle is empty
    checkParameters();
}

void CAttributes::bindDisplacement(ShaderGroupRef shader) {
    displacementSlot = std::move(shader);
    checkParameters();
}

void CAttributes::bindAtmosphere(ShaderGroupRef shader) {
    atmosphereSlot = std::move(shader);
    checkParameters();
}

void CAttributes::bindInterior(ShaderGroupRef shader) {
    interiorSlot = std::move(shader);
    checkParameters();
}

void CAttributes::bindExterior(ShaderGroupRef shader) {
    exteriorSlot = std::move(shader);
    checkParameters();
}

// RiWorldBegin only: the default surface bound when the scene gave none. The last-bound record is
// left as it was (FR-024), so output stays byte-identical to the classic behaviour.
void CAttributes::setDefaultSurface(ShaderGroupRef shader) {
    surfaceSlot = std::move(shader);
    checkParameters();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	addLight
// Description			:	Obvious !
// Return Value			:	-
// Comments				:
void CAttributes::addLight(CShaderGroupRefTarget *cLight) {
    CActiveLight *nLight, *pLight;

    // Make sure we're not duplicating the light source
    for (nLight = lightSources, pLight = NULL; nLight != NULL; nLight = nLight->next) {
        if (nLight->light == cLight)
            return;
        pLight = nLight;
    }

    // Make sure lighting order matches RIB order
    if (pLight == NULL) {
        nLight = lightSources = new CActiveLight;
    }
    else {
        nLight = pLight->next = new CActiveLight;
    }

    nLight->light = cLight;
    nLight->next = NULL;
    checkParameters();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	removeLight
// Description			:	This method must be used to remove a light
//							source from the active light source list
// Return Value			:	-
// Comments				:
void CAttributes::removeLight(CShaderGroupRefTarget *light) {
    CActiveLight *cLight, *pLight;

    for (pLight = NULL, cLight = lightSources; cLight != NULL; pLight = cLight, cLight = cLight->next) {
        if (cLight->light == light) {
            if (pLight == NULL)
                lightSources = cLight->next;
            else
                pLight->next = cLight->next;

            delete cLight;

            break;
        }
    }
    checkParameters();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	lightParameterCheck
// Description			:	Re-compute the set of required shader parameters (through the installed hook)
// Return Value			:	-
// Comments				:
void CAttributes::checkParameters() {
    const SShaderParameterHooks *hooks = shaderParameterHooks();

    usedParameters = hooks != NULL ? hooks->usedParameters(*this) : 0;
    timeGlobals = hooks != NULL && hooks->timeGlobals != NULL ? hooks->timeGlobals(*this) : 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	findParameter
// Description			:	Find a particular parameter
// Return Value			:	-
// Comments				:
CVariable *CAttributes::findParameter(const char *name) {
    const SShaderParameterHooks *hooks = shaderParameterHooks();

    return hooks != NULL ? hooks->findParameter(*this, name) : NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	restore
// Description			:	Restore some portion of the shading state from another attribute block
// Return Value			:	-
// Comments				:
void CAttributes::restore(const CAttributes *other, int shading, int geometrymodification, int geometrydefinition, int /*hiding*/) {
    if (shading) {
        surfaceSlot = other->surfaceSlot;
        displacementSlot = other->displacementSlot;
        atmosphereSlot = other->atmosphereSlot;
        interiorSlot = other->interiorSlot;
        exteriorSlot = other->exteriorSlot;
        bxdfSlot = other->bxdfSlot;
        lastMaterialBinding = other->lastMaterialBinding;
        patterns = other->patterns;

        movvv(surfaceColor, other->surfaceColor);
        movvv(surfaceOpacity, other->surfaceOpacity);

        // Delete the light sources
        CActiveLight *cLight;
        while ((cLight = lightSources) != NULL) {
            lightSources = lightSources->next;
            delete cLight;
        }

        // Copy the light sources, in order
        lightSources = copyLightList(other->lightSources);

        // The area-light binding goes with the light list (spec 057)
        areaLight = other->areaLight;
        areaLightSamples = other->areaLightSamples;
        areaLightMode = other->areaLightMode;

        checkParameters();

        shadingRate = other->shadingRate;
        memcpy(s, other->s, 4 * sizeof(float));
        memcpy(t, other->t, 4 * sizeof(float));

        // Do the irradiance stuff
        if (irradianceHandle != NULL)
            free(irradianceHandle);
        if (irradianceHandleMode != NULL)
            free(irradianceHandleMode);
        irradianceHandle = (other->irradianceHandle == NULL ? NULL : strdup(other->irradianceHandle));
        irradianceHandleMode = (other->irradianceHandleMode == NULL ? NULL : strdup(other->irradianceHandleMode));

        // Do the photon map stuff
        if (globalMapName != NULL)
            free(globalMapName);
        if (causticMapName != NULL)
            free(causticMapName);
        globalMapName = (other->globalMapName == NULL ? NULL : strdup(other->globalMapName));
        causticMapName = (other->causticMapName == NULL ? NULL : strdup(other->causticMapName));

        // Restore shader type preference
        if (shaderFormat != NULL)
            free(shaderFormat);
        shaderFormat = (other->shaderFormat != NULL ? strdup(other->shaderFormat) : nullptr);
        closureMode = other->closureMode;
        surfaceFallback = other->surfaceFallback;
        blobbyTolerance = other->blobbyTolerance;

        // Copy the user attributes
        userAttributes = other->userAttributes;

        // Copy the flags
        flags = other->flags;
    }

    if (geometrymodification) {
        memcpy(lodRange, other->lodRange, 4 * sizeof(float));
        lodSize = other->lodSize;
        lodImportance = other->lodImportance;

        flags |= other->flags & ATTRIBUTES_FLAGS_DOUBLE_SIDED;
    }

    if (geometrydefinition) {
        movmm(uBasis, other->uBasis);
        movmm(vBasis, other->vBasis);
        uStep = other->uStep;
        vStep = other->vStep;

        if (name != NULL)
            free(name);
        name = (other->name == NULL ? NULL : strdup(other->name));
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	find
// Description			:	Find a particular attribute
// Return Value			:	-
// Comments				:
int CAttributes::find(const char *name, const char *category, EVariableType &type, const void *&value, int &intValue, float &floatValue) const {

    // Make the common case fast
    if ((category == NULL) || (strcmp(category, RI_USER) == 0)) {
        CVariable *cVariable;

        // Lookup the attribute
        if (userAttributes.lookup(name, cVariable)) {
            type = cVariable->type;
            value = cVariable->defaultValue;

            if (value != NULL)
                return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_DICE) == 0)) {
        if (strcmp(name, RI_NUMPROBES) == 0) {
            type = TYPE_INTEGER;
            value = &numUProbes;
            return TRUE;
        }
        else if (strcmp(name, RI_MINSPLITS) == 0) {
            type = TYPE_INTEGER;
            value = &minSplits;
            return TRUE;
        }
        else if (strcmp(name, RI_BOUNDEXPAND) == 0) {
            type = TYPE_FLOAT;
            value = &rasterExpand;
            return TRUE;
        }
        else if (strcmp(name, RI_BINARY) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_BINARY_DICE) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_RASTERORIENT) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_NONRASTERORIENT_DICE) != 0;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_DISPLACEMENTBOUND) == 0)) {
        if (strcmp(name, RI_SPHERE) == 0) {
            type = TYPE_FLOAT;
            value = &maxDisplacement;
            return TRUE;
        }
        else if (strcmp(name, RI_COORDINATESYSYTEM) == 0) {
            type = TYPE_STRING;
            value = maxDisplacementSpace;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_SOLID) == 0)) {
        if (strcmp(name, RI_TESSELLATIONTOLERANCE) == 0) {
            type = TYPE_FLOAT;
            value = &tessellationTolerance;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_TRACE) == 0)) {
        if (strcmp(name, RI_BIAS) == 0) {
            type = TYPE_FLOAT;
            value = &bias;
            return TRUE;
        }
        else if (strcmp(name, RI_MAXDIFFUSEDEPTH) == 0) {
            type = TYPE_INTEGER;
            value = &maxDiffuseDepth;
            return TRUE;
        }
        else if (strcmp(name, RI_MAXSPECULARDEPTH) == 0) {
            type = TYPE_INTEGER;
            value = &maxSpecularDepth;
            return TRUE;
        }
        else if (strcmp(name, RI_DISPLACEMENTS) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_DISPLACEMENTS) != 0;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_IRRADIANCE) == 0)) {
        if (strcmp(name, RI_HANDLE) == 0) {
            type = TYPE_STRING;
            value = irradianceHandle;
            return TRUE;
        }
        else if (strcmp(name, RI_FILEMODE) == 0) {
            type = TYPE_STRING;
            value = irradianceHandleMode;
            return TRUE;
        }
        else if (strcmp(name, RI_MAXERROR) == 0) {
            type = TYPE_FLOAT;
            value = &irradianceMaxError;
            return TRUE;
        }
    }

    // Attribute "arealight" (spec 057): the object level. A control that was never set is not found (it inherits the next level);
    // only for the category itself, never for a nameless search
    if ((category != NULL) && (strcmp(category, RI_AREALIGHT) == 0)) {
        if (strcmp(name, RI_SAMPLES) == 0 && areaLightSamples > 0) {
            type = TYPE_INTEGER;
            value = &areaLightSamples;
            return TRUE;
        }
        else if (strcmp(name, RI_MODE) == 0 && areaLightMode != EAreaLightMode::Unset) {
            type = TYPE_STRING;
            value = areaLightModeName(areaLightMode);
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_PHOTON) == 0)) {
        if (strcmp(name, RI_GLOBALMAP) == 0) {
            type = TYPE_STRING;
            value = globalMapName;
            return TRUE;
        }
        else if (strcmp(name, RI_CAUSTICMAP) == 0) {
            type = TYPE_STRING;
            value = causticMapName;
            return TRUE;
        }
        else if (strcmp(name, RI_IOR) == 0) {
            type = TYPE_FLOAT;
            value = photonIor;
            return TRUE;
        }
        else if (strcmp(name, RI_IORRANGE) == 0) {
            type = TYPE_FLOAT;
            value = photonIor;
            return TRUE;
        }
        else if (strcmp(name, RI_ESTIMATOR) == 0) {
            type = TYPE_INTEGER;
            value = &photonEstimator;
            return TRUE;
        }
        else if (strcmp(name, RI_SHADINGMODEL) == 0) {
            type = TYPE_STRING;
            value = findShadingModel(shadingModel);
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_SHADE) == 0)) {
        if (strcmp(name, RI_TRANSMISSIONHITMODE) == 0) {
            type = TYPE_STRING;
            value = findHitMode(transmissionHitMode);
            return TRUE;
        }
        else if (strcmp(name, RI_DIFFUSEHITMODE) == 0) {
            type = TYPE_STRING;
            value = findHitMode(diffuseHitMode);
            return TRUE;
        }
        else if (strcmp(name, RI_SPECULARHITMODE) == 0) {
            type = TYPE_STRING;
            value = findHitMode(specularHitMode);
            return TRUE;
        }
        else if (strcmp(name, RI_CAMERAHITMODE) == 0) {
            type = TYPE_STRING;
            value = findHitMode(cameraHitMode);
            return TRUE;
        }
        else if (strcmp(name, RI_SHADERFORMAT) == 0) {
            type = TYPE_STRING;
            value = (shaderFormat != NULL) ? shaderFormat : "slo";
            return TRUE;
        }
        else if (strcmp(name, RI_CLOSUREMODE) == 0) {
            // spec 035: attribute("shade:closuremode") answers the object level spelling, "color" when no statement set it
            type = TYPE_STRING;
            const char *spelling = closureModeName(closureMode);
            value = spelling != NULL ? spelling : "color";
            return TRUE;
        }
        else if (strcmp(name, RI_SURFACEFALLBACK) == 0) {
            // spec 042: attribute("shade:surfacefallback") answers the object level spelling, "emission" when no statement set it
            type = TYPE_STRING;
            const char *spelling = surfaceFallbackName(surfaceFallback);
            value = spelling != NULL ? spelling : "emission";
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_BLOBBY) == 0)) {
        if (strcmp(name, RI_BLOBBYTOLERANCE) == 0) {
            type = TYPE_FLOAT;
            value = NULL;
            floatValue = blobbyTolerance;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_VISIBILITY) == 0)) {
        if (strcmp(name, RI_CAMERA) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_PRIMARY_VISIBLE) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_DIFFUSE) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_SPECULAR) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_SPECULAR_VISIBLE) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_PHOTON) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_PHOTON_VISIBLE) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_TRANSMISSION) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE) != 0;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_IDENTIFIER) == 0)) {
        if (strcmp(name, RI_NAME) == 0) {
            type = TYPE_STRING;
            value = this->name;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_CULL) == 0)) {
        if (strcmp(name, RI_HIDDEN) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_SHADE_HIDDEN) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_BACKFACING) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & ATTRIBUTES_FLAGS_SHADE_BACKFACE) != 0;
            return TRUE;
        }
    }

    // Unable to find it
    return FALSE;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	findShadingModel
// Description			:	Find the shading model from text
// Return Value			:	-
// Comments				:
EShadingModel CAttributes::findShadingModel(const char *val) {
    if (strcmp(val, "matte") == 0) {
        return SM_MATTE;
    }
    else if (strcmp(val, "translucent") == 0) {
        return SM_TRANSLUCENT;
    }
    else if (strcmp(val, "chrome") == 0) {
        return SM_CHROME;
    }
    else if (strcmp(val, "glass") == 0) {
        return SM_GLASS;
    }
    else if (strcmp(val, "water") == 0) {
        return SM_WATER;
    }
    else if (strcmp(val, "dielectric") == 0) {
        return SM_DIELECTRIC;
    }
    else if (strcmp(val, "transparent") == 0) {
        return SM_TRANSPARENT;
    }
    else {
        error(CODE_BADTOKEN, "Unknown shading model: \"%s\"\n", val);
        return SM_MATTE;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	findShadingModel
// Description			:	The other way around
// Return Value			:	-
// Comments				:
const char *CAttributes::findShadingModel(EShadingModel model) {
    switch (model) {
        case SM_MATTE:
            return "matte";
            break;
        case SM_TRANSLUCENT:
            return "translucent";
            break;
        case SM_CHROME:
            return "chrome";
            break;
        case SM_GLASS:
            return "glass";
            break;
        case SM_WATER:
            return "water";
            break;
        case SM_DIELECTRIC:
            return "dielectric";
            break;
        case SM_TRANSPARENT:
            return "transparent";
            break;
    }

    return "matte";
}

///////////////////////////////////////////////////////////////////////
// Class				:	findHitMode
// Method				:	setHitmode
// Description			:	Translate hitmode from string
// Return Value			:	-
// Comments				:
char CAttributes::findHitMode(const char *mode) {

    // Figure out the hit mode
    if (strcmp(mode, "primitive") == 0) {
        return 'p';
    }
    else if (strcmp(mode, "shader") == 0) {
        return 's';
    }
    else {
        error(CODE_BADTOKEN, "Unrecognized hit mode \"%s\"\n", mode);
        return 'p';
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Method				:	findHitMode
// Description			:	The other way around
// Return Value			:	-
// Comments				:
const char *CAttributes::findHitMode(char mode) {
    if (mode == 'p')
        return "primitive";
    else if (mode == 's')
        return "shader";
    else
        error(CODE_BUG, "Invalid hit mode encountered: \'%c\'\n", mode);

    return "primitive";
}

/**
 * CAttributes::setShaderFormat
 *     Translate shader format from string
 * Return Value :	-
 * Comments :
 *     This is used to set the shader format preference for shader loading,
 *     and does not affect the actual shader format used for shading.
 *     The actual shader type used for shading is determined by the shader
 *     file extension and the presence of .slo or .rslo files.
 */
char *CAttributes::setShaderFormat(const char *format) {
    if (strcmp(format, "slo") == 0 || strcmp(format, "rslo") == 0) {
        warning(CODE_LOG, "Shader format '%s' set.", format);
        return strdup(format);
    }
    else {
        warning(CODE_BADTOKEN, "Invalid shader format '%s'; must be 'slo' or 'rslo'. Using default 'slo'.", format);
        return strdup("slo");
    }
}
