/**
 * Project: openRender
 *
 * File: options.cpp
 *
 * Description:
 *   This file implements the functionality for options.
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
//  File				:	options.cpp
//  Classes				:	COptions
//  Description			:	Implementation
//
////////////////////////////////////////////////////////////////////////
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "options.h"
#include "ri_config.h"
#include "common/os.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	optionsDeleteSearchPath
// Description			:	Delete the searchpath
// Return Value			:	-
// Comments				:
static void optionsDeleteSearchPath(TSearchpath *cPath) {
    TSearchpath *nPath;

    for (; cPath != NULL;) {
        nPath = cPath->next;
        free(cPath->directory);
        delete cPath;
        cPath = nPath;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	optionsCloneSearchPath
// Description			:	Clone a search path
// Return Value			:	-
// Comments				:
static TSearchpath *optionsCloneSearchPath(TSearchpath *cPath) {
    TSearchpath *nPath = NULL;
    TSearchpath *lPath = NULL;

    for (; cPath != NULL; cPath = cPath->next) {
        TSearchpath *ncPath = new TSearchpath;

        ncPath->directory = strdup(cPath->directory);
        ncPath->next = NULL;

        if (lPath == NULL) {
            lPath = ncPath;
            nPath = ncPath;
        }
        else {
            lPath->next = ncPath;
            lPath = ncPath;
        }
    }

    return nPath;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions::CDisplay
// Method				:	CDisplay
// Description			:	Ctor
// Return Value			:	-
// Comments				:
COptions::CDisplay::CDisplay() {
    outDevice = NULL;
    outName = NULL;
    outSamples = NULL;
    next = NULL;

    startFunction = NULL;
    dataFunction = NULL;
    finishFunction = NULL;

    quantizer[0] = -1; // Copy from the default

    numParameters = 0;
    parameters = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions::CDisplay
// Method				:	CDisplay
// Description			:	Ctor
// Return Value			:	-
// Comments				:
COptions::CDisplay::CDisplay(const CDisplay *other) {

    outDevice = strdup(other->outDevice);
    outName = strdup(other->outName);
    outSamples = strdup(other->outSamples);
    quantizer[0] = other->quantizer[0];
    quantizer[1] = other->quantizer[1];
    quantizer[2] = other->quantizer[2];
    quantizer[3] = other->quantizer[3];
    quantizer[4] = other->quantizer[4];

    startFunction = other->startFunction;
    dataFunction = other->dataFunction;
    finishFunction = other->finishFunction;

    if (other->numParameters > 0) {
        int i;

        numParameters = other->numParameters;
        parameters = new TDisplayParameter[numParameters];

        // Duplicate the parameters
        for (i = 0; i < numParameters; i++) {
            parameters[i] = other->parameters[i];
            parameters[i].name = strdup(other->parameters[i].name);
            switch (parameters[i].type) {
                case EDisplayParameterType::Float:
                    parameters[i].data = new float[parameters[i].numItems];
                    memcpy(parameters[i].data, other->parameters[i].data, parameters[i].numItems * sizeof(float));
                    break;
                case EDisplayParameterType::Vector:
                    parameters[i].data = new float[parameters[i].numItems * 3];
                    memcpy(parameters[i].data, other->parameters[i].data, parameters[i].numItems * sizeof(float) * 3);
                    break;
                case EDisplayParameterType::Matrix:
                    parameters[i].data = new float[parameters[i].numItems * 16];
                    memcpy(parameters[i].data, other->parameters[i].data, parameters[i].numItems * sizeof(float) * 16);
                    break;
                case EDisplayParameterType::String:
                    char *str;

                    str = strdup((char *)other->parameters[i].data);
                    parameters[i].data = str;
                    break;
                case EDisplayParameterType::Integer:
                    parameters[i].data = new int[parameters[i].numItems];
                    memcpy(parameters[i].data, other->parameters[i].data, parameters[i].numItems * sizeof(int));
                    break;
                default:
                    break;
            }
        }
    }
    else {
        numParameters = 0;
        parameters = NULL;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions::CDisplay
// Method				:	~CDisplay
// Description			:	Dtor
// Return Value			:	-
// Comments				:
COptions::CDisplay::~CDisplay() {
    if (outDevice != NULL)
        free(outDevice);
    if (outName != NULL)
        free(outName);
    if (outSamples != NULL)
        free(outSamples);

    if (parameters != NULL) {
        int i;

        for (i = 0; i < numParameters; i++) {
            switch (parameters[i].type) {
                case EDisplayParameterType::Float:
                case EDisplayParameterType::Vector:
                case EDisplayParameterType::Matrix:
                    delete[] (float *)parameters[i].data;
                    break;
                case EDisplayParameterType::String:
                    free((char *)parameters[i].data);
                    break;
                case EDisplayParameterType::Integer:
                    delete[] (int *)parameters[i].data;
                    break;
            }

            free(parameters[i].name);
        }

        delete[] parameters;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions::CClipPlane
// Method				:	CCplitPlane
// Description			:	Ctor
// Return Value			:	-
// Comments				:
COptions::CClipPlane::CClipPlane() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions::CClipPlane
// Method				:	CCplitPlane
// Description			:	Ctor
// Return Value			:	-
// Comments				:
COptions::CClipPlane::CClipPlane(const CClipPlane *other) {
    movvv(normal, other->normal);
    d = other->d;
}

///////////////////////////////////////////////////////////////////////
// The Integrator statement's parameter list (spec 030): a deep copy and a release, by the data shape
// COptions::CTypedParameter documents.
namespace {

    // The number of floats one item of a float-shaped type holds, or 0 for a type that is not stored as floats.
    int integratorFloatsPerItem(int type) {
        switch (type) {
            case TYPE_FLOAT:
                return 1;
            case TYPE_COLOR:
            case TYPE_POINT:
            case TYPE_VECTOR:
            case TYPE_NORMAL:
                return 3;
            case TYPE_MATRIX:
                return 16;
            default:
                return 0;
        }
    }

    COptions::CTypedParameter *copyIntegratorParameters(const COptions::CTypedParameter *from, int n) {
        if (from == NULL || n <= 0)
            return NULL;

        COptions::CTypedParameter *to = new COptions::CTypedParameter[n];
        for (int i = 0; i < n; i++) {
            to[i].name = from[i].name != NULL ? strdup(from[i].name) : NULL;
            to[i].type = from[i].type;
            to[i].numItems = from[i].numItems;
            to[i].data = NULL;
            if (from[i].data == NULL)
                continue;

            const int floats = integratorFloatsPerItem(from[i].type);
            if (floats != 0) {
                const int count = from[i].numItems * floats;
                float *data = new float[count];
                memcpy(data, from[i].data, count * sizeof(float));
                to[i].data = data;
            }
            else if (from[i].type == TYPE_INTEGER) {
                int *data = new int[from[i].numItems];
                memcpy(data, from[i].data, from[i].numItems * sizeof(int));
                to[i].data = data;
            }
            else if (from[i].type == TYPE_STRING) {
                const char **strings = (const char **)from[i].data;
                char **data = new char *[from[i].numItems];
                for (int j = 0; j < from[i].numItems; j++)
                    data[j] = strings[j] != NULL ? strdup(strings[j]) : NULL;
                to[i].data = data;
            }
        }
        return to;
    }

} // namespace

// Releases a parameter list built by RiIntegratorV or copied by the COptions copy constructor.
void COptions::freeIntegratorParameters(CTypedParameter *parameters, int n) {
    if (parameters == NULL)
        return;

    for (int i = 0; i < n; i++) {
        if (parameters[i].name != NULL)
            free(parameters[i].name);
        if (parameters[i].data == NULL)
            continue;

        if (integratorFloatsPerItem(parameters[i].type) != 0) {
            delete[] (float *)parameters[i].data;
        }
        else if (parameters[i].type == TYPE_INTEGER) {
            delete[] (int *)parameters[i].data;
        }
        else if (parameters[i].type == TYPE_STRING) {
            char **strings = (char **)parameters[i].data;
            for (int j = 0; j < parameters[i].numItems; j++)
                if (strings[j] != NULL)
                    free(strings[j]);
            delete[] strings;
        }
    }
    delete[] parameters;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	COptions
// Description			:	All the default frame specific settings are defined here
// Return Value			:	-
// Comments				:
COptions::COptions() {
    atomicIncrement(stats.numOptions);

    xres = 640;
    yres = 480;

    frame = -1;

    pixelAR = 1;
    frameAR = 4.0f / 3.0f;

    cropLeft = 0;
    cropRight = 1;
    cropTop = 0;
    cropBottom = 1;

    screenLeft = -4.0f / 3.0f;
    screenRight = 4.0f / 3.0f;
    screenTop = 1;
    screenBottom = -1;

    clipMin = C_EPSILON;
    clipMax = C_INFINITY;

    pixelVariance = 0.05f;

    jitter = 0.99f;

    hider = strdup("reyes");

    integrator = strdup("classic");
    integratorHandle = NULL;
    numIntegratorParameters = 0;
    integratorParameters = NULL;
    defaultShaderFormat = nullptr;
    textureCacheEnabled = false;
    textureCacheDirectory = nullptr;
    imageBackend = EImageIOBackend::Legacy;
    blobbyOpcodeOrder = static_cast<int>(EBlobbyOrder::RiSpec);
    areaLightSamples = 16;
    areaLightMode = EAreaLightMode::Full;
    cameraHits = kDefaultCameraHits;
    closureMode = EClosureMode::Unset;
    surfaceFallback = SurfaceFallback::Emission;

    // Unified search paths across all platforms. Environment expansion is handled
    // by optionsGetSearchPath using %RIBS%, %SHADERS%, %TEXTURES%, %DISPLAYS%, etc.
    archivePath = optionsGetSearchPath(".:%RIBS%:" OPENRENDER_RIBS, NULL);
    proceduralPath = optionsGetSearchPath(".:%PROCEDURALS%:" OPENRENDER_PROCEDURALS, NULL);
    texturePath = optionsGetSearchPath(".:%TEXTURES%:" OPENRENDER_TEXTURES, NULL);
    shaderPath = optionsGetSearchPath(".:%SHADERS%:" OPENRENDER_SHADERS, NULL);
    displayPath = optionsGetSearchPath(".:%DISPLAYS%:" OPENRENDER_DISPLAYS, NULL);
    modulePath = optionsGetSearchPath(".:%MODULES%:" OPENRENDER_MODULES, NULL);
    geometryPath = optionsGetSearchPath(".:%GEOMETRIES%:" OPENRENDER_GEOMETRIES, NULL);

    pixelXsamples = 2;
    pixelYsamples = 2;

    gamma = 1;
    gain = 1;

    pixelFilterWidth = 2;
    pixelFilterHeight = 2;
    pixelFilter = RiCatmullRomFilter;
    pixelFilterMode = FILTER_MODE_PRECOMPUTED;

    colorQuantizer[0] = 0;   // Zero
    colorQuantizer[1] = 255; // One
    colorQuantizer[2] = 0;   // Min
    colorQuantizer[3] = 255; // Max
    colorQuantizer[4] = 0.5;
    depthQuantizer[0] = 0; // Zero
    depthQuantizer[1] = 0; // One
    depthQuantizer[2] = 0; // Min
    depthQuantizer[3] = 0; // Max
    depthQuantizer[4] = 0;

    initv(opacityThreshold, 0.996f);
    initv(zvisibilityThreshold, 0.996f);

    // We default to sampling motion, but this can be turned off.
    // Additionally, if there's no motionblur in the scene, it will be turned off
    flags = OPTIONS_FLAGS_SAMPLEMOTION;

    displays = NULL;

    clipPlanes = NULL;

    relativeDetail = 1;

    projection = OPTIONS_PROJECTION_ORTHOGRAPHIC;
    fov = 90;

    nColorComps = 3;
    fromRGB = NULL;
    toRGB = NULL;

    fstop = C_INFINITY;
    focallength = 1;
    focaldistance = 1;

    shutterOpen = 0;
    shutterClose = 0;
    shutterOffset = 0;

    endofframe = 0;
    filelog = NULL;

    numThreads = osAvailableCPUs();
    if (numThreads < 1)
        numThreads = DEFAULT_NUM_THREADS;

    maxTextureSize = DEFAULT_MAX_TEXTURESIZE;
    maxBrickSize = DEFAULT_MAX_BRICKSIZE;

    maxGridSize = DEFAULT_MAX_GRIDSIZE;

    maxRayDepth = 5;
    maxPhotonDepth = 10;

    bucketWidth = DEFAULT_TILE_WIDTH;
    bucketHeight = DEFAULT_TILE_HEIGHT;

    netXBuckets = DEFAULT_NET_XBUCKETS;
    netYBuckets = DEFAULT_NET_YBUCKETS;

    threadStride = DEFAULT_THREAD_STRIDE;

    geoCacheMemory = DEFAULT_GEO_CACHE_SIZE;

    maxEyeSplits = 10;

    tsmThreshold = DEFAULT_TSM_THRESHOLD;

    causticIn = NULL;
    causticOut = NULL;

    globalIn = NULL;
    globalOut = NULL;

    numEmitPhotons = 10000;

    shootStep = 1000;

    depthFilter = DEPTH_MIN;

    samplingBackend = openrender::sampling::Backend::Sobol;
    samplingSeed = 0;

}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	COptions
// Description			:	Create an exact copy of another options block
// Return Value			:	-
// Comments				:
COptions::COptions(const COptions *o) {
    atomicIncrement(stats.numOptions);

    this[0] = o[0];

    // Note: The assignment here also invokes the assignment operator of userOptions
    //      so there's no need for a separate copy for that

    hider = strdup(o->hider);

    integrator = strdup(o->integrator);
    integratorHandle = o->integratorHandle != NULL ? strdup(o->integratorHandle) : NULL;
    numIntegratorParameters = o->numIntegratorParameters;
    integratorParameters = copyIntegratorParameters(o->integratorParameters, o->numIntegratorParameters);

    archivePath = optionsCloneSearchPath(o->archivePath);
    proceduralPath = optionsCloneSearchPath(o->proceduralPath);
    texturePath = optionsCloneSearchPath(o->texturePath);
    shaderPath = optionsCloneSearchPath(o->shaderPath);
    displayPath = optionsCloneSearchPath(o->displayPath);
    modulePath = optionsCloneSearchPath(o->modulePath);
    geometryPath = optionsCloneSearchPath(o->geometryPath);

    if (o->displays != NULL) {
        CDisplay *cDisplay, *nDisplay;

        displays = NULL;
        for (cDisplay = o->displays; cDisplay != NULL; cDisplay = cDisplay->next) {
            nDisplay = new CDisplay(cDisplay);
            nDisplay->next = displays;
            displays = nDisplay;
        }
    }
    else {
        displays = NULL;
    }

    if (o->clipPlanes != NULL) {
        CClipPlane *cPlane, *nPlane;

        clipPlanes = NULL;
        for (cPlane = o->clipPlanes; cPlane != NULL; cPlane = cPlane->next) {
            nPlane = new CClipPlane;
            *nPlane = *cPlane;
            nPlane->next = clipPlanes;
            clipPlanes = nPlane;
        }
    }
    else {
        clipPlanes = NULL;
    }

    if (o->fromRGB != NULL) {
        fromRGB = new float[3 * nColorComps];
        memcpy(fromRGB, o->fromRGB, 3 * nColorComps * sizeof(float));
    }
    else {
        fromRGB = NULL;
    }

    if (o->toRGB != NULL) {
        toRGB = new float[3 * nColorComps];
        memcpy(toRGB, o->toRGB, 3 * nColorComps * sizeof(float));
    }
    else {
        toRGB = NULL;
    }

    causticIn = (o->causticIn != NULL ? strdup(o->causticIn) : NULL);
    causticOut = (o->causticOut != NULL ? strdup(o->causticOut) : NULL);
    globalIn = (o->globalIn != NULL ? strdup(o->globalIn) : NULL);
    globalOut = (o->globalOut != NULL ? strdup(o->globalOut) : NULL);
    filelog = (o->filelog != NULL ? strdup(o->filelog) : NULL);
    defaultShaderFormat = (o->defaultShaderFormat != nullptr ? strdup(o->defaultShaderFormat) : nullptr);
    textureCacheEnabled = o->textureCacheEnabled;
    imageBackend = o->imageBackend;
    textureCacheDirectory = (o->textureCacheDirectory != nullptr ? strdup(o->textureCacheDirectory) : nullptr);
    blobbyOpcodeOrder = o->blobbyOpcodeOrder;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	~COptions
// Description			:	Destructor
// Return Value			:	-
// Comments				:
COptions::~COptions() {
    atomicDecrement(stats.numOptions);

    if (fromRGB != NULL)
        delete[] fromRGB;

    if (toRGB != NULL)
        delete[] toRGB;

    if (displays != NULL) {
        CDisplay *cDisplay, *nDisplay;

        for (cDisplay = displays; cDisplay != NULL;) {
            nDisplay = cDisplay->next;
            delete cDisplay;
            cDisplay = nDisplay;
        }
    }

    if (clipPlanes != NULL) {
        CClipPlane *cPlane, *nPlane;

        for (cPlane = clipPlanes; cPlane != NULL;) {
            nPlane = cPlane->next;
            delete cPlane;
            cPlane = nPlane;
        }
    }

    if (hider != NULL)
        free(hider);

    if (integrator != NULL)
        free(integrator);
    if (integratorHandle != NULL)
        free(integratorHandle);
    freeIntegratorParameters(integratorParameters, numIntegratorParameters);

    optionsDeleteSearchPath(archivePath);
    optionsDeleteSearchPath(proceduralPath);
    optionsDeleteSearchPath(texturePath);
    optionsDeleteSearchPath(shaderPath);
    optionsDeleteSearchPath(displayPath);
    optionsDeleteSearchPath(modulePath);
    optionsDeleteSearchPath(geometryPath);

    if (causticIn != NULL)
        free(causticIn);
    if (causticOut != NULL)
        free(causticOut);
    if (globalIn != NULL)
        free(globalIn);
    if (globalOut != NULL)
        free(globalOut);
    if (filelog != NULL)
        free(filelog);
    if (defaultShaderFormat != nullptr)
        free((void *)defaultShaderFormat);
    if (textureCacheDirectory != nullptr)
        free((void *)textureCacheDirectory);
}

///////////////////////////////////////////////////////////////////////
// Class        : COptions
// Method       : convertColor
// Description  : Convert color to RGB space from whatever space entered
// Return Value : -
// Comments     : f holds nColorComps floats. toRGB is RISpec 3.2's nRGB, an n x 3 matrix that the colour is
//                multiplied by as a row vector: c[i] = sum over j of f[j] * toRGB[j * 3 + i] (GitHub #269).
void COptions::convertColor(vector &c, const float *f) const {
    int i, j;
    if (toRGB == NULL) {
        c[COMP_R] = f[0];
        c[COMP_G] = f[1];
        c[COMP_B] = f[2];
    }
    else {
        for (i = 0; i < 3; i++) {
            c[i] = 0;
            for (j = 0; j < (int)nColorComps; j++)
                c[i] += f[j] * toRGB[j * 3 + i];
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class        : COptions
// Method       : pickSearchpath
// Description  : Pick a searchpath from name
// Return Value : -
// Comments     :
TSearchpath *COptions::pickSearchpath(const char *name) {

    if (strstr(name, "rib") != NULL) {
        return archivePath;
    }
    else if (strstr(name, "tif") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "tiff") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "tex") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "tx") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "ptc") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "bm") != NULL) {
        return texturePath;
    }
    else if (strstr(name, "slo") != NULL ||
             strstr(name, "rslo") != NULL) {
        return shaderPath;
    }
    else if (strstr(name, "oso") != NULL) {
        return shaderPath;
    }
    else if (strstr(name, osModuleExtension) != NULL) {
        return proceduralPath;
    }

    return NULL;
}

///////////////////////////////////////////////////////////////////////
// Function     : optionsGetSearchPath
// Description  : Get the searchpath
// Return Value : -
// Comments     :
TSearchpath *optionsGetSearchPath(const char *path, TSearchpath *oldPath) {
    TSearchpath *newPath = NULL;
    TSearchpath *lastPath = NULL;
    TSearchpath *cPath;
    const char *currentPath;
    char tmp[OS_MAX_PATH_LENGTH];
    char *dest;

    for (dest = tmp, currentPath = path;;) {
        if ((*currentPath == '\0') || (*currentPath == ':')) { // End of the current path

#ifdef _WINDOWS
            if ((dest - tmp) == 1) {
                if ((currentPath[1] == '\\') || (currentPath[1] == '/')) {
                    *dest++ = *currentPath++;
                    continue;
                }
            }
#endif

            if ((dest - tmp) > 0) { // Do we have anything to record ?
                dest--;

                if ((*dest == '/') || (*dest == '\\')) { // The last character has to be a slash
                    dest++;
                }
                else {
                    dest++;
                    *dest++ = '/';
                }

                *dest++ = '\0';
                osFixSlashes(tmp);

                cPath = new TSearchpath;
                if (strncmp(tmp, "\\\\", 2) == 0) {
                    tmp[1] = tmp[2];
                    tmp[2] = ':';
                    tmp[3] = '\\';
                    cPath->directory = strdup(tmp + 1);
                }
                else {
                    cPath->directory = strdup(tmp);
                }
                cPath->next = NULL;

                if (lastPath == NULL) {
                    lastPath = cPath;
                    newPath = cPath;
                }
                else {
                    lastPath->next = cPath;
                    lastPath = cPath;
                }
            }

            dest = tmp;

            if (*currentPath == '\0')
                break;

            currentPath++;
        }
        else if (*currentPath == '%') {
            const char *endOfCurrentPath = strchr(currentPath + 1, '%');
            char environmentVariable[OS_MAX_PATH_LENGTH];

            if (endOfCurrentPath != NULL) {
                const int environmentLength = (int)(endOfCurrentPath - currentPath) - 1;
                const char *value;

                strncpy(environmentVariable, currentPath + 1, environmentLength);
                environmentVariable[environmentLength] = '\0';

                value = osEnvironment(environmentVariable);
                if (value != NULL) {
                    // If the expanded value contains ':', we need to split it and add each part
                    // as a separate path entry. Otherwise, just copy it to dest.
                    const char *colonPos = strchr(value, ':');
                    if (colonPos != NULL) {
                        // Value contains ':', split it into multiple paths
                        const char *valueStart = value;
                        while (*valueStart != '\0') {
                            const char *valueEnd = strchr(valueStart, ':');
                            if (valueEnd == NULL) {
                                valueEnd = valueStart + strlen(valueStart);
                            }

                            if (valueEnd > valueStart) {
                                // Create a path entry for this part
                                char partPath[OS_MAX_PATH_LENGTH];
                                int partLen = (int)(valueEnd - valueStart);
                                strncpy(partPath, valueStart, partLen);
                                partPath[partLen] = '\0';

                                // Process this part as if it were in the original path string
                                // (it may contain more %VAR% expansions, so we need to recurse)
                                TSearchpath *partPathList = optionsGetSearchPath(partPath, NULL);

                                // Append to the current path list
                                if (partPathList != NULL) {
                                    if (lastPath == NULL) {
                                        lastPath = partPathList;
                                        newPath = partPathList;
                                    }
                                    else {
                                        lastPath->next = partPathList;
                                    }
                                    // Find the new last path
                                    while (lastPath->next != NULL)
                                        lastPath = lastPath->next;
                                }
                            }

                            if (*valueEnd == '\0') {
                                break;
                            }
                            valueStart = valueEnd + 1;
                        }
                    }
                    else {
                        // No ':' in value, just copy it directly
                        strcpy(dest, value);
                        dest += strlen(value);
                    }
                    currentPath = endOfCurrentPath + 1;
                }
                else {
                    // If this environment variable was not defined, scrap the entire
                    // path in progress b/c it will not be correct without this env variable
                    dest = tmp;
                    *dest = '\0';                                // Truncate dest path
                    currentPath = strchr(endOfCurrentPath, ':'); // Skip to next path
                    if (!currentPath) {
                        currentPath = strchr(endOfCurrentPath, '\0'); // ...or end if last path
                    }
                }
            }
            else {
                currentPath++;
            }
        }
        else if ((*currentPath == '@') || (*currentPath == '&')) {
            for (cPath = oldPath; cPath != NULL; cPath = cPath->next) {
                TSearchpath *nPath = new TSearchpath;

                nPath->directory = strdup(cPath->directory);
                nPath->next = NULL;

                if (lastPath == NULL) {
                    lastPath = nPath;
                    newPath = nPath;
                }
                else {
                    lastPath->next = nPath;
                    lastPath = nPath;
                }
            }
            currentPath++;
        }
        else {
            *dest++ = *currentPath++;
        }
    }

    optionsDeleteSearchPath(oldPath);

    return newPath;
}

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Method				:	find
// Description			:	Find the value of a particular option
// Return Value			:	-
// Comments				:
int COptions::find(const char *name, const char *category, EVariableType &type, const void *&value, int &intValue, float &) const {

    // Check the common case first
    if ((category == NULL) || (strcmp(category, RI_USER) == 0)) {
        CVariable *var;
        if (userOptions.lookup(name, var) == TRUE) {
            type = var->type;
            value = var->defaultValue;
            if (value != NULL)
                return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_LIMITS) == 0)) {
        if (strcmp(name, RI_BUCKETSIZE) == 0) {
            type = TYPE_INTEGER;
            value = &bucketWidth;
            return TRUE;
        }
        else if (strcmp(name, RI_METABUCKETS) == 0) {
            type = TYPE_INTEGER;
            value = &netXBuckets;
            return TRUE;
        }
        else if (strcmp(name, RI_GRIDSIZE) == 0) {
            type = TYPE_INTEGER;
            value = &maxGridSize;
            return TRUE;
        }
        else if (strcmp(name, RI_EYESPLITS) == 0) {
            type = TYPE_INTEGER;
            value = &maxEyeSplits;
            return TRUE;
        }
        else if (strcmp(name, RI_TEXTUREMEMORY) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = maxTextureSize / 1000;
            return TRUE;
        }
        else if (strcmp(name, RI_BRICKMEMORY) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = maxBrickSize / 1000;
            return TRUE;
        }
        else if (strcmp(name, RI_NUMTHREADS) == 0) {
            type = TYPE_INTEGER;
            value = &numThreads;
            return TRUE;
        }
        else if (strcmp(name, RI_THREADSTRIDE) == 0) {
            type = TYPE_INTEGER;
            value = &threadStride;
            return TRUE;
        }
        else if (strcmp(name, RI_GEOCACHEMEMORY) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = geoCacheMemory / 1000;
            return TRUE;
        }
        else if (strcmp(name, RI_INHERITATTRIBUTES) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & OPTIONS_FLAGS_INHERIT_ATTRIBUTES) != 0;
            return TRUE;
        }
        else if (strcmp(name, "frame") == 0) {
            type = TYPE_INTEGER;
            value = &frame;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_HIDER) == 0)) {
        if (strcmp(name, RI_JITTER) == 0) {
            type = TYPE_FLOAT;
            value = &jitter;
            return TRUE;
        }
        else if (strcmp(name, RI_EMIT) == 0) {
            type = TYPE_INTEGER;
            value = &numEmitPhotons;
            return TRUE;
        }
        else if (strcmp(name, RI_SAMPLESPECTRUM) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & OPTIONS_FLAGS_SAMPLESPECTRUM) != 0;
            return TRUE;
        }
        else if (strcmp(name, RI_SAMPLEMOTION) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & OPTIONS_FLAGS_SAMPLEMOTION) != 0;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_TRACE) == 0)) {
        if (strcmp(name, RI_MAXDEPTH) == 0) {
            type = TYPE_INTEGER;
            value = &maxRayDepth;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_STATISTICS) == 0)) {
        if (strcmp(name, RI_ENDOFFRAME) == 0) {
            type = TYPE_INTEGER;
            value = &endofframe;
            return TRUE;
        }
        else if (strcmp(name, RI_FILELOG) == 0) {
            type = TYPE_STRING;
            value = filelog;
            return TRUE;
        }
        else if (strcmp(name, RI_PROGRESS) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (flags & OPTIONS_FLAGS_PROGRESS) != 0;
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_SAMPLING) == 0)) {
        if (strcmp(name, RI_SAMPLER) == 0) {
            type = TYPE_STRING;
            value = openrender::sampling::samplerName(samplingBackend);
            return TRUE;
        }
        else if (strcmp(name, RI_SEED) == 0) {
            type = TYPE_INTEGER;
            value = NULL;
            intValue = (int)samplingSeed;
            return TRUE;
        }
    }

    // Option "arealight" (spec 057): the scene level. Only for the category itself, never for a nameless search: "mode" must keep
    // answering the other categories' modes there
    if ((category != NULL) && (strcmp(category, RI_AREALIGHT) == 0)) {
        if (strcmp(name, RI_SAMPLES) == 0) {
            type = TYPE_INTEGER;
            value = &areaLightSamples;
            return TRUE;
        }
        else if (strcmp(name, RI_MODE) == 0) {
            type = TYPE_STRING;
            value = areaLightModeName(areaLightMode);
            return value != NULL;
        }
    }

    // Option "shadingrate" (spec 054): only for the category itself, like "arealight"
    if ((category != NULL) && (strcmp(category, RI_SHADINGRATE_OPTION) == 0)) {
        if (strcmp(name, RI_CAMERAHITS) == 0) {
            type = TYPE_STRING;
            value = cameraHitShadingName(cameraHits);
            return TRUE;
        }
    }

    // Option "shade" "closuremode" (spec 035): only for the category itself; answers "color" when no statement set it
    if ((category != NULL) && (strcmp(category, RI_SHADE) == 0)) {
        if (strcmp(name, RI_CLOSUREMODE) == 0) {
            type = TYPE_STRING;
            const char *spelling = closureModeName(closureMode);
            value = spelling != NULL ? spelling : "color";
            return TRUE;
        }
        if (strcmp(name, RI_SURFACEFALLBACK) == 0) { // spec 042
            type = TYPE_STRING;
            value = surfaceFallbackName(surfaceFallback);
            return TRUE;
        }
    }

    if ((category == NULL) || (strcmp(category, RI_SHUTTER) == 0)) {
        if (strcmp(name, RI_OFFSET) == 0) {
            type = TYPE_FLOAT;
            value = &shutterOffset;
            return TRUE;
        }
    }

    return FALSE;
}
