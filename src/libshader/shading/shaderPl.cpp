/**
 * Project: openRender
 *
 * File: shaderPl.cpp
 *
 * Description:
 *   This file implements the functionality for shaderPl.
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
//  File				:	shaderPl.cpp
//  Classes				:	CPLLookup
//  Description			:	Implementation
//
////////////////////////////////////////////////////////////////////////
#include <limits>

#include "shaderPl.h"
#include "attributes.h"
#include "bundles.h"
#include "common/algebra.h"
#include "common/os.h"
#include "common/diagnostics.h"
#include "serviceLookup.h"
#include "common/rendererc.h"
#include "shading.h"
#include "common/variable.h"
#include <cstdio>
#include <stddef.h>

///////////////////////////////////////////////////////////////////////
// Class				:	CPLLookup
// Method				:	CPLLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPLLookup::CPLLookup() {
    numUniforms = 0;
    numVaryings = 0;
    uniforms = NULL;
    varyings = NULL;
    instance = 0;
    code = 0;
    next = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPLLookup
// Method				:	~CPLLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CPLLookup::~CPLLookup() {
    if (uniforms != NULL)
        delete[] uniforms;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPLLookup
// Method				:	bind
// Description			:	The default action simply prints an error
// Return Value			:	-
// Comments				:
void CPLLookup::bind(const char *name, int &, int, void *, CShaderInstance *shader) {
    error(CODE_BADTOKEN, "Unknown parameter: \"%s\" in shader %s\n", name, shader->getName());
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPLLookup
// Method				:	add
// Description			:	Add a parameter
// Return Value			:	-
// Comments				:
void CPLLookup::add(const char *name, int opIndex, int step, void *data, size_t dest) {
    TParamBinding *cBinding;

    if (data != NULL)
        cBinding = uniforms + numUniforms++;
    else
        cBinding = varyings + numVaryings++;

    cBinding->name = name;
    cBinding->opIndex = opIndex;
    cBinding->step = step;
    cBinding->dest = dest;
}

#define expectUniform(__name) \
    if (data == NULL)         \
    warning(CODE_CONSISTENCY, "\"%s\" parameter was expected to be uniform\n", __name)

// The values of the texture block that mean "not given" (spec 060): a shadow() call's "bias" is the map's depth bias only when it gave one, else the lookup takes the
// trace bias as it always did, and a negative "sblur" or "tblur" is the value of "blur". Every init that sets the texture block sets them (textureOptions() reads
// them for every lookup of the family), so no lookup sees an indeterminate value.
static void initShadowTextureParams(CShadingScratch *scratch) {
    scratch->textureParams.bias = std::numeric_limits<float>::quiet_NaN();
    scratch->textureParams.sblur = -1;
    scratch->textureParams.tblur = -1;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Method				:	CTextureLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CTextureLookup::CTextureLookup() {
    map = NULL;
    filter = RiBoxFilter;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Method				:	~CTextureLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CTextureLookup::~CTextureLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Method				:	bind
// Description			:	Bind a texture lookup parameter
// Return Value			:	-
// Comments				:
void CTextureLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {

    // Find the parameter and bind it
    if (strcmp(name, "filter") == 0) {
        expectUniform(name);
        else filter = libshader::lookupFilter(((const char **)data)[0]);
    }
    else if (strcmp(name, "blur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.blur));
    }
    else if (strcmp(name, "sblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.sblur));
    }
    else if (strcmp(name, "tblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.tblur));
    }
    else if (strcmp(name, "width") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.width));
    }
    else if (strcmp(name, "swidth") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.swidth));
    }
    else if (strcmp(name, "twidth") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.twidth));
    }
    else if (strcmp(name, "fill") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.fill));
    }
    else if (strcmp(name, "samples") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.samples));
    }
    else
        CPLLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CTextureLookup::init(CShadingScratch *scratch, const CAttributes *) {
    scratch->textureParams.filter = filter;
    scratch->textureParams.blur = 0;
    scratch->textureParams.width = 1;
    scratch->textureParams.swidth = 1;
    scratch->textureParams.twidth = 1;
    scratch->textureParams.fill = 0;
    scratch->textureParams.samples = 1;
    initShadowTextureParams(scratch);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Method				:	init
// Description			:	Initialize texture lookup scratch for null lookup
// Return Value			:	-
// Comments				:	used by irradiance cache
void CTextureLookup::staticInit(CShadingScratch *scratch) {
    scratch->textureParams.filter = RiBoxFilter;
    scratch->textureParams.blur = 0;
    scratch->textureParams.width = 1;
    scratch->textureParams.swidth = 1;
    scratch->textureParams.twidth = 1;
    scratch->textureParams.fill = 0;
    scratch->textureParams.samples = 1;
    initShadowTextureParams(scratch);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTraceLookup
// Method				:	CTraceLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CTraceLookup::CTraceLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTraceLookup
// Method				:	~CTraceLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CTraceLookup::~CTraceLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTransmissionLookup
// Method				:	bind
// Description			:	Bind an environment lookup parameter
// Return Value			:	-
// Comments				:
void CTraceLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {

    // Find the parameter and bind it
    if (strcmp(name, "samples") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.samples));
    }
    else if (strcmp(name, "bias") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.bias));
    }
    else if (strcmp(name, "samplecone") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.coneAngle));
    }
    else if (strcmp(name, "samplebase") == 0 || strcmp(name, "sampleBase") == 0) {
        // "sampleBase" is the old spelling (spec 060, FR-019): it keeps working and says so once per shader description
        if (name[6] == 'B') {
            const CShader *description = shader != nullptr ? shader->shaderDescription() : nullptr;
            if (description == nullptr || description->firstDeprecation(CShader::DEPRECATED_SAMPLEBASE))
                warning(CODE_BADTOKEN, "\"sampleBase\" is deprecated: use \"samplebase\" (shader %s)\n", shader != nullptr ? shader->getName() : "?");
        }
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.sampleBase));
    }
    else if (strcmp(name, "minsamples") == 0 || strcmp(name, "subset") == 0 || strcmp(name, "hitmode") == 0 || strcmp(name, "hitsides") == 0) {
        // RISpec 3.3 parameters of transmission() that this renderer accepts and ignores (spec 060, FR-013): no adaptive sampling, no trace groups, the hit mode is
        // the transmissionhitmode attribute's, and a traced ray makes no one-sided hit test
    }
    else if (strcmp(name, "maxdist") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.maxDist));
    }
    else if (strcmp(name, "label") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.label));
    }
    else
        CPLLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTransmissionLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
// The ray bias of a lookup: the object's attribute, or the attribute's default when there is no object (the imager, a bare
// execution; spec 026, FR-027). 0.01 is the value CAttributes' constructor gives (attributes.cpp); Shading does not
// construct a CAttributes for it, which would add an import to the library (SC-011).
static float traceBias(const CAttributes *attributes) {
    return attributes != nullptr ? attributes->bias : 0.01f;
}

void CTraceLookup::init(CShadingScratch *scratch, const CAttributes *attributes) {

    scratch->traceParams.samples = 1;
    scratch->traceParams.bias = traceBias(attributes);
    scratch->traceParams.coneAngle = 0;
    scratch->traceParams.sampleBase = 1;
    scratch->traceParams.maxDist = C_INFINITY;
    scratch->traceParams.label = "";
}

///////////////////////////////////////////////////////////////////////
// Class				:	CEnvironmentLookup
// Method				:	CEnvironmentLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CEnvironmentLookup::CEnvironmentLookup() {
    filter = RiBoxFilter;
    map = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CEnvironmentLookup
// Method				:	~CEnvironmentLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CEnvironmentLookup::~CEnvironmentLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CEnvironmentLookup
// Method				:	bind
// Description			:	Bind an environment lookup parameter
// Return Value			:	-
// Comments				:
void CEnvironmentLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {

    // Find the parameter and bind it
    if (strcmp(name, "filter") == 0) {
        expectUniform(name);
        else filter = libshader::lookupFilter(((const char **)data)[0]);
    }
    else if (strcmp(name, "blur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.blur));
    }
    else if (strcmp(name, "sblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.sblur));
    }
    else if (strcmp(name, "tblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.tblur));
    }
    else if (strcmp(name, "width") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.width));
    }
    else if (strcmp(name, "swidth") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.swidth));
    }
    else if (strcmp(name, "twidth") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.twidth));
    }
    else if (strcmp(name, "fill") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.fill));
    }
    else
        CTraceLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CEnvironmentLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CEnvironmentLookup::init(CShadingScratch *scratch, const CAttributes *attributes) {
    scratch->textureParams.filter = filter;
    scratch->textureParams.samples = 1; // also filled in where it's used
    scratch->textureParams.blur = 0;
    scratch->textureParams.width = 1;
    scratch->textureParams.swidth = 1;
    scratch->textureParams.twidth = 1;
    scratch->textureParams.fill = 0;
    initShadowTextureParams(scratch);
    CTraceLookup::init(scratch, attributes);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadowLookup
// Method				:	CShadowLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CShadowLookup::CShadowLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadowLookup
// Method				:	~CShadowLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CShadowLookup::~CShadowLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadowLookup
// Method				:	bind
// Description			:	Bind a shadow() parameter
// Return Value			:	-
// Comments				:	Every parameter of RISpec 3.2 Table 15.2 and of transmission() is accepted. "bias" is the depth bias of the map's comparison and never reaches
//							the rays of a traced call (they take the attribute's trace bias, rayintro); "sblur" and "tblur" are the blur of one direction of a map
void CShadowLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {
    if (strcmp(name, "bias") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.bias));
    }
    else if (strcmp(name, "sblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.sblur));
    }
    else if (strcmp(name, "tblur") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.tblur));
    }
    else
        CEnvironmentLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadowLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CShadowLookup::init(CShadingScratch *scratch, const CAttributes *attributes) {
    CEnvironmentLookup::init(scratch, attributes);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMapLookup
// Method				:	CPhotonMapLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPhotonMapLookup::CPhotonMapLookup() {
    map = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMapLookup
// Method				:	~CPhotonMapLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CPhotonMapLookup::~CPhotonMapLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMapLookup
// Method				:	bind
// Description			:	Bind an environment lookup parameter
// Return Value			:	-
// Comments				:
void CPhotonMapLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {

    // Find the parameter and bind it
    if (strcmp(name, "lookuptype") == 0) {
        const char *type = ((const char **)data)[0];
        if (strcmp(type, "irradiance") != 0) {
            error(CODE_BADTOKEN, "Photonmap lookup type \"%s\" is not supported in shader %s\n", type, shader->getName());
        }
    }
    else if (strcmp(name, "estimator") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, photonmapParams.estimator));
    }
    else
        CPLLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMapLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CPhotonMapLookup::init(CShadingScratch *scratch, const CAttributes *) {
    scratch->photonmapParams.estimator = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CMapInfoLookup
// Method				:	CMapInfoLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CMapInfoLookup::CMapInfoLookup() {
    map = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CMapInfoLookup
// Method				:	~CMapInfoLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CMapInfoLookup::~CMapInfoLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTexture3dLookup
// Method				:	CTexture3dLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CTexture3dLookup::CTexture3dLookup() {
    map = NULL;
    numChannels = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTexture3dLookup
// Method				:	~CTexture3dLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CTexture3dLookup::~CTexture3dLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTexture3dLookup
// Method				:	bind
// Description			:	Bind the texture3d/bake3d parameters
// Return Value			:	-
// Comments				:	The option names bound here are repeated in the compiler (listOptionName in
//							src/libshader/compiler/expression.cpp, GitHub #512): add a new option there too
void CTexture3dLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *) {

    // Find the parameter and bind it
    if (strcmp(name, "coordsystem") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, texture3dParams.coordsys));
    }
    else if (strcmp(name, "interpolate") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, texture3dParams.interpolate));
    }
    else if (strcmp(name, "radius") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, texture3dParams.radius));
    }
    else if (strcmp(name, "radiusscale") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, texture3dParams.radiusScale));
    }
    else {
        if (data == NULL) {
            // The data has to be varying

            channelIndex[numChannels] = opIndex;
            channelSize[numChannels] = step;
            channelName[numChannels] = name;
            numChannels++;
        }
        else {
            warning(CODE_BADTOKEN, "warning, uniform texture3d parameter \"%s\" ignored\n", name);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTexture3dLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CTexture3dLookup::init(CShadingScratch *scratch, const CAttributes *) {
    scratch->texture3dParams.coordsys = "";
    scratch->texture3dParams.interpolate = 0;
    scratch->texture3dParams.radius = 0;
    scratch->texture3dParams.radiusScale = 1;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CTexture3dLookup::postBind(CShadingScratch *scratch) {
    if (scratch->texture3dParams.coordsys[0] == '\0') {
        scratch->texture3dParams.coordsys = "world";
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	COcclusionLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
COcclusionLookup::COcclusionLookup() {
    environment = NULL;
    pointHierarchy = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	~COcclusionLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
COcclusionLookup::~COcclusionLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	bind
// Description			:	Bind the indirectdiffuse/occlusion parameters
// Return Value			:	-
// Comments				:	The option names bound here are repeated in the compiler (listOptionName in
//							src/libshader/compiler/expression.cpp, GitHub #512): add a new option there too
void COcclusionLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *) {

    // Find the parameter and bind it
    if (strcmp(name, "coordsystem") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, texture3dParams.coordsys));
    }
    else if (strcmp(name, "maxdist") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.maxDist));
    }
    else if (strcmp(name, "coneangle") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.coneAngle));
    }
    else if (strcmp(name, "samplebase") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.sampleBase));
    }
    else if (strcmp(name, "label") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.label));
    }
    else if (strcmp(name, "bias") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.bias));
    }
    else if (strcmp(name, "maxerror") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.maxError));
    }
    else if (strcmp(name, "pointbased") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.pointbased));
    }
    else if (strcmp(name, "environmentmap") == 0) {
        expectUniform(name);
        // This is a uniform parameter
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.environmentMapName));
    }
    else if (strcmp(name, "filename") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.pointHierarchyName));
    }
    else if (strcmp(name, "maxpixeldist") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.maxPixelDist));
    }
    else if (strcmp(name, "maxsolidangle") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.maxSolidAngle));
    }
    else if (strcmp(name, "environmentcolor") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.environmentColor));
    }
    else if (strcmp(name, "maxBrightness") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.maxBrightness));
    }
    else if (strcmp(name, "handle") == 0) {
        expectUniform(name);
        // This is a uniform parameter
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.cacheHandle));
    }
    else if (strcmp(name, "filemode") == 0) {
        expectUniform(name);
        // This is a uniform parameter
        add(name, opIndex, step, data, offsetof(CShadingScratch, occlusionParams.cacheMode));
    }
    else {
        if (data == NULL) {
            // The data has to be varying

            channelIndex[numChannels] = opIndex;
            channelSize[numChannels] = step;
            channelBytes[numChannels] = step;
            channelName[numChannels] = name;
            numChannels++;
        }
        else {
            warning(CODE_BADTOKEN, "Warning, uniform occlusion / indirectdiffuse parameter \"%s\" ignored\n", name);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void COcclusionLookup::init(CShadingScratch *scratch, const CAttributes *attributes) {
    scratch->occlusionParams.environmentMapName = NULL; // None by default
    scratch->texture3dParams.coordsys = "";
    // With no object (the imager, GitHub #146) the attribute defaults of CAttributes (attributes.cpp) apply
    scratch->occlusionParams.maxError = attributes != nullptr ? attributes->irradianceMaxError : 0.6f;
    scratch->occlusionParams.pointbased = 0;                                        // This is not a point based lookup
    scratch->occlusionParams.maxBrightness = 1.0f;                                  // Upper limit on the maximum brightness
    scratch->occlusionParams.environmentMapName = NULL;                             // No environment map by default
    scratch->occlusionParams.pointHierarchyName = NULL;                             // No point hierarchy
    scratch->occlusionParams.maxPixelDist = attributes != nullptr ? attributes->irradianceMaxPixelDistance : 20.0f; // The maximum distance between samples
    scratch->occlusionParams.maxSolidAngle = 0.05f;                                 // The maximum solid angle
    scratch->occlusionParams.occlusion = FALSE;                                     // Overwritten on the fly
    initv(scratch->occlusionParams.environmentColor, 0);                            // The background color for irradiance
    scratch->occlusionParams.pointHierarchy = NULL;                                 // Overwritten on the fly
    scratch->occlusionParams.environment = NULL;                                    // Overwritten on the fly
    scratch->occlusionParams.cacheHandle = attributes != nullptr ? attributes->irradianceHandle : "";            // Use the attribute by default
    scratch->occlusionParams.cacheMode = attributes != nullptr ? attributes->irradianceHandleMode : "w";          // Use the attribute by default

    scratch->traceParams.samples = 1;
    scratch->traceParams.maxDist = C_INFINITY;
    scratch->traceParams.coneAngle = 0;
    scratch->traceParams.sampleBase = 1;
    scratch->traceParams.label = "";
    scratch->traceParams.bias = traceBias(attributes);
}

///////////////////////////////////////////////////////////////////////
// Class				:	COcclusionLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void COcclusionLookup::postBind(CShadingScratch *scratch) {
    if (scratch->texture3dParams.coordsys[0] == '\0') {
        scratch->texture3dParams.coordsys = "world";
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFilterLookup
// Method				:	CFilterLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CFilterLookup::CFilterLookup() {
    filter = RiCatmullRomStepFilter;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFilterLookup
// Method				:	~CFilterLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CFilterLookup::~CFilterLookup() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFilterLookup
// Method				:	bind
// Description			:	Bind the filterstep parameters
// Return Value			:	-
// Comments				:
void CFilterLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {

    // Find the parameter and bind it
    if (strcmp(name, "filter") == 0) {
        expectUniform(name);
        else filter = libshader::lookupStepFilter(((const char **)data)[0]);
    }
    else if (strcmp(name, "width") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, textureParams.width));
    }
    else
        CPLLookup::bind(name, opIndex, step, data, shader);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFilterLookup
// Method				:	init
// Description			:	Initialize the scratch for this lookup
// Return Value			:	-
// Comments				:
void CFilterLookup::init(CShadingScratch *scratch, const CAttributes *) {
    scratch->textureParams.width = 1.0f;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderVectorVariable
// Description			:	Encapsulates a shader variable
// Comments				:
class CShaderVectorVariable : public CGatherVariable {
    public:
        void record(float *dest, int nr, CGatherRay **r, float **varying) {
            const float *src = varying[entry];

            for (int i = nr; i > 0; --i, src += 3) {
                const CGatherRay *ray = (CGatherRay *)(*r++);
                movvv(dest + ray->index * 3, src);
            }
        }

        int globalEntry() const { return entry; }

        int entry; // Variable index
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderFloatVariable
// Description			:	Encapsulates a shader variable
// Comments				:
class CShaderFloatVariable : public CGatherVariable {
    public:
        void record(float *dest, int nr, CGatherRay **r, float **varying) {
            const float *src = varying[entry];

            for (int i = nr; i > 0; --i) {
                const CGatherRay *ray = (CGatherRay *)(*r++);

                dest[ray->index] = *src++;
            }
        }

        int globalEntry() const { return entry; }

        int entry; // Variable index
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRayOriginVariable
// Description			:	Ray origin variable
// Comments				:
class CRayOriginVariable : public CGatherVariable {
    public:
        void record(float *dest, int nr, CGatherRay **r, float **) {

            for (int i = nr; i > 0; --i) {
                const CGatherRay *ray = (CGatherRay *)(*r++);

                movvv(dest + ray->index * 3, ray->from);
            }
        }
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRayDirVariable
// Description			:	Ray direction variable
// Comments				:
class CRayDirVariable : public CGatherVariable {
    public:
        void record(float *dest, int nr, CGatherRay **r, float **) {

            for (int i = nr; i > 0; --i) {
                const CGatherRay *ray = (CGatherRay *)(*r++);

                movvv(dest + ray->index * 3, ray->dir);
            }
        }
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRayLengthVariable
// Description			:	Ray length variable
// Comments				:
class CRayLengthVariable : public CGatherVariable {
    public:
        void record(float *dest, int nr, CGatherRay **r, float **) {

            for (int i = nr; i > 0; --i) {
                const CGatherRay *ray = (CGatherRay *)(*r++);

                dest[ray->index] = ray->t;
            }
        }
};

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Method				:	CGatherLookup
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CGatherLookup::CGatherLookup() {
    outputs = NULL;
    numOutputs = 0;
    nonShadeOutputs = NULL;
    numNonShadeOutputs = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Method				:	~CGatherLookup
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CGatherLookup::~CGatherLookup() {
    CGatherVariable *cVar;

    while ((cVar = outputs) != NULL) {
        outputs = cVar->next;
        delete cVar;
    }

    while ((cVar = nonShadeOutputs) != NULL) {
        nonShadeOutputs = cVar->next;
        delete cVar;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Method				:	addOutput
// Description			:	Adds an output
// Return Value			:	-
// Comments				:
void CGatherLookup::addOutput(const char *output, int destIndex, CShaderInstance *shader) {
    if (strncmp(output, "surface:", 8) == 0) {
        CVariable *var = libshader::lookupVariable(output + 8);
        if (var == NULL)
            error(CODE_BADTOKEN, "Variable \"%s\" is not found in shader %s\n", output, shader->getName());
        else if (var->storage != STORAGE_GLOBAL)
            error(CODE_BADTOKEN, "Variable \"%s\" is not found in shader %s\n", output, shader->getName());
        else {
            if ((var->type == TYPE_VECTOR) ||
                (var->type == TYPE_POINT) ||
                (var->type == TYPE_COLOR) ||
                (var->type == TYPE_NORMAL)) {
                CShaderVectorVariable *outVar = new CShaderVectorVariable;
                outVar->shade = TRUE;
                outVar->entry = var->entry;
                outVar->destIndex = destIndex;
                outVar->next = outputs;
                outputs = outVar;
                numOutputs++;
            }
            else if (var->type == TYPE_FLOAT) {
                CShaderFloatVariable *outVar = new CShaderFloatVariable;
                outVar->shade = TRUE;
                outVar->entry = var->entry;
                outVar->destIndex = destIndex;
                outVar->next = outputs;
                outputs = outVar;
                numOutputs++;
            }
            else {
                error(CODE_BADTOKEN, "Unknown output variable type for gather in shader %s\n", shader->getName());
            }
        }
    }
    else if (strcmp(output, "ray:origin") == 0) {
        CRayOriginVariable *outVar = new CRayOriginVariable;
        outVar->destIndex = destIndex;
        outVar->next = nonShadeOutputs;
        nonShadeOutputs = outVar;
        numNonShadeOutputs++;
    }
    else if (strcmp(output, "ray:direction") == 0) {
        CRayDirVariable *outVar = new CRayDirVariable;
        outVar->destIndex = destIndex;
        outVar->next = nonShadeOutputs;
        nonShadeOutputs = outVar;
        numNonShadeOutputs++;
    }
    else if (strcmp(output, "ray:length") == 0) {
        CRayLengthVariable *outVar = new CRayLengthVariable;
        outVar->destIndex = destIndex;
        outVar->next = nonShadeOutputs;
        nonShadeOutputs = outVar;
        numNonShadeOutputs++;
    }
    else {
        error(CODE_BADTOKEN, "Unknown output variable for gather in shader %s\n", shader->getName());
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Method				:	bind
// Description			:	Bind variables
// Return Value			:	-
// Comments				:
void CGatherLookup::bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader) {
    // Find the parameter and bind it
    if (strcmp(name, "bias") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.bias));
    }
    else if (strcmp(name, "maxdist") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.maxDist));
    }
    else if (strcmp(name, "samplebase") == 0) {
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.sampleBase));
    }
    else if (strcmp(name, "distribution") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, gatherParams.distribution));
    }
    else if (strcmp(name, "label") == 0) {
        expectUniform(name);
        add(name, opIndex, step, data, offsetof(CShadingScratch, traceParams.label));
    }
    else {
        addOutput(name, opIndex, shader);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Method				:	init
// Description			:	Init the gather parameters
// Return Value			:	-
// Comments				:
void CGatherLookup::init(CShadingScratch *scratch, const CAttributes *attributes) {
    scratch->traceParams.samples = 1;
    scratch->traceParams.bias = traceBias(attributes);
    scratch->gatherParams.distribution = NULL;
    scratch->traceParams.sampleBase = 1;
    scratch->traceParams.maxDist = C_INFINITY;
    scratch->traceParams.label = rayLabelGather;
}
