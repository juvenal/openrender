/**
 * Project: openRender
 *
 * File: rendererContext.cpp
 *
 * Description:
 *   This file implements the functionality for rendererContext.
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
//  File				:	rendererContext.cpp
//  Classes				:	-
//  Description			:	Renderer implementation
//
////////////////////////////////////////////////////////////////////////
#include <alloca.h>
#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <string.h>
#include <vector>

#include "include/logging.hpp"

#include "blobby.h"
#include "blobbyField.h"
#include "channelRegistry.h"
#include "brickmap.h"
#include "common/algebra.h"
#include "common/containers.h"
#include "common/os.h"
#include "csgSolid.h"
#include "csgTree.h"
#include "curves.h"
#include "delayed.h"
#include "displayChannel.h"
#include "dlobject.h"
#include "common/diagnostics.h"
#include "diagnosticObserver.h"
#include "implicitSurface.h"
#include "irradianceCache.h"
#include "common/memory.h"
#include "noise.h"
#include "object.h"
#include "patches.h"
#include "photonMap.h"
#include "pl.h"
#include "points.h"
#include "polygons.h"
#include "quadrics.h"
#include "common/random.h"
#include "common/sampling.h"
#include "hiderRegistry.h"
#include "ray.h"
#include "rendererContext.h"
#include "libshader/closures/bxdfInstance.h"
#include "libshader/closures/bxdfRegistry.h"
#include "emitterRegistry.h"
#include "rendererFrame.h"
#include "imageInput.h"
#include "libshader/shading/shaderGroup.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/shadingSystem.h"
#include "searchPathResolver.h"
#include "ri.h"
#include "riCondition.h"
#include "riHooks.h"
#include "ri_config.h"
#include "rib.h"
#include "ribOut.h"
#include "proceduralModules.h"
#include "shader.h"
#include "shaderRefs.h"
#include "stateConversions.h"
#include "common/stats.h"
#include "subdivisionCreator.h"
#include "subdivisionLoop.h"
#include "texmake.h"
#include "texture.h"
#include "xform.h"

// Defined in ri.cpp — true when orender was invoked with -d
extern bool riAddFramebuffer();

// include "isfinite" macro on Windows systems
#if defined(_WINDOWS) && (!defined(isfinite))
#define isfinite(x) _finite(x)
#endif

////////////////////////////////////////////////////////////////////////////////////////////////
// The global variables are defined here
extern int ribCommandLineno;         // Defined in rib.y
extern const char *ribFile;          // Defined in rib.y
extern int ignoreCommand;            // Defined in ri.cpp

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	CRendererContext
// Description			:	Ctor
// Return Value			:
// Comments				:
CRendererContext::CRendererContext(const char *ribFile, const char *riNetString) {

    // Initiate the renderer
    CRenderer::beginRenderer(this, ribFile, riNetString);

    // Serve Geometry's host requests (spec 021)
    setGeometryHost(this);

    // Init the graphics state
    savedXforms = new CArray<CXform *>;
    savedAttributes = new CArray<CAttributes *>;
    savedOptions = new CArray<COptions *>;
    savedResources = new CArray<CResource *>;

    // Init the object stack
    instance = NULL;
    delayed = NULL;
    instanceStack = new CArray<CInstance *>;

    // Init the object instance junk
    allocatedInstances = new CArray<CInstance *>;

    // Init the CSG solid stack
    currentSolid = NULL;
    expandingOperand = FALSE;
    swallowedSolidDepth = 0;
    toleranceNoticeGiven = FALSE;
    savedSolids = new CArray<CSGTreeNode *>;

    // Allocate the initial graphics state
    currentResource = NULL;
    currentOptions = new COptions;
    currentXform = new CXform;
    currentAttributes = new CAttributes;
    currentXform->attach();
    currentAttributes->attach();

    // Some misc data used in the RI interface
    numExpectedMotions = 1;
    numMotions = 0;
    keyTimes = NULL;
    motionParameters = NULL;
    maxMotionParameters = 0;
    lastCommand = NULL;
    riExecTag = 0;
    idOrdinal = 0;
    shaderOrdinal = 0;
    pendingInstanceKey = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	~CRendererContext
// Description			:	Dtor
// Return Value			:
// Comments				:
CRendererContext::~CRendererContext() {

    // No more host requests; release what a frame left behind
    if (geometryHost() == this)
        setGeometryHost(NULL);
    endFrameResources();

    // Destroy the misc stuff
    if (keyTimes != NULL)
        delete[] keyTimes;
    if (motionParameters != NULL)
        delete[] motionParameters;

    // Ditch the instance objects created
    CInstance *cInstance;
    for (cInstance = allocatedInstances->pop(); cInstance != NULL; cInstance = allocatedInstances->pop()) {
        CObject *cObject;

        // Detach from the objects
        while ((cObject = cInstance->objects) != NULL) {
            cInstance->objects = cObject->sibling;
            cObject->detach();
        }

        // Get rid of the instance
        delete cInstance;
    }

    // Ditch the allocated instances array
    delete allocatedInstances;

    // Delete the object stack
    assert(instanceStack != NULL);
    assert(instanceStack->numItems == 0);
    delete instanceStack;

    // Delete the CSG solid stack
    assert(savedSolids != NULL);
    assert(savedSolids->numItems == 0);
    delete savedSolids;

    // Ditch the current graphics state
    assert(currentOptions != NULL);
    assert(currentXform != NULL);
    assert(currentAttributes != NULL);
    delete currentOptions;
    currentXform->detach();
    currentAttributes->detach();

    assert(savedXforms != NULL);
    assert(savedAttributes != NULL);
    assert(savedOptions != NULL);
    assert(savedResources != NULL);
    assert(savedXforms->numItems == 0);
    assert(savedAttributes->numItems == 0);
    assert(savedOptions->numItems == 0);
    assert(savedResources->numItems == 0);
    delete savedXforms;
    delete savedAttributes;
    delete savedOptions;
    delete savedResources;

    // The world's default surface: endRenderer()'s check must not see its instance (and the transform it holds) alive,
    // and the shading system it was made by goes in endRenderer() too (GitHub #295)
    worldDefaultSurface.reset();

    // Terminate the renderer
    CRenderer::endRenderer();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	getXform
// Description			:	Return the active Xform
// Return Value			:
// Comments				:
CXform *CRendererContext::getXform(int modify) {
    assert(currentXform != NULL);

    if ((modify) && (currentXform->refCount > 1)) {
        CXform *nXform = new CXform(currentXform);

        currentXform->detach();
        currentXform = nXform;

        nXform->attach();
    }

    return currentXform;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	getAttributes
// Description			:	Return the active attributes
// Return Value			:
// Comments				:
CAttributes *CRendererContext::getAttributes(int modify) {
    assert(currentAttributes != NULL);

    if ((modify) && (currentAttributes->refCount > 1)) {
        CAttributes *nAttributes = new CAttributes(currentAttributes);

        currentAttributes->detach();
        currentAttributes = nAttributes;

        nAttributes->attach();
    }

    return currentAttributes;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	getOptions
// Description			:	Return the active options
// Return Value			:
// Comments				:
COptions *CRendererContext::getOptions() {
    assert(currentOptions != NULL);

    return currentOptions;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	getBasisSteps
// Description			:	Get the active basis step sizes
// Return Value			:	-
// Comments				:
void CRendererContext::getBasisSteps(int &uStep, int &vStep) {
    CAttributes *cAttributes = getAttributes(FALSE);

    uStep = cAttributes->uStep;
    vStep = cAttributes->vStep;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	getShader
// Description			:	Create an instance of a shader
// Return Value			:
// Comments				:
CShaderInstance *CRendererContext::getShader(const char *name, int type, int np, const char **params, const void **vals) {
    if (strcmp(name, "null") == 0)
        return NULL;

    // Every binding is a group of one layer (spec 033, contracts/shader-group.md): the builder has the shading system find or load
    // the shader, type-check it, make the instance, take its key, register a light and run the bind-time init, then sets the RIB's
    // parameters; this context is the bind host and the file resolver walks the shader path. The group is its layer's instance
    const CShaderSearchPathResolver resolver(currentOptions->shaderPath);
    const openrender::shading::ShaderRequest request{name, type, currentAttributes->shaderFormat, currentOptions->defaultShaderFormat, &resolver};
    openrender::shading::ShaderGroupBuilder group(*CRenderer::shadingSystem);
    group.begin();
    group.shader(request, currentAttributes, currentXform, *this, np, params, vals);
    return group.end(); // NULL when the shader was not found or is of another type: the shading system gave the diagnostic
}

namespace {

    // Spec 034: a parameter list split into its literals and its references (contracts/reference-parameters.md "Split")
    struct SReferenceSplit {
            struct SRef {
                    std::string handle, output, parameter;
                    EVariableType type;
            };
            std::vector<const char *> tokens;
            std::vector<const void *> values;
            std::vector<SRef> references;
    };

    // `RiSurface "name"`, `RiPattern "name" "handle"`: how the diagnostics of a statement name it
    std::string statementWhere(const char *statement, const char *name, const char *handle) {
        std::string text = statement;
        text += std::string(" \"") + (name != nullptr ? name : "") + "\"";
        if (handle != nullptr)
            text += std::string(" \"") + handle + "\"";
        return text;
    }

    // The index of the first token that is a reference declaration, or -1. A statement without one is read as it always was
    int firstReferenceToken(int n, const char *tokens[]) {
        CVariable declaration;
        for (int i = 0; i < n; i++)
            if (parseReference(&declaration, tokens[i]))
                return i;
        return -1;
    }

    // Rows 1 to 5 of "Split": false (one diagnostic, the statement is refused) on the first failure. The value of a reference is one string: the RIB
    // reader checks that it was given exactly one (row 3), a caller of the C API gives a `char *` array of one
    bool splitReferences(const std::string &where, int n, const char *tokens[], const void *params[], SReferenceSplit &out) {
        for (int i = 0; i < n; i++) {
            CVariable declaration;
            if (!parseReference(&declaration, tokens[i])) {
                out.tokens.push_back(tokens[i]);
                out.values.push_back(params[i]);
                continue;
            }
            const EVariableType type = declaration.type;
            if (type != TYPE_FLOAT && type != TYPE_COLOR && type != TYPE_POINT && type != TYPE_VECTOR && type != TYPE_NORMAL && type != TYPE_MATRIX) {
                error(CODE_BADTOKEN, "%s: reference parameter \"%s\" has type %s; accepted: float, color, point, vector, normal, matrix; the statement is refused\n", where.c_str(),
                      declaration.name, openrender::shading::variableTypeName(type));
                return false;
            }
            if (declaration.numItems != 1) {
                error(CODE_BADTOKEN, "%s: reference parameter \"%s\" is an array; arrays cannot be connected; the statement is refused\n", where.c_str(), declaration.name);
                return false;
            }
            const char *value = params[i] != nullptr ? ((const char *const *)params[i])[0] : nullptr;
            const char *colon = value != nullptr ? strrchr(value, ':') : nullptr;
            if (colon == nullptr || colon == value || colon[1] == '\0') {
                error(CODE_BADTOKEN, "%s: reference parameter \"%s\": \"%s\" is not of the form handle:output; the statement is refused\n", where.c_str(), declaration.name,
                      value != nullptr ? value : "");
                return false;
            }
            out.references.push_back({std::string(value, (size_t)(colon - value)), colon + 1, declaration.name, type});
        }

        // Row 5 (O-5): a parameter given twice, as two references or as a reference and a literal. Only checked when the statement has a reference:
        // a list of literals is read as it always was (the last of two equal literals wins)
        if (!out.references.empty()) {
            std::vector<std::string> names;
            for (const SReferenceSplit::SRef &r : out.references)
                names.push_back(r.parameter);
            std::vector<std::string> literals;
            for (const char *token : out.tokens) {
                CVariable declaration;
                literals.push_back(parseVariable(&declaration, NULL, token) == TRUE && declaration.name[0] != '\0' ? declaration.name : token);
            }
            for (size_t a = 0; a < names.size(); a++) {
                bool twice = false;
                for (size_t b = a + 1; b < names.size(); b++)
                    twice = twice || names[a] == names[b];
                for (const std::string &literal : literals)
                    twice = twice || names[a] == literal;
                if (twice) {
                    error(CODE_BADTOKEN, "%s: parameter \"%s\" is given twice; the statement is refused\n", where.c_str(), names[a].c_str());
                    return false;
                }
            }
        }
        return true;
    }

    // F3 (maintainer decision): a Pattern handle must be a valid name: not empty, no white space, not a type or class keyword (a statement such as
    // `Pattern "checker" "float frequency" [8]` reaches the core with the handle "float frequency")
    bool validPatternHandle(const char *handle) {
        if (handle == nullptr || handle[0] == '\0')
            return false;
        for (const char *c = handle; *c != '\0'; ++c)
            if (isspace((unsigned char)*c))
                return false;
        static const char *const keywords[] = {"global",  "constant", "uniform", "varying", "facevarying", "vertex", "float",  "integer", "int",    "vector",
                                               "color",   "normal",   "point",   "matrix",  "mpoint",      "htpoint", "hpoint", "double",  "string", "reference"};
        for (const char *keyword : keywords)
            if (strcmp(handle, keyword) == 0)
                return false;
        return true;
    }

    // A statement that takes no reference parameter (lights, atmosphere, interior, exterior, imager): refuses one with CODE_INCAPABLE. true when it refused
    bool refuseReferences(const char *statement, const char *name, const char *noun, int n, const char *tokens[]) {
        const int i = firstReferenceToken(n, tokens);
        if (i < 0)
            return false;
        error(CODE_INCAPABLE, "%s \"%s\": parameter \"%s\" is a reference; %s %s shader takes no reference parameters (only Pattern, Bxdf, Surface and Displacement do), the statement is refused\n",
              statement, name, tokens[i], strchr("aeiou", noun[0]) != nullptr ? "an" : "a", noun);
        return true;
    }

} // namespace

CShaderInstance *CRendererContext::getShaderWithReferences(const char *statement, const char *name, const char *handle, int type, bool asNode, int n, const char **tokens,
                                                           const void **params, bool &refused) {
    refused = false;
    SReferenceSplit split;
    if (!splitReferences(statementWhere(statement, name, handle), n, tokens, params, split)) {
        refused = true;
        return NULL;
    }
    if (strcmp(name, "null") == 0 && !asNode)
        return NULL;

    const CShaderSearchPathResolver resolver(currentOptions->shaderPath);
    const openrender::shading::ShaderRequest request{name, type, currentAttributes->shaderFormat, currentOptions->defaultShaderFormat, &resolver};
    openrender::shading::ShaderGroupBuilder group(*CRenderer::shadingSystem);
    group.begin(statement, handle);
    for (const SReferenceSplit::SRef &r : split.references)
        group.connect(r.handle.c_str(), r.output.c_str(), nullptr, r.parameter.c_str(), r.type);
    const int np = (int)split.tokens.size();
    const bool bound = asNode ? group.node(request, currentAttributes, currentXform, *this, np, split.tokens.data(), split.values.data())
                              : group.shader(request, currentAttributes, currentXform, *this, np, split.tokens.data(), split.values.data());
    if (!bound) {
        refused = group.failure() == openrender::shading::ShaderGroupBuilder::Failure::Refused;
        return NULL;
    }
    return group.end();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	registerLight
// Description			:	A bound light joins the frame's light list (the shading system's bind host)
// Return Value			:	-
// Comments				:	No extra reference
void CRendererContext::registerLight(CShaderInstance *light) {
    // Add the new light into the active lights list for the frame
    CRenderer::allLights->push(light);
}

///////////////////////////////////////////////////////////////////////
// Function				:	screenArea
// Description			:	Compute the screen space area of a box
// Return Value			:	The area
// Comments				:
static float screenArea(CXform *x, const float *bmin, const float *bmax) {
    float P[8 * 3];
    float t, a;

    // Transform the points
    initv(P + 0 * 3, bmin[0], bmin[1], bmin[2]);
    mulmp(P + 0 * 3, x->from, P + 0 * 3);
    initv(P + 1 * 3, bmin[0], bmax[1], bmin[2]);
    mulmp(P + 1 * 3, x->from, P + 1 * 3);
    initv(P + 2 * 3, bmax[0], bmax[1], bmin[2]);
    mulmp(P + 2 * 3, x->from, P + 2 * 3);
    initv(P + 3 * 3, bmax[0], bmin[1], bmin[2]);
    mulmp(P + 3 * 3, x->from, P + 3 * 3);
    initv(P + 4 * 3, bmin[0], bmin[1], bmax[2]);
    mulmp(P + 4 * 3, x->from, P + 4 * 3);
    initv(P + 5 * 3, bmin[0], bmax[1], bmax[2]);
    mulmp(P + 5 * 3, x->from, P + 5 * 3);
    initv(P + 6 * 3, bmax[0], bmax[1], bmax[2]);
    mulmp(P + 6 * 3, x->from, P + 6 * 3);
    initv(P + 7 * 3, bmax[0], bmin[1], bmax[2]);
    mulmp(P + 7 * 3, x->from, P + 7 * 3);

    // Do the projection
    // camera2screen(8,P);
    camera2pixels(8, P);

    a = 0;

#define sumArea(__i1, __i2, __i3)                                                                                                   \
    if ((P[__i1 * 3 + 2] > 0) && (P[__i2 * 3 + 2] > 0) && (P[__i3 * 3 + 2] > 0)) {                                                  \
        if ((t = area(P[__i1 * 3 + 0], P[__i1 * 3 + 1], P[__i2 * 3 + 0], P[__i2 * 3 + 1], P[__i3 * 3 + 0], P[__i3 * 3 + 1])) > 0) { \
            a += t;                                                                                                                 \
        }                                                                                                                           \
    }                                                                                                                               \
    else                                                                                                                            \
        return C_INFINITY;

    sumArea(0, 3, 2);
    sumArea(0, 2, 1);
    sumArea(4, 7, 3);
    sumArea(4, 3, 0);
    sumArea(7, 6, 2);
    sumArea(7, 2, 3);
    sumArea(5, 4, 0);
    sumArea(5, 0, 1);
    sumArea(6, 5, 1);
    sumArea(6, 1, 2);
    sumArea(5, 6, 7);
    sumArea(5, 7, 4);

#undef sumArea

    return (float)(a * 0.5);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	processDelayedObject
// Description			:	Process a delayed primitive
//							i.e. : Raytrace it or add it to the graphics state
// Return Value			:
// Comments				:
void CRendererContext::processDelayedObject(CDelayedObject *cDelayed, void (*subdivisionFunction)(void *, float), void *data, const float *bmin, const float *bmax) {

    // Save the current graphics state
    CAttributes *savedAttributes = currentAttributes;
    CXform *savedXform = currentXform;

    // Overwrite the current graphics state
    delayed = cDelayed;
    currentAttributes = new CAttributes(cDelayed->attributes); // Duplicate the graphics state of the delayed object
    currentXform = new CXform(cDelayed->xform);
    currentAttributes->attach();
    currentXform->attach();

    // Execute the subdivision
    subdivisionFunction(data, screenArea(cDelayed->xform, bmin, bmax));

    // Restore the graphics state back
    currentAttributes->detach(); // Restore the graphics state of the delayed object
    currentXform->detach();
    currentAttributes = savedAttributes;
    currentXform = savedXform;
    delayed = NULL;

    // Create the hierarchy
    cDelayed->setChildren(cDelayed->children);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	processDelayedObject
// Description			:	Process a delayed primitive
//							i.e. : Raytrace it or add it to the graphics state
// Return Value			:
// Comments				:
void CRendererContext::processDelayedInstance(CDelayedInstance *cDelayed) {

    // Set the delayed object
    delayed = cDelayed;

    CAttributes *cAttributes = cDelayed->attributes;
    if (currentOptions->flags & OPTIONS_FLAGS_INHERIT_ATTRIBUTES) {
        cAttributes = getAttributes(FALSE);
    }

    // Instantiate the objects
    CObject *cObject;
    for (cObject = cDelayed->instance; cObject != NULL; cObject = cObject->sibling)
        cObject->instantiate(cAttributes, cDelayed->xform, this);

    // We're not processing a delayed object anymore
    delayed = NULL;

    // Create the hierarchy
    cDelayed->setChildren(cDelayed->children);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	expandDelayedObject
// Description			:	CGeometryHost: expand a delayed object once (spec 031); the body Geometry's
//							intersect() and dice() used to run themselves
// Return Value			:
// Comments				:	Callable from any render thread, only while object->processed is FALSE
void CRendererContext::expandDelayedObject(CDelayedObject *object) {
    osLock(CRenderer::delayedMutex);
    if (object->processed == FALSE) {
        processDelayedObject(object, object->subdivisionFunction, object->data, object->bmin, object->bmax);
        object->processed = TRUE;
    }
    osUnlock(CRenderer::delayedMutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	expandDelayedInstance
// Description			:	CGeometryHost: expand a delayed instance once (spec 031)
// Return Value			:
// Comments				:	As expandDelayedObject()
void CRendererContext::expandDelayedInstance(CDelayedInstance *instance) {
    osLock(CRenderer::delayedMutex);
    if (instance->processed == FALSE) {
        processDelayedInstance(instance);
        instance->processed = TRUE;
    }
    osUnlock(CRenderer::delayedMutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	findCoordinateSystem
// Description			:	CGeometryHost: the named coordinate system's matrices (spec 031)
// Return Value			:	FALSE if the system is unknown
// Comments				:	The static CRenderer::findCoordinateSystem stays: the core and the shading tests call it
int CRendererContext::findCoordinateSystem(const char *name, const float *&from, const float *&to, ECoordinateSystem &system) {
    return CRenderer::findCoordinateSystem(name, from, to, system);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	locateTextureFile
// Description			:	CGeometryHost: a file a primitive reads, found on the texture path (GitHub #27)
// Return Value			:	FALSE if it is not found
// Comments				:	The search the blobby repeller made itself before #27: no normalization
int CRendererContext::locateTextureFile(char *result, const char *name) {
    return CRenderer::locateFile(result, name, CRenderer::texturePath);
}

// Collects the objects an instantiate() call creates (capture() below)
class CCaptureHolder : public CObject {
    public:
        CCaptureHolder(CAttributes *a, CXform *x) : CObject(a, x) {}
        void intersect(IRayContext &, CRay *) {}
        void instantiate(CAttributes *, CXform *, IObjectSink *) const {}
};

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	capture
// Description			:	CGeometryHost: instantiate object into a holder
//							instead of the scene, and return what it created
// Return Value			:	The created objects, a sibling chain, each
//							attached once for the caller
// Comments				:	Uses the delayed-object capture target, so it is
//							serialized with delayed processing
CObject *CRendererContext::capture(const CObject *object, CAttributes *attributes, CXform *xform) {
    osLock(CRenderer::delayedMutex);

    CObject *savedDelayed = delayed;
    CInstance *savedInstance = instance;
    CSGTreeNode *savedSolid = currentSolid;
    instance = NULL;
    currentSolid = NULL;

    CCaptureHolder holder(attributes, xform);
    delayed = &holder;
    object->instantiate(attributes, xform, this);
    CObject *created = holder.children;
    holder.children = NULL;

    delayed = savedDelayed;
    instance = savedInstance;
    currentSolid = savedSolid;
    osUnlock(CRenderer::delayedMutex);

    // addObject() attached the raytraced ones: give every object one reference
    for (CObject *o = created; o != NULL; o = o->sibling)
        if (!o->raytraced())
            o->attach();
    return created;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	expand
// Description			:	CGeometryHost: run a procedural's subdivision into a
//							holder instead of the scene, with a copy of
//							`flagged` as the current attributes, and return
//							what it created
// Return Value			:	The created objects, a sibling chain, each
//							attached once for the caller
// Comments				:	Unlike processDelayedObject(), it targets a holder,
//							restores the saved state (never NULL) and builds no
//							hierarchy: the solid assigns regions first. Nested
//							procedurals are added unexpanded; the solid expands
//							them in turn.
CObject *CRendererContext::expand(const CObject *procedural, CAttributes *flagged) {
    const CDelayedObject *source = dynamic_cast<const CDelayedObject *>(procedural);
    if (source == NULL)
        return NULL;

    osLock(CRenderer::delayedMutex);

    CObject *savedDelayed = delayed;
    CInstance *savedInstance = instance;
    CSGTreeNode *savedSolid = currentSolid;
    CAttributes *savedAttributes = currentAttributes;
    CXform *savedXform = currentXform;
    const int savedExpanding = expandingOperand;
    const int savedSwallowed = swallowedSolidDepth;
    instance = NULL;
    currentSolid = NULL;
    expandingOperand = TRUE;
    swallowedSolidDepth = 0;

    CCaptureHolder holder(flagged, source->xform);
    delayed = &holder;
    currentAttributes = new CAttributes(flagged);
    currentXform = new CXform(source->xform);
    currentAttributes->attach();
    currentXform->attach();

    source->subdivisionFunction(source->data, screenArea(source->xform, source->objectBmin, source->objectBmax));

    currentAttributes->detach();
    currentXform->detach();
    CObject *created = holder.children;
    holder.children = NULL;

    delayed = savedDelayed;
    instance = savedInstance;
    currentSolid = savedSolid;
    currentAttributes = savedAttributes;
    currentXform = savedXform;
    expandingOperand = savedExpanding;
    swallowedSolidDepth = savedSwallowed;
    osUnlock(CRenderer::delayedMutex);

    // addObject() attached the raytraced ones: give every object one reference
    for (CObject *o = created; o != NULL; o = o->sibling)
        if (!o->raytraced())
            o->attach();
    return created;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	releaseAtFrameEnd / endFrameResources
// Description			:	CGeometryHost: frame-lifetime resources
// Return Value			:	-
// Comments				:
void CRendererContext::releaseAtFrameEnd(CFrameResource *resource) {
    std::lock_guard<std::mutex> lock(frameResourceMutex);
    resource->attach();
    frameResources.push_back(resource);
}

void CRendererContext::endFrameResources() {
    std::vector<CFrameResource *> pending;
    {
        std::lock_guard<std::mutex> lock(frameResourceMutex);
        pending.swap(frameResources);
    }
    for (CFrameResource *resource : pending) {
        resource->frameEnded();
        resource->detach();
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	addObject
// Description			:	Add an object into the scene
// Return Value			:
// Comments				:
void CRendererContext::addObject(CObject *o) {
    assert(currentAttributes != NULL);
    assert(o != NULL);

    // Inside a SolidBegin block emitted by a procedural operand's expansion:
    // the block was reported and its contents are discarded (spec 021)
    if (swallowedSolidDepth > 0) {
        o->attach();
        o->detach();
        return;
    }

    // Are we inside an open SolidBegin/SolidEnd block ?
    if (currentSolid != NULL) {
        noteShadingTimeObject(o); // a leaf is geometry of the frame whatever the solid makes of it (spec 054)
        o->sibling = currentSolid->leafObjects;
        currentSolid->leafObjects = o;
        return;
    }

    // Are we inside objectBegin/objectEnd ?
    if (instance != NULL) {
        o->sibling = instance->objects;
        instance->objects = o;
        return;
    }

    // Are we processing a delayed object ?
    if (delayed != NULL) {

        // Maintain the object if it is raytraced
        if (o->raytraced())
            o->attach();

        // Add the object to the hirarchy
        o->sibling = delayed->children;
        delayed->children = o;

        return;
    }

    // Make sure we don't delete the object
    o->attach();

    // The object's stable identity: mix(scope, ordinal), the scope being the
    // frame and the ordinal this object's position among the world block's
    // top-level objects (spec 039, research R3.2). Never taken from the render-time
    // creation order or from getGlobalID (FR-016).
    o->stableId = openrender::sampling::detail::mix(
        openrender::sampling::detail::mix(0x5C09E1Dull, static_cast<uint32_t>(currentOptions->frame)), idOrdinal++);

    // Are we in the world block ?
    if (CRenderer::world != NULL) {

        // What the frame's "static for shading" decision (spec 054) needs to know about this object, before the camera motion below
        // gives a static object a transform chain of its own
        noteShadingTimeObject(o);

        // An object created in an area light's scope is a root of that light's emitters (spec 057, FR-002): RIB order, and
        // only here: the contents of object definitions, solids and delayed expansions reach the set through their root
        if (o->attributes->areaLight != nullptr) {
            CEmitterRegistry *emitters = frameEmitters();
            if (emitters != NULL)
                emitters->record(o);
        }

        // Apply camera motion blur to static objects when the camera is moving.
        // We clone o->xform so the shared currentXform->next stays NULL and
        // subsequent geometry objects are not contaminated.
        if (CRenderer::cameraHasMotion && (o->xform->next == NULL)) {
            CXform *privXform = new CXform(o->xform); // deep-copies from/to, next=NULL
            o->xform->detach();
            o->xform = privXform;
            privXform->attach();

            privXform->next = new CXform();
            // next_from = fromWorld1 * toWorld * xform->from
            //   = local->world->camera(t=1): object at camera position at shutter close
            mulmm(privXform->next->from, CRenderer::fromWorld1, CRenderer::toWorld, privXform->from);
            // next_to = xform->to * fromWorld * toWorld1  (inverse of next_from)
            mulmm(privXform->next->to, privXform->to, CRenderer::fromWorld, CRenderer::toWorld1);
            privXform->next->flip = privXform->flip;
            privXform->cameraMotion = true; // mark so transform() uses SLERP for rotation

            // Expand the bounding box to cover the t=1 camera-space position.
            // relMotion maps t=0 camera-space points into t=1 camera-space.
            matrix relMotion;
            mulmm(relMotion, CRenderer::fromWorld1, CRenderer::toWorld);
            vector corners[8], vtmp;
            initv(vtmp, o->bmin[0], o->bmin[1], o->bmin[2]);
            mulmp(corners[0], relMotion, vtmp);
            initv(vtmp, o->bmin[0], o->bmin[1], o->bmax[2]);
            mulmp(corners[1], relMotion, vtmp);
            initv(vtmp, o->bmin[0], o->bmax[1], o->bmax[2]);
            mulmp(corners[2], relMotion, vtmp);
            initv(vtmp, o->bmin[0], o->bmax[1], o->bmin[2]);
            mulmp(corners[3], relMotion, vtmp);
            initv(vtmp, o->bmax[0], o->bmin[1], o->bmin[2]);
            mulmp(corners[4], relMotion, vtmp);
            initv(vtmp, o->bmax[0], o->bmin[1], o->bmax[2]);
            mulmp(corners[5], relMotion, vtmp);
            initv(vtmp, o->bmax[0], o->bmax[1], o->bmax[2]);
            mulmp(corners[6], relMotion, vtmp);
            initv(vtmp, o->bmax[0], o->bmax[1], o->bmin[2]);
            mulmp(corners[7], relMotion, vtmp);
            for (int ci = 0; ci < 8; ci++)
                addBox(o->bmin, o->bmax, corners[ci]);

            // For camera rotation, the arc between t=0 and t=1 can reach positions
            // well outside the chord-based bounding box. Sample the arc at several
            // intermediate times and expand the bbox to cover the full rotation sweep.
            if (CRenderer::cameraHasRotation) {
                static const float kArcTimes[] = {0.25f, 0.5f, 0.75f};
                const float identQ[4] = {0.0f, 0.0f, 0.0f, 1.0f};
                for (int ti = 0; ti < 3; ti++) {
                    const float jt = kArcTimes[ti];
                    quaternion Rjt;
                    slerpq(Rjt, identQ, CRenderer::relRotQ, jt);
                    matrix Mjt;
                    qtoR(Mjt, Rjt);
                    Mjt[element(0, 3)] = jt * CRenderer::relTrans[0];
                    Mjt[element(1, 3)] = jt * CRenderer::relTrans[1];
                    Mjt[element(2, 3)] = jt * CRenderer::relTrans[2];
                    initv(vtmp, o->bmin[0], o->bmin[1], o->bmin[2]);
                    mulmp(corners[0], Mjt, vtmp);
                    initv(vtmp, o->bmin[0], o->bmin[1], o->bmax[2]);
                    mulmp(corners[1], Mjt, vtmp);
                    initv(vtmp, o->bmin[0], o->bmax[1], o->bmax[2]);
                    mulmp(corners[2], Mjt, vtmp);
                    initv(vtmp, o->bmin[0], o->bmax[1], o->bmin[2]);
                    mulmp(corners[3], Mjt, vtmp);
                    initv(vtmp, o->bmax[0], o->bmin[1], o->bmin[2]);
                    mulmp(corners[4], Mjt, vtmp);
                    initv(vtmp, o->bmax[0], o->bmin[1], o->bmax[2]);
                    mulmp(corners[5], Mjt, vtmp);
                    initv(vtmp, o->bmax[0], o->bmax[1], o->bmax[2]);
                    mulmp(corners[6], Mjt, vtmp);
                    initv(vtmp, o->bmax[0], o->bmax[1], o->bmin[2]);
                    mulmp(corners[7], Mjt, vtmp);
                    for (int ci = 0; ci < 8; ci++)
                        addBox(o->bmin, o->bmax, corners[ci]);
                }
            }
        }

        // Render the object
        CRenderer::render(o);
    }

    // Processing is done
    o->detach();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	addInstance
// Description			:	Add an instance of a compound object
// Return Value			:
// Comments				:
void CRendererContext::addInstance(const void *d) {
    const CInstance *cInstance = (const CInstance *)d;
    if (cInstance->objects != NULL) {
        CXform *cXform = getXform(FALSE);
        CAttributes *cAttributes = getAttributes(FALSE);

        // Instanciate the instance
        addObject(new CDelayedInstance(cAttributes, cXform, cInstance->objects));
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	addMotion
// Description			:	Make sure the command is good to go
// Return Value			:	The processing type (see below)
// Comments				:
//	0	-	skip
//	1	-	process single
//	2	-	process double
int CRendererContext::addMotion(float *parameters, int parameterSize, const char *name, float *&p0, float *&p1) {
    if (numExpectedMotions == 1) {
        p0 = parameters;
        return 1;
    }

    // Make sure we have enough memory to hold motion parameters
    if ((parameterSize * numExpectedMotions) > maxMotionParameters) {
        if (motionParameters != NULL)
            delete[] motionParameters;

        maxMotionParameters = parameterSize * numExpectedMotions;
        motionParameters = new float[maxMotionParameters];
    }

    // Sanity check
    if (numMotions == 0) {
        lastCommand = name;
    }
    else {
        if (numMotions >= numExpectedMotions) {
            error(CODE_NESTING, "%s: Too many motions in motion block\n", name);
            return 0;
        }

        if (lastCommand != name) {
            error(CODE_NESTING, "%s: Different commands in motion block\n", name);
            return 0;
        }
    }

    memcpy(motionParameters + parameterSize * numMotions, parameters, parameterSize * sizeof(float));
    numMotions++;

    if (numExpectedMotions == numMotions) {
        int i;

        p0 = motionParameters;
        p1 = &motionParameters[parameterSize * (numMotions - 1)];

        // Interpolate the motion parameters between the shutter open and shutter close
        for (i = 0; i < parameterSize; i++) {
            float s, e, d;

            d = (p1[i] - p0[i]) / (keyTimes[numMotions - 1] - keyTimes[0]);
            s = p0[i] + (currentOptions->shutterOpen - keyTimes[0]) * d;
            e = p1[i] + (currentOptions->shutterClose - keyTimes[numMotions - 1]) * d;
            p0[i] = s;
            p1[i] = e;
        }

        return 2;
    }

    return 0;
}

////////////////////////////////////////////////////////////////////////////////
// Some misc macros used to manage the graphics state
////////////////////////////////////////////////////////////////////////////////
#define xformBegin()                         \
    savedXforms->push(currentXform);         \
    currentXform = new CXform(currentXform); \
    currentXform->attach();

#define xformEnd()                                         \
    {                                                      \
        int oflip = currentXform->flip;                    \
        currentXform->detach();                            \
        currentXform = savedXforms->pop();                 \
        if (oflip != currentXform->flip) {                 \
            CAttributes *attributes = getAttributes(TRUE); \
            attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;  \
        }                                                  \
    }

#define attributeBegin()                                    \
    savedAttributes->push(currentAttributes);               \
    currentAttributes = new CAttributes(currentAttributes); \
    currentAttributes->attach();

#define attributeEnd()           \
    currentAttributes->detach(); \
    currentAttributes = savedAttributes->pop();

#define optionBegin()                   \
    savedOptions->push(currentOptions); \
    currentOptions = new COptions(currentOptions);

#define optionEnd()        \
    delete currentOptions; \
    currentOptions = savedOptions->pop();

#define getOptions(a) currentOptions

#define checkGeometryOrDiscard()                               \
    if (attributes->flags & ATTRIBUTES_FLAGS_DISCARD_GEOMETRY) \
        return;

////////////////////////////////////////////////////////////////////////////////
//	Renderer Interface
////////////////////////////////////////////////////////////////////////////////
void CRendererContext::RiDeclare(const char *name, const char *declaration) {
    CRenderer::declareVariable(name, declaration);
}

// FrameBegin - End stuff
void CRendererContext::RiFrameBegin(int number) {
    COptions *options;

    optionBegin();
    attributeBegin();
    xformBegin();

    options = getOptions(TRUE);
    options->frame = number;

    // Shader instances are numbered from the start of each frame (spec 039, T103): a frame's
    // instance keys, and with them its draws, do not depend on the frames rendered before it,
    // so `orender -f 2` renders frame 2 exactly as the full sequence does
    shaderOrdinal = 0;

    stats.sequenceNumber++;
}

void CRendererContext::RiFrameEnd(void) {

    xformEnd();
    attributeEnd();
    optionEnd();
}

// WorldBegin - End stuff
void CRendererContext::RiWorldBegin(void) {
    inWorld = true;
    idOrdinal = 0; // top-level objects are numbered from the start of each world block
    // A RIB without frames numbers its shader instances per world block (RiFrameBegin does it per frame)
    if (currentOptions->frame < 0)
        shaderOrdinal = 0;
    toleranceNoticeGiven = FALSE; // FR-023: one tessellation-tolerance notice per frame
    // If -d flag given, add framebuffer display on top of whatever the RIB defined.
    // Must run before optionBegin() snapshots currentOptions into a new copy.
    if (riAddFramebuffer()) {
        // If the RIB already declares its own framebuffer Display, adding a second
        // one would open a second concurrent IPC connection that orender-fb's
        // single-session accept loop can't service until the first disconnects,
        // deadlocking the render. Skip in that case.
        bool hasFramebufferDisplay = false;
        for (COptions::CDisplay *d = currentOptions->displays; d != NULL; d = d->next) {
            if (strcmp(d->outDevice, RI_FRAMEBUFFER) == 0) {
                hasFramebufferDisplay = true;
                break;
            }
        }

        if (hasFramebufferDisplay) {
            // Nothing to do: the RIB's own framebuffer Display already covers -d.
        }
        else if (currentOptions->displays == NULL) {
            // No Display entry at all: fall back to the canonical default name.
            RiDisplayV("ri.tif", RI_FILE, RI_RGBA, 0, NULL, NULL);
            RiDisplayV("+ri.tif", RI_FRAMEBUFFER, RI_RGB, 0, NULL, NULL);
        }
        else {
            // Mirror the first-declared Display entry's name onto the
            // framebuffer window. options->displays is prepended (LIFO), so
            // the first-declared entry is the tail of the list.
            COptions::CDisplay *firstDisplay = currentOptions->displays;
            while (firstDisplay->next != NULL)
                firstDisplay = firstDisplay->next;
            char fbName[OS_MAX_PATH_LENGTH];
            snprintf(fbName, sizeof(fbName), "+%s", firstDisplay->outName);
            RiDisplayV(fbName, RI_FRAMEBUFFER, RI_RGB, 0, NULL, NULL);
        }
    }

    optionBegin();
    attributeBegin();
    xformBegin();

    ///////////////////////////////////////////////////////////////////////////////////////////////////////
    //		The frame initialization
    assert(currentOptions != NULL);

    // Init the stats
    stats.progress = 0;
    stats.resetCsg(); // Per-frame CSG counters (spec 021): reset() runs only once per RiBegin

    // Define the world coordinate system
    CRenderer::defineCoordinateSystem(coordinateWorldSystem, currentXform->from, currentXform->to, COORDINATE_WORLD);

    // Auto-bind defaultsurface when no Surface statement was given (PRMan/BMRT compatible)
    worldDefaultSurface.reset(); // spec 035 (A'): only a defaultsurface that setDefaultSurface() binds below is ever a Bxdf's substitute, never a user Surface
    if (!currentAttributes->surface()) {
        CShaderInstance *cShader = getShader(RI_DEFAULTSURFACE, SL_SURFACE, 0, NULL, NULL);
        if (cShader != NULL) {
            CAttributes *attrs = getAttributes(TRUE);
            // Spec 035 (B2): a Bxdf bound before WorldBegin takes the defaultsurface now, BEFORE setDefaultSurface(): its checkParameters() stores
            // usedParameters, usedShaderParameters() reads the substitute of a Bxdf-governed attributes object and shade() reads the stored value,
            // so the substitute must already be set or the defaultsurface would render without the parameters it needs (R1).
            worldDefaultSurface = ShaderGroupRef::retain(cShader);
            if (openrender::shading::CBxdfInstance *earlier = openrender::shading::bxdfInstanceOf(attrs->bxdf()))
                if (!earlier->substituteSurface)
                    earlier->substituteSurface = worldDefaultSurface;
            attrs->setDefaultSurface(ShaderGroupRef::adopt(cShader));
        }
    }

    // Auto-bind defaultlight when no LightSource statement was given
    if (currentAttributes->lightSources == NULL) {
        CShaderInstance *cShader = getShader(RI_DEFAULTLIGHT, SL_LIGHTSOURCE, 0, NULL, NULL);
        if (cShader != NULL) {
            CAttributes *attrs = getAttributes(TRUE);
            attrs->addLight(cShader);
        }
    }

    // Start the renderer. beginFrame() captures camera motion from currentXform->next
    // (fromWorld1/toWorld1) before we discard the motion chain below.
    log_debug("RiWorldBegin: calling beginFrame");
    CRenderer::beginFrame(currentOptions, currentAttributes, currentXform);
    log_debug("RiWorldBegin: beginFrame returned, hiderFlags={}", CRenderer::hiderFlags.load());

    // Spec 042 (FR-050, R5): the frame consumer is installed by beginFrame() (the integrator instance exists only from there), and it adds Cs and Os to the parameters of a Bxdf
    // bound before WorldBegin, so the current attributes' usedParameters are recomputed once, before the world block's first object; with none installed nothing is called
    // and the 035 bits stand
    if (CShadingContext::frameClosureConsumer() != nullptr)
        getAttributes(TRUE)->checkParameters();

    // Clear any camera-motion chain deep-copied by xformBegin().
    // Pre-world MotionBegin defines CAMERA motion, now captured in fromWorld1/toWorld1.
    // Geometry inside WorldBegin must start from a clean (non-moving) transform.
    if (currentXform->next != NULL) {
        delete currentXform->next;
        currentXform->next = NULL;
    }

    // Update the sequence number
    stats.runningSequenceNumber++;
}

void CRendererContext::RiWorldEnd(void) {
    inWorld = false;
    ////////////////////////////////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //
    //
    //
    //
    //	This call causes the rendering to happen
    //
    //
    //
    //
    //
    /////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Do the thing baby

    // Render the frame
    CRenderer::renderFrame();

    // Cleanup the frame
    CRenderer::endFrame();

    // Restore the graphics state
    xformEnd();
    attributeEnd();
    optionEnd();
}

void CRendererContext::RiFormat(int xres, int yres, float aspect) {
    COptions *options;

    if ((xres <= 0) || (yres <= 0)) {
        error(CODE_RANGE, "Resolution too small (%dx%d)\n", xres, yres);
        return;
    }

    options = getOptions(TRUE);
    options->xres = xres;
    options->yres = yres;
    if (aspect > 0) {
        options->pixelAR = aspect;
    }
    options->flags |= OPTIONS_FLAGS_CUSTOM_RESOLUTION;
}

void CRendererContext::RiFrameAspectRatio(float aspect) {
    COptions *options;

    if (aspect == 0) {
        error(CODE_RANGE, "Invalid frame aspect ratio: %f\n", aspect);
        return;
    }

    options = getOptions(TRUE);
    options->frameAR = aspect;
    options->flags |= OPTIONS_FLAGS_CUSTOM_FRAMEAR;
}

void CRendererContext::RiScreenWindow(float left, float right, float bot, float top) {
    COptions *options;

    options = getOptions(TRUE);
    options->screenLeft = left;
    options->screenRight = right;
    options->screenTop = top;
    options->screenBottom = bot;
    options->flags |= OPTIONS_FLAGS_CUSTOM_SCREENWINDOW;
}

void CRendererContext::RiCropWindow(float xmin, float xmax, float ymin, float ymax) {
    COptions *options;

    if ((xmin < 0) || (xmin > 1) || (ymin < 0) || (ymax > 1) || (xmax <= xmin) || (ymax <= ymin)) {
        error(CODE_RANGE, "Invalid crop window boundary: (%.3f,%.3f,%.3f,%.3f)\n", xmin, xmax, ymin, ymax);
        return;
    }

    options = getOptions(TRUE);
    options->cropLeft = xmin;
    options->cropRight = xmax;
    options->cropTop = ymin;
    options->cropBottom = ymax;
}

void CRendererContext::RiProjectionV(const char *name, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    options = getOptions(TRUE);

    if (strcmp(name, RI_PERSPECTIVE) == 0) {
        int i;
        options->projection = OPTIONS_PROJECTION_PERSPECTIVE;
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_FOV) == 0)
                options->fov = ((float **)params)[i][0];
            else
                error(CODE_BADTOKEN, "Invalid perspective projection parameter: %s\n", tokens[i]);
        }
    }
    else if (strcmp(name, RI_ORTHOGRAPHIC) == 0) {
        int i;
        options->projection = OPTIONS_PROJECTION_ORTHOGRAPHIC;
        for (i = 0; i < n; i++) {
            error(CODE_BADTOKEN, "Invalid orthographic projection parameter: %s\n", tokens[i]);
        }
    }
    else {
        error(CODE_BADTOKEN, "Invalid projection type: %s\n", name);
    }
}

void CRendererContext::RiClipping(float hither, float yon) {
    COptions *options;

    if ((yon < hither) || (hither < 0) || (yon < 0)) {
        error(CODE_RANGE, "Invalid clipping boundary: (%.3f,%.3f)\n", hither, yon);
        return;
    }

    options = getOptions(TRUE);
    if (C_EPSILON > hither) {
        options->clipMin = C_EPSILON;
    }
    else {
        options->clipMin = hither;
    }
    options->clipMax = yon;
    options->flags |= OPTIONS_FLAGS_CUSTOM_CLIPPING;
}

void CRendererContext::RiClippingPlane(float x, float y, float z, float nx, float ny, float nz) {
    COptions *options;
    CXform *xform;
    COptions::CClipPlane *newPlane;
    vector p, n, tmp;

    options = getOptions(TRUE);
    xform = getXform(FALSE);
    newPlane = new COptions::CClipPlane;

    initv(tmp, x, y, z);
    mulmp(p, xform->from, tmp);

    initv(tmp, nx, ny, nz);
    mulmn(n, xform->to, tmp);

    movvv(newPlane->normal, n);
    newPlane->d = -dotvv(n, p);

    newPlane->next = options->clipPlanes;
    options->clipPlanes = newPlane;
}

void CRendererContext::RiDepthOfField(float fstop, float focallength, float focaldistance) {
    COptions *options;

    if (fstop < 0) {
        error(CODE_RANGE, "Invalid fstop: %f\n", fstop);
        return;
    }

    if (focallength < 0) {
        error(CODE_RANGE, "Invalid focal length: %f\n", focallength);
        return;
    }

    if (focaldistance < 0) {
        error(CODE_RANGE, "Invalid focal distance: %f\n", focaldistance);
        return;
    }

    options = getOptions(TRUE);
    options->fstop = fstop;
    options->focallength = focallength;
    options->focaldistance = focaldistance;
}

void CRendererContext::RiShutter(float smin, float smax) {
    COptions *options;

    if (smax < smin) {
        error(CODE_RANGE, "Invalid shutter interval: [%f %f]\n", smin, smax);
        return;
    }

    options = getOptions(TRUE);
    options->shutterOpen = smin + options->shutterOffset;
    options->shutterClose = smax + options->shutterOffset;
}

void CRendererContext::RiPixelVariance(float variation) {
    COptions *options;

    options = getOptions(TRUE);
    options->pixelVariance = variation;
}

void CRendererContext::RiPixelSamples(float xsamples, float ysamples) {
    COptions *options;

    if ((xsamples < 1) || (ysamples < 1)) {
        error(CODE_RANGE, "Invalid pixel samples: (%f,%f)\n", xsamples, ysamples);
        return;
    }

    options = getOptions(TRUE);
    options->pixelXsamples = (int)xsamples;
    options->pixelYsamples = (int)ysamples;
}

void CRendererContext::RiPixelFilter(float (*function)(float, float, float, float), float xwidth, float ywidth) {
    COptions *options;

    if ((xwidth < 0) || (ywidth < 0)) {
        warning(CODE_RANGE, "Invalid filter dimensions: (%f,%f)\n", xwidth, ywidth);
        return;
    }

    if ((xwidth < 1) || (ywidth < 1)) {
        warning(CODE_RANGE, "Filter width less than a pixel: (%f,%f)\n", xwidth, ywidth);
    }

    options = getOptions(TRUE);
    options->pixelFilter = function;
    options->pixelFilterWidth = xwidth;
    options->pixelFilterHeight = ywidth;
}

void CRendererContext::RiExposure(float gain, float gamma) {
    COptions *options;

    if (gamma <= C_EPSILON) {
        error(CODE_RANGE, "Invalid gamma: %f\n", gamma);
        return;
    }

    if (gain <= C_EPSILON) {
        error(CODE_RANGE, "Invalid gain: %f\n", gain);
        return;
    }

    options = getOptions(TRUE);
    options->gamma = gamma;
    options->gain = gain;
}

void CRendererContext::RiImagerV(const char *name, int n, const char *tokens[], const void *params[]) {
    if (inWorld) {
        warning(CODE_NOTOPTIONS, "Imager \"%s\" specified after WorldBegin; ignored\n", name);
        log_warn("RiImager '{}' called after WorldBegin, ignored", name);
        return;
    }

    log_info("RiImager: loading shader '{}'", name);

    if (refuseReferences("RiImager", name, "imager", n, tokens))
        return;

    COptions *options = getOptions(TRUE);
    CShaderInstance *s = getShader(name, SL_IMAGER, n, tokens, params);

    if (s == nullptr) {
        log_error("RiImager: shader '{}' not found; no imager will be applied", name);
        return;
    }

    options->imager = ShaderGroupRef::adopt(s);
    log_debug("RiImager: shader '{}' stored in options", name);
}

void CRendererContext::RiQuantize(const char *type, int one, int qmin, int qmax, float ampl) {
    COptions *options;

    options = getOptions(TRUE);

    if (strcmp(type, RI_RGBA) == 0) {
        options->colorQuantizer[0] = 0;
        options->colorQuantizer[1] = (float)one;
        options->colorQuantizer[2] = (float)qmin;
        options->colorQuantizer[3] = (float)qmax;
        options->colorQuantizer[4] = (float)ampl;
    }
    else if (strcmp(type, RI_Z) == 0) {
        options->depthQuantizer[0] = 0;
        options->depthQuantizer[1] = (float)one;
        options->depthQuantizer[2] = (float)qmin;
        options->depthQuantizer[3] = (float)qmax;
        options->depthQuantizer[4] = (float)ampl;
    }
    else if (strcmp(type, RI_CUSTOM) == 0) {
        COptions::CDisplay *cDisplay = options->displays;
        if (cDisplay != NULL) {
            cDisplay->quantizer[0] = 0;
            cDisplay->quantizer[1] = (float)one;
            cDisplay->quantizer[2] = (float)qmin;
            cDisplay->quantizer[3] = (float)qmax;
            cDisplay->quantizer[4] = (float)ampl;
        }
    }
    else {
        error(CODE_BADTOKEN, "Unknown quantizer type: %s\n", type);
    }
}

void CRendererContext::RiDisplayV(const char *name, const char *type, const char *mode, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (strcmp(mode, RI_RGBZ) == 0) {
        char tmp[OS_MAX_PATH_LENGTH];
        char *extensionPos;

        strcpy(tmp, name);
        if ((extensionPos = strchr(tmp, '.')) != NULL) {
            snprintf(extensionPos, 3, "_z");
            strcat(tmp, strchr(name, '.'));
        }
        else {
            strcat(tmp, "_z");
        }

        RiDisplayV(name, type, RI_RGB, n, tokens, params);
        RiDisplayV(tmp, type, RI_Z, n, tokens, params);
        return;
    }
    else if (strcmp(mode, RI_RGBAZ) == 0) {
        char tmp[OS_MAX_PATH_LENGTH];
        char *extensionPos;

        strcpy(tmp, name);
        if ((extensionPos = strchr(tmp, '.')) != NULL) {
            snprintf(extensionPos, 3, "_z");
            strcat(tmp, strchr(name, '.'));
        }
        else {
            strcat(tmp, "_z");
        }

        RiDisplayV(name, type, RI_RGBA, n, tokens, params);
        RiDisplayV(tmp, type, RI_Z, n, tokens, params);
        return;
    }

    options = getOptions(TRUE);
    if (name[0] == '+') {
        name++;
    }
    else {
        // Ditch the previously assigned junk
        if (options->displays != NULL) {
            COptions::CDisplay *cDisplay, *nDisplay;

            for (cDisplay = options->displays; cDisplay != NULL;) {
                nDisplay = cDisplay->next;
                delete cDisplay;
                cDisplay = nDisplay;
            }
            options->displays = NULL;
        }
    }

    COptions::CDisplay *cDisplay = new COptions::CDisplay;
    cDisplay->outDevice = strdup(type);
    cDisplay->outName = strdup(name);
    cDisplay->outSamples = strdup(mode);
    cDisplay->next = options->displays;
    options->displays = cDisplay;

    if (n > 0) {
        int i, j;

        cDisplay->numParameters = n;
        cDisplay->parameters = new COptions::CDisplay::TDisplayParameter[n];

        for (j = 0, i = 0; i < n; i++) {
            CVariable *cVar;
            CVariable tVar;

            cVar = CRenderer::retrieveVariable(tokens[i]);
            if (cVar == NULL)
                if (parseVariable(&tVar, NULL, tokens[i]) == TRUE) {
                    cVar = &tVar;
                }

            if (cVar != NULL) {
                cDisplay->parameters[j].name = strdup(cVar->name);
                cDisplay->parameters[j].numItems = cVar->numItems;
                switch (cVar->type) {
                    case TYPE_FLOAT:
                        cDisplay->parameters[j].type = EDisplayParameterType::Float;
                        cDisplay->parameters[j].data = new float[cVar->numItems];
                        memcpy(cDisplay->parameters[j].data, params[i], cVar->numItems * sizeof(float));
                        break;
                    case TYPE_COLOR:
                    case TYPE_VECTOR:
                    case TYPE_NORMAL:
                    case TYPE_POINT:
                        cDisplay->parameters[j].type = EDisplayParameterType::Vector;
                        cDisplay->parameters[j].data = new float[cVar->numItems * 3];
                        memcpy(cDisplay->parameters[j].data, params[i], cVar->numItems * sizeof(float) * 3);
                        break;
                    case TYPE_MATRIX:
                        cDisplay->parameters[j].type = EDisplayParameterType::Matrix;
                        cDisplay->parameters[j].data = new float[cVar->numItems * 16];
                        memcpy(cDisplay->parameters[j].data, params[i], cVar->numItems * sizeof(float) * 16);
                        break;
                    case TYPE_QUAD:
                    case TYPE_MPOINT:
                    case TYPE_DOUBLE:
                        // No display driver consumes any of these: drop the entry (FR-040). j is not advanced,
                        // so the stored count covers only initialized entries.
                        warning(CODE_BADTOKEN, "Display parameter \"%s\": type not supported by display drivers, ignored\n", cDisplay->parameters[j].name);
                        free(cDisplay->parameters[j].name);
                        cDisplay->parameters[j].name = NULL;
                        continue;
                    case TYPE_STRING:
                        cDisplay->parameters[j].type = EDisplayParameterType::String;
                        cDisplay->parameters[j].data = strdup(((char **)params[i])[0]);
                        break;
                    case TYPE_INTEGER:
                    {
                        int k;
                        float *src;
                        int *dst;
                        cDisplay->parameters[j].type = EDisplayParameterType::Integer;
                        cDisplay->parameters[j].data = new int[cVar->numItems];
                        dst = (int *)cDisplay->parameters[j].data;
                        src = (float *)params[i];
                        for (k = 0; k < cVar->numItems; k++)
                            *dst++ = (int)*src++;
                    } break;
                }
                j++;
            }
            else {
                error(CODE_BADTOKEN, "Display parameter \"%s\" not defined\n", tokens[i]);
            }
        }
        cDisplay->numParameters = j;
    }
}

void CRendererContext::RiCustomDisplayV(const char *name, RtToken mode, RtDisplayStartFunction startFunction, RtDisplayDataFunction dataFunction, RtDisplayFinishFunction finishFunction, RtInt, RtToken[], RtPointer[]) {
    // Partial: custom display registered; inline parameters (n/tokens/params) are not processed.
    COptions *options = getOptions(TRUE);
    COptions::CDisplay *cDisplay = new COptions::CDisplay;
    cDisplay->outDevice = strdup("custom");
    cDisplay->outName = strdup(name);
    cDisplay->outSamples = strdup(mode);
    cDisplay->next = options->displays;
    cDisplay->startFunction = startFunction;
    cDisplay->dataFunction = dataFunction;
    cDisplay->finishFunction = finishFunction;
    options->displays = cDisplay;
}

void CRendererContext::RiDisplayChannelV(const char *channel, int n, const char *tokens[], const void *params[]) {
    int i;

    CDisplayChannel *nChannel = channelRegistry()->declare(channel);

    if (nChannel != NULL) {
        for (i = 0; i < n; i++) {
            CVariable *cVar;
            CVariable tVar;

            cVar = CRenderer::retrieveVariable(tokens[i]);
            if (cVar == NULL)
                if (parseVariable(&tVar, NULL, tokens[i]) == TRUE) {
                    cVar = &tVar;
                }

            if (cVar != NULL) {
                if (strcmp(cVar->name, "fill") == 0) {
                    if ((cVar->numFloats == nChannel->numSamples) &&
                        (cVar->type == nChannel->variable->type)) {
                        nChannel->fill = new float[nChannel->numSamples];
                        memcpy(nChannel->fill, params[i], nChannel->numSamples * sizeof(float));
                    }
                    else {
                        error(CODE_BADTOKEN, "Invalid number of items for fill\n");
                    }
                }
                else if (strcmp(cVar->name, "matte") == 0) {
                    if (cVar->type == TYPE_INTEGER) {
                        nChannel->matteMode = (int)((float *)params[i])[0];
                    }
                    else {
                        error(CODE_BADTOKEN, "Invalid type for AOV matte mode\n");
                    }
                }
                else if (strcmp(cVar->name, "filter") == 0) {
                    if (cVar->type == TYPE_STRING) {
                        const char *filt = ((char **)params[i])[0];
                        nChannel->filterType = CRenderer::getAOVFilter(filt);
                    }
                    else {
                        error(CODE_BADTOKEN, "Invalid type for AOV filter mode\n");
                    }
                }
                else if (strcmp(cVar->name, "quantize") == 0) {
                    // intentionally empty for compatibility
                    warning(CODE_UNIMPLEMENT, "Display channel parameter \"%s\" is not currently supported\n", cVar->name);
                }
                else if (strcmp(cVar->name, "dither") == 0) {
                    // intentionally empty for compatibility
                    warning(CODE_UNIMPLEMENT, "Display channel parameter \"%s\" is not currently supported\n", cVar->name);
                }
                else {
                    error(CODE_BADTOKEN, "Invalid display channel parameter: %s\n", tokens[i]);
                }
            }
            else {
                error(CODE_BADTOKEN, "Display channel parameter \"%s\" not defined\n", tokens[i]);
            }
        }
    }
}

void CRendererContext::RiHiderV(const char *type, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    options = getOptions(TRUE);

    if (options->hider != NULL)
        free(options->hider);

    // Resolved at statement time through the registry (spec 030): a registered name is stored as written, an alias is
    // stored as its target's name, a deprecated alias reports its own warning (once per statement), and an unknown name is
    // stored unchanged and diagnosed when the frame begins
    const CHiderRegistry::SLookup found = hiderRegistry().find(type);
    if (found.table != NULL) {
        options->hider = strdup(found.table->name);
        if (found.alias != NULL && found.alias->deprecationWarning != NULL)
            warning(CODE_BADTOKEN, "%s\n", found.alias->deprecationWarning);
    }
    else
        options->hider = strdup(type);

    if (n > 0) {
        CRendererContext::RiOptionV(RI_HIDER, n, tokens, params);
    }
}

///////////////////////////////////////////////////////////////////////
// Method				:	RiIntegratorV
// Description			:	The Integrator statement (spec 030, contracts/ri-integrator.md)
// Comments				:	Stores the name and the parameter list; neither is validated against the registry here, the
//							frame resolves the name like it resolves the hider's. The parameters are normalised once, at
//							statement time, into the data shape COptions::CTypedParameter documents (the values arrive
//							as the RI convention has them: an integer parameter as ints, converted by the RIB parser). The last statement wins: the name, the
//							handle and the list are replaced together.
void CRendererContext::RiIntegratorV(const char *name, int n, const char *tokens[], const void *params[]) {
    if (name == NULL || name[0] == '\0') {
        error(CODE_BADTOKEN, "Integrator name missing\n");
        return;
    }

    COptions::CTypedParameter *list = n > 0 ? new COptions::CTypedParameter[n] : NULL;
    int numList = 0;
    char *handle = NULL;

    for (int i = 0; i < n; i++) {
        CVariable *cVar;
        CVariable tVar;

        cVar = CRenderer::retrieveVariable(tokens[i]);
        if (cVar == NULL)
            if (parseVariable(&tVar, NULL, tokens[i]) == TRUE)
                cVar = &tVar;

        if (cVar == NULL) {
            error(CODE_BADTOKEN, "Integrator parameter \"%s\" not defined\n", tokens[i]);
            continue;
        }

        // The reserved string parameter "handle" is stored apart and is not a parameter of the integrator.
        if (strcmp(cVar->name, RI_HANDLE) == 0) {
            if (cVar->type != TYPE_STRING) {
                error(CODE_BADTOKEN, "Integrator parameter \"handle\" must be a string\n");
            }
            else {
                if (handle != NULL)
                    free(handle);
                handle = strdup(((char **)params[i])[0]);
            }
            continue;
        }

        COptions::CTypedParameter &p = list[numList];
        p.name = strdup(cVar->name);
        p.type = cVar->type;
        p.numItems = cVar->numItems;
        p.data = NULL;

        switch (cVar->type) {
            case TYPE_FLOAT:
                p.data = new float[cVar->numItems];
                memcpy(p.data, params[i], cVar->numItems * sizeof(float));
                break;
            case TYPE_COLOR:
            case TYPE_VECTOR:
            case TYPE_NORMAL:
            case TYPE_POINT:
                p.data = new float[cVar->numItems * 3];
                memcpy(p.data, params[i], cVar->numItems * sizeof(float) * 3);
                break;
            case TYPE_MATRIX:
                p.data = new float[cVar->numItems * 16];
                memcpy(p.data, params[i], cVar->numItems * sizeof(float) * 16);
                break;
            case TYPE_INTEGER:
                p.data = new int[cVar->numItems];
                memcpy(p.data, params[i], cVar->numItems * sizeof(int));
                break;
            case TYPE_STRING: {
                char **dst = new char *[cVar->numItems];
                const char **src = (const char **)params[i];
                for (int k = 0; k < cVar->numItems; k++)
                    dst[k] = strdup(src[k]);
                p.data = dst;
            } break;
            default:
                // TYPE_QUAD, TYPE_MPOINT and TYPE_DOUBLE: no integrator consumes them. Dropped, as Display drops them.
                warning(CODE_BADTOKEN, "Integrator parameter \"%s\": type not supported by integrators, ignored\n", p.name);
                free(p.name);
                continue;
        }
        numList++;
    }

    COptions *options = getOptions(TRUE);

    if (options->integrator != NULL)
        free(options->integrator);
    options->integrator = strdup(name);

    if (options->integratorHandle != NULL)
        free(options->integratorHandle);
    options->integratorHandle = handle;

    COptions::freeIntegratorParameters(options->integratorParameters, options->numIntegratorParameters);
    options->integratorParameters = numList > 0 ? list : NULL;
    options->numIntegratorParameters = numList;
    if (numList == 0)
        delete[] list;
}

void CRendererContext::RiColorSamples(int N, float *nRGB, float *RGBn) {
    COptions *options;

    if (N < 1) {
        error(CODE_RANGE, "Invalid number of color samples: %d\n", N);
        return;
    }

    options = getOptions(TRUE);
    options->nColorComps = N;

    if (options->fromRGB != NULL)
        delete[] options->fromRGB;
    if (options->toRGB != NULL)
        delete[] options->toRGB;

    options->fromRGB = new float[N * 3];
    options->toRGB = new float[N * 3];

    memcpy(options->fromRGB, RGBn, N * 3 * sizeof(float));
    memcpy(options->toRGB, nRGB, N * 3 * sizeof(float));
}

void CRendererContext::RiRelativeDetail(float relativedetail) {
    COptions *options;

    if (relativedetail < 0) {
        error(CODE_RANGE, "Invalid relative detail: %4.2f\n", relativedetail);
        return;
    }

    options = getOptions(TRUE);
    options->relativeDetail = relativedetail;
}

void CRendererContext::RiOptionV(const char *name, int n, const char *tokens[], const void *params[]) {
    int i;
    COptions *options;

    options = getOptions(TRUE);

    // Check the searchpath options
    if (strcmp(name, RI_SEARCHPATH) == 0) {
        for (i = 0; i < n; i++) {
            char *paths = ((char **)params[i])[0];

            if (strcmp(tokens[i], RI_ARCHIVE) == 0) {
                options->archivePath = optionsGetSearchPath(paths, options->archivePath);
            }
            else if (strcmp(tokens[i], RI_PROCEDURAL) == 0) {
                options->proceduralPath = optionsGetSearchPath(paths, options->proceduralPath);
            }
            else if (strcmp(tokens[i], RI_TEXTURE) == 0) {
                options->texturePath = optionsGetSearchPath(paths, options->texturePath);
            }
            else if (strcmp(tokens[i], RI_SHADER) == 0) {
                options->shaderPath = optionsGetSearchPath(paths, options->shaderPath);
            }
            else if (strcmp(tokens[i], RI_DISPLAY) == 0) {
                options->displayPath = optionsGetSearchPath(paths, options->displayPath);
            }
            else if (strcmp(tokens[i], RI_GEOMETRY) == 0) {
                options->geometryPath = optionsGetSearchPath(paths, options->geometryPath);
            }
            else if (strcmp(tokens[i], RI_RESOURCE) == 0) {
                options->shaderPath = optionsGetSearchPath(paths, options->shaderPath);
                options->texturePath = optionsGetSearchPath(paths, options->texturePath);
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        // Check the limit options
    }
    else if (strcmp(name, RI_LIMITS) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_BUCKETSIZE) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[1] < 0)) {
                    error(CODE_RANGE, "Invalid bucket size: %dx%d\n", val[0], val[1]);
                }
                else {
                    options->bucketWidth = val[0];
                    options->bucketHeight = val[1];
                }
            }
            else if (strcmp(tokens[i], RI_METABUCKETS) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[1] < 0)) {
                    error(CODE_RANGE, "Invalid meta bucket size: %dx%d\n", val[0], val[1]);
                }
                else {
                    options->netXBuckets = val[0];
                    options->netYBuckets = val[1];
                }
            }
            else if (strcmp(tokens[i], RI_INHERITATTRIBUTES) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_INHERIT_ATTRIBUTES;
                else
                    options->flags &= ~(OPTIONS_FLAGS_INHERIT_ATTRIBUTES);
            }
            else if (strcmp(tokens[i], RI_GRIDSIZE) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 128) || (val[0] > 100000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_GRIDSIZE);
                }
                else {
                    options->maxGridSize = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_EYESPLITS) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 1) || (val[0] > 100000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_EYESPLITS);
                }
                else {
                    options->maxEyeSplits = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_TEXTUREMEMORY) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > (2 * 1024 * 1024))) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_TEXTUREMEMORY);
                }
                else {
                    options->maxTextureSize = val[0];
                }
                options->maxTextureSize *= 1000; // Convert into bytes
            }
            else if (strcmp(tokens[i], RI_BRICKMEMORY) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > 100000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_BRICKMEMORY);
                }
                else {
                    options->maxBrickSize = val[0];
                }
                options->maxBrickSize *= 1000; // Convert into bytes
            }
            else if (strcmp(tokens[i], RI_NUMTHREADS) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 1) || (val[0] > 32)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_NUMTHREADS);
                }
                else {
                    options->numThreads = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_THREADSTRIDE) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 1) || (val[0] > 32)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_THREADSTRIDE);
                }
                else {
                    options->threadStride = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_GEOCACHEMEMORY) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > 500000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_GEOCACHEMEMORY);
                }
                else {
                    options->geoCacheMemory = val[0];
                }
                options->geoCacheMemory *= 1000; // Convert into bytes
            }
            else if (strcmp(tokens[i], RI_OTHRESHOLD) == 0) {
                float *val = (float *)params[i];
                if ((val[0] < 0) || (val[1] > 1) || (val[1] < 0) || (val[1] > 1) || (val[1] < 0) || (val[0] > 1)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_OTHRESHOLD);
                }
                else {
                    movvv(options->opacityThreshold, val);
                }
            }
            else if (strcmp(tokens[i], RI_ZTHRESHOLD) == 0) {
                float *val = (float *)params[i];
                if ((val[0] < 0) || (val[1] > 1) || (val[1] < 0) || (val[1] > 1) || (val[1] < 0) || (val[0] > 1)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_ZTHRESHOLD);
                }
                else {
                    movvv(options->zvisibilityThreshold, val);
                }
                options->geoCacheMemory *= 1000; // Convert into bytes
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        // Check the hider options
    }
    else if (strcmp(name, RI_HIDER) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_JITTER) == 0) {
                float *val = (float *)params[i];
                if ((val[0] < 0) || (val[0] > 1)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_JITTER);
                }
                else {
                    options->jitter = val[0];
                }
                if (options->jitter > (float)0.99)
                    options->jitter = (float)0.99;
            }
            else if (strcmp(tokens[i], RI_FALSECOLOR) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_FALSECOLOR_RAYTRACES;
                else
                    options->flags &= ~(OPTIONS_FLAGS_FALSECOLOR_RAYTRACES);
            }
            else if (strcmp(tokens[i], RI_RADIANCECACHE) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_USE_RADIANCE_CACHE;
                else
                    options->flags &= ~(OPTIONS_FLAGS_USE_RADIANCE_CACHE);
            }
            else if (strcmp(tokens[i], RI_EMIT) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > 100000000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_EMIT);
                }
                else {
                    options->numEmitPhotons = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_SAMPLESPECTRUM) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_SAMPLESPECTRUM;
                else
                    options->flags &= ~(OPTIONS_FLAGS_SAMPLESPECTRUM);
            }
            else if (strcmp(tokens[i], RI_SAMPLEMOTION) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_SAMPLEMOTION;
                else
                    options->flags &= ~(OPTIONS_FLAGS_SAMPLEMOTION);
            }
            else if (strcmp(tokens[i], RI_DEPTHFILTER) == 0) {
                char *val = ((char **)params[i])[0];
                if (strcmp(val, "min") == 0)
                    options->depthFilter = DEPTH_MIN;
                else if (strcmp(val, "max") == 0)
                    options->depthFilter = DEPTH_MAX;
                else if (strcmp(val, "average") == 0)
                    options->depthFilter = DEPTH_AVG;
                else if (strcmp(val, "midpoint") == 0)
                    options->depthFilter = DEPTH_MID;
                else
                    error(CODE_BADTOKEN, "Unknown depth filter: \"%s\"\n", val);
            }
            else if (strcmp(tokens[i], "filter") == 0) {
                const char *val = ((const char **)params[i])[0];
                if (strcmp(val, "continuous") == 0)
                    options->pixelFilterMode = COptions::FILTER_MODE_CONTINUOUS;
                else {
                    if (strcmp(val, "precomputed") != 0)
                        warning(CODE_BADTOKEN, "Unknown filter mode: \"%s\", defaulting to \"precomputed\"\n", val);
                    options->pixelFilterMode = COptions::FILTER_MODE_PRECOMPUTED;
                }
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        // Check the trace options
    }
    else if (strcmp(name, RI_TRACE) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_MAXDEPTH) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > 100000)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXDEPTH);
                }
                else {
                    options->maxRayDepth = val[0];
                }
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        // Check the io options
    }
    else if (strcmp(name, RI_STATISTICS) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_ENDOFFRAME) == 0) {
                int *val = (int *)params[i];
                if ((val[0] < 0) || (val[0] > 3)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_ENDOFFRAME);
                }
                else {
                    options->endofframe = val[0];
                }
            }
            else if (strcmp(tokens[i], RI_FILELOG) == 0) {
                char *val = ((char **)params[i])[0];
                if (options->filelog != NULL)
                    free(options->filelog);
                if (val[0] == '\0')
                    options->filelog = NULL;
                else
                    options->filelog = strdup(val);
            }
            else if (strcmp(tokens[i], RI_PROGRESS) == 0) {
                int *val = (int *)params[i];
                if (val[0] != 0)
                    options->flags |= OPTIONS_FLAGS_PROGRESS;
                else
                    options->flags &= ~(OPTIONS_FLAGS_PROGRESS);
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else if (strcmp(name, RI_SHUTTER) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_OFFSET) == 0) {
                float *val = (float *)params[i];
                if ((val[0] < 0) || (val[0] > C_INFINITY)) {
                    error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_OFFSET);
                }
                else {
                    options->shutterOffset = val[0];
                }
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else if (strcmp(name, RI_USER) == 0) {
        CVariable var;

        for (i = 0; i < n; i++) {
            if (parseVariable(&var, NULL, tokens[i])) {
                // got an inline declaration
                options->userOptions.insert(&var, params[i]);
            }
            else {
                CVariable *cVar = CRenderer::retrieveVariable(tokens[i]);

                if (cVar != NULL) {
                    options->userOptions.insert(cVar, params[i]);
                }
                else {
                    error(CODE_BADTOKEN, "User option: \"%s\" is predeclared declared or declared inline\n", name);
                }
            }
        }
    }
    else if (strcmp(name, RI_BLOBBY) == 0) {
        // FR-013. RISpec 3.2 Table 5.3 and PRMan Application Note #31
        // assign opcodes 4 and 5 to subtract/divide in opposite orders;
        // both were read verbatim, so the contradiction is real. RISpec is
        // the default, and it is also what the note's own dent.rib example
        // demonstrates the shipping renderer doing -- see blobbyField.h.
        for (i = 0; i < n; i++) {
            CVariable var;
            const char *tokenName = tokens[i];

            // As above: accept the pre-declared bare name and the inline
            // declaration form alike.
            if (parseVariable(&var, NULL, tokens[i]) == TRUE)
                tokenName = var.name;

            if (strcmp(tokenName, RI_BLOBBYOPCODEORDER) == 0) {
                const char *val = ((const char **)params[i])[0];

                if (strcmp(val, "rispec") == 0) {
                    options->blobbyOpcodeOrder = BLOBBY_ORDER_RISPEC;
                }
                else if (strcmp(val, "appnote") == 0) {
                    options->blobbyOpcodeOrder = BLOBBY_ORDER_APPNOTE;
                }
                else {
                    error(CODE_RANGE, "Unknown blobby opcodeorder: \"%s\" (expected \"rispec\" or \"appnote\"); keeping \"rispec\"\n", val);
                    options->blobbyOpcodeOrder = BLOBBY_ORDER_RISPEC;
                }
            }
            else {
                error(CODE_BADTOKEN, "Unknown blobby option: \"%s\"\n", tokens[i]);
            }
        }
    }
    else if (strcmp(name, RI_SHADERFORMAT) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_DEFAULT) == 0) {
                const char *val = ((const char **)params[i])[0];
                if (strcmp(val, "slo") == 0 || strcmp(val, "rslo") == 0) {
                    log_info("RiOption: setting 'shaderformat' to '{}'", val);
                    if (options->defaultShaderFormat != nullptr)
                        free((void *)options->defaultShaderFormat);
                    options->defaultShaderFormat = strdup(val);
                }
                else {
                    error(CODE_RANGE, "Unknown shaderformat default: \"%s\" (expected \"slo\" or \"rslo\")\n", val);
                }
            }
            else {
                error(CODE_BADTOKEN, "Unknown shaderformat option: \"%s\"\n", tokens[i]);
            }
        }
    }
    else if (strcmp(name, RI_PIXELFILTER) == 0) {
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_MODE) == 0) {
                const char *val = ((const char **)params[i])[0];
                if (strcmp(val, RI_CONTINUOUS) == 0)
                    options->pixelFilterMode = COptions::FILTER_MODE_CONTINUOUS;
                else {
                    if (strcmp(val, RI_PRECOMPUTED) != 0)
                        warning(CODE_BADTOKEN, "Unknown filter mode: \"%s\", defaulting to \"precomputed\"\n", val);
                    options->pixelFilterMode = COptions::FILTER_MODE_PRECOMPUTED;
                }
            }
            else {
                error(CODE_BADTOKEN, "Unknown pixelfilter option: \"%s\"\n", tokens[i]);
            }
        }
    }
    else if (strcmp(name, RI_TEXTURECACHE) == 0) {
        // Opt-in disk cache for the runtime-synthesized (non-TIFF)
        // texture-source fallback (spec 020-runtime-tile-paging,
        // contracts/texturecache-option.md). Render-global, like every
        // other Option; consulted only inside textureLoadTexture()'s (texture.cpp)
        // new fallback (reached solely on TIFFOpen() failure) -- has no
        // effect on already-baked textures.
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_TEXTURECACHEENABLE) == 0) {
                int *val = (int *)params[i];
                options->textureCacheEnabled = (val[0] != 0);
            }
            else if (strcmp(tokens[i], RI_TEXTURECACHEDIRECTORY) == 0) {
                const char *val = ((const char **)params[i])[0];
                if (options->textureCacheDirectory != nullptr)
                    free((void *)options->textureCacheDirectory);
                options->textureCacheDirectory = (val[0] != '\0') ? strdup(val) : nullptr;
            }
            else {
                error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
            }
        }
    }
    else if (strcmp(name, RI_IMAGEIO) == 0) {
        // Option "imageio" "backend" (spec 048, contracts/selection.md): which implementation decodes the sources the
        // renderer reads (the unbaked-texture fallback and its disk cache) and, when a Make* call names no backend of
        // its own, the sources it bakes. Legacy is the default. An unknown value is reported and the previous value
        // stays; "oiio" in a build without OpenImageIO is reported and the value stays "legacy" (P-Q6).
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_BACKEND) == 0) {
                const char *val = ((const char **)params[i])[0];
                if (strcmp(val, "legacy") == 0) {
                    options->imageBackend = EImageIOBackend::Legacy;
                }
                else if (strcmp(val, "oiio") == 0) {
                    if (imageBackendAvailable(EImageBackend::OIIO))
                        options->imageBackend = EImageIOBackend::OIIO;
                    else
                        error(CODE_BADTOKEN, OR_OIIO_NOT_BUILT_TEXT "; Option \"imageio\" \"backend\" stays \"legacy\"\n");
                }
                else {
                    error(CODE_BADTOKEN, "Unknown image backend \"%s\" (expected \"legacy\" or \"oiio\")\n", val);
                }
            }
            else {
                error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
            }
        }
    }
    else if (strcmp(name, RI_SAMPLING) == 0) {
        // Option "sampling" (spec 039): the sampler backend and the user seed.
        // An unknown sampler name is reported through CODE_BADTOKEN and is
        // otherwise ignored: the current sampler is kept (whatever an earlier
        // Option "sampling" set, else the default), not reset to the default
        // (GitHub #76, SamplingOption_UnknownKeepsCurrent).
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_SAMPLER) == 0) {
                const char *val = ((const char **)params[i])[0];
                openrender::sampling::Backend backend;
                if (openrender::sampling::samplerFromName(val, backend))
                    options->samplingBackend = backend;
                else
                    error(CODE_BADTOKEN, "Unknown sampler \"%s\" (valid: sobol, pmj02, independent); keeping the current sampler\n", val);
            }
            else if (strcmp(tokens[i], RI_SEED) == 0) {
                // Any integer is valid; it is reinterpreted as uint32.
                options->samplingSeed = (uint32_t)((int *)params[i])[0];
            }
            else {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else if (strcmp(name, RI_AREALIGHT) == 0) {
        // Option "arealight" (spec 057, FR-018 to FR-020): the scene level sample count and mode of the area lights. A value that is
        // out of range is reported through CODE_RANGE, naming it, and the setting is left as it was; an unknown token is CODE_BADTOKEN.
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_SAMPLES) == 0) {
                const int val = ((const int *)params[i])[0];
                if (val >= 1)
                    options->areaLightSamples = val;
                else
                    error(CODE_RANGE, "Option \"%s\" \"%s\" must be at least 1, not %d; keeping %d\n", name, tokens[i], val, options->areaLightSamples);
            }
            else if (strcmp(tokens[i], RI_MODE) == 0) {
                const char *val = ((const char **)params[i])[0];
                EAreaLightMode mode;
                if (areaLightModeFromName(val, mode))
                    options->areaLightMode = mode;
                else
                    error(CODE_RANGE, "Option \"%s\" \"%s\": unknown mode \"%s\" (valid: full, fast, off); keeping \"%s\"\n", name, tokens[i], val,
                          areaLightModeName(options->areaLightMode));
            }
            else {
                // An inline declaration ("int samples") is stripped and the statement is read again; a token that is already
                // bare is unknown here (reading it again would never end)
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE && strcmp(var.name, tokens[i]) != 0) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else if (strcmp(name, RI_SHADINGRATE_OPTION) == 0) {
        // Option "shadingrate" "camerahits" (spec 054, FR-050): "hits" or "cells". An unknown value is CODE_RANGE and the setting is left as it
        // was; an unknown token is CODE_BADTOKEN (never CODE_LOG: it is not forwarded to the handler)
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_CAMERAHITS) == 0) {
                const char *val = ((const char **)params[i])[0];
                CameraHitShading mode;
                if (cameraHitShadingFromName(val, mode))
                    options->cameraHits = mode;
                else
                    error(CODE_RANGE, "%s %s: unknown value \"%s\" (hits or cells)\n", name, tokens[i], val);
            }
            else {
                // An inline declaration ("string camerahits") is stripped and the statement is read again; a token that is already
                // bare is unknown here (reading it again would never end)
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE && strcmp(var.name, tokens[i]) != 0) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else if (strcmp(name, RI_SHADE) == 0) {
        // Option "shade" "closuremode" (spec 035, FR-017, FR-020): the scene mode. A value outside the three spellings is CODE_RANGE, naming
        // it and the spellings, and the previous value is kept; an unknown token is CODE_BADTOKEN, as under Option "shaderformat".
        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], RI_CLOSUREMODE) == 0) {
                const char *val = ((const char **)params[i])[0];
                EClosureMode mode;
                if (closureModeFromName(val, mode))
                    options->closureMode = mode;
                else
                    error(CODE_RANGE, "Unknown closuremode: \"%s\" (expected \"color\", \"both\" or \"closures\")\n", val);
            }
            else if (strcmp(tokens[i], RI_SURFACEFALLBACK) == 0) {
                // spec 042: what the direct integrator does with a Surface; a bad value is CODE_RANGE and the previous value is kept
                const char *val = ((const char **)params[i])[0];
                SurfaceFallback mode;
                if (surfaceFallbackFromName(val, mode))
                    options->surfaceFallback = mode;
                else
                    error(CODE_RANGE, "Unknown surfacefallback: \"%s\" (expected \"emission\", \"hybrid\" or \"error\")\n", val);
            }
            else {
                // An inline declaration ("string closuremode") is stripped and the statement is read again; a bare unknown token is an error
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE && strcmp(var.name, tokens[i]) != 0) {
                    RiOption(name, var.name, params[i], RI_NULL);
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s option: \"%s\"\n", name, tokens[i]);
                }
            }
        }
    }
    else {
        error(CODE_BADTOKEN, "Unknown option: \"%s\"\n", name);
    }
}

void CRendererContext::RiAttributeBegin(void) {
    attributeBegin();
    xformBegin();
}

void CRendererContext::RiAttributeEnd(void) {
    xformEnd();
    attributeEnd();
}

void CRendererContext::RiColor(float *Cs) {
    COptions *options;
    CAttributes *attributes;
    vector color;
    float *p0, *p1;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    options = getOptions(TRUE);

    options->convertColor(color, Cs);

    switch (addMotion(color, 3, "CRendererContext::RiColor", p0, p1)) {
        case 0:
            break;
        case 1:
            movvv(attributes->surfaceColor, p0);
            if (attributes->next != NULL)
                movvv(attributes->next->surfaceColor, p0);
            break;
        case 2:
            movvv(attributes->surfaceColor, p0);
            if (attributes->next == NULL)
                attributes->next = new CAttributes(attributes);
            movvv(attributes->next->surfaceColor, p1);
            break;
        default:
            break;
    }
}

void CRendererContext::RiOpacity(float *Cs) {
    COptions *options;
    CAttributes *attributes;
    vector color;
    float *p0, *p1;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    options = getOptions(TRUE);

    options->convertColor(color, Cs);

    switch (addMotion(color, 3, "CRendererContext::RiOpacity", p0, p1)) {
        case 0:
            break;
        case 1:
            movvv(attributes->surfaceOpacity, p0);
            if (attributes->next != NULL)
                movvv(attributes->next->surfaceOpacity, p0);
            break;
        case 2:
            movvv(attributes->surfaceOpacity, p0);
            if (attributes->next == NULL)
                attributes->next = new CAttributes(attributes);
            movvv(attributes->next->surfaceOpacity, p1);
            break;
        default:
            break;
    }
}

void CRendererContext::RiTextureCoordinates(float s1, float t1, float s2, float t2, float s3, float t3, float s4, float t4) {
    CAttributes *attributes;
    float *p0, *p1;
    float data[8];

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    data[0] = s1;
    data[1] = s2;
    data[2] = s3;
    data[3] = s4;
    data[4] = t1;
    data[5] = t2;
    data[6] = t3;
    data[7] = t4;

    switch (addMotion(data, 8, "CRendererContext::RiTextureCoordinates", p0, p1)) {
        case 0:
            break;
        case 1:
            attributes->s[0] = p0[0];
            attributes->s[1] = p0[1];
            attributes->s[2] = p0[2];
            attributes->s[3] = p0[3];
            attributes->t[0] = p0[4];
            attributes->t[1] = p0[5];
            attributes->t[2] = p0[6];
            attributes->t[3] = p0[7];
            attributes->flags |= ATTRIBUTES_FLAGS_CUSTOM_ST;

            if (attributes->next != NULL) {
                attributes->next->s[0] = p0[0];
                attributes->next->s[1] = p0[1];
                attributes->next->s[2] = p0[2];
                attributes->next->s[3] = p0[3];
                attributes->next->t[0] = p0[4];
                attributes->next->t[1] = p0[5];
                attributes->next->t[2] = p0[6];
                attributes->next->t[3] = p0[7];
            }

            break;
        case 2:
            attributes->s[0] = p0[0];
            attributes->s[1] = p0[1];
            attributes->s[2] = p0[2];
            attributes->s[3] = p0[3];
            attributes->t[0] = p0[4];
            attributes->t[1] = p0[5];
            attributes->t[2] = p0[6];
            attributes->t[3] = p0[7];
            attributes->flags |= ATTRIBUTES_FLAGS_CUSTOM_ST;

            if (attributes->next == NULL)
                attributes->next = new CAttributes(attributes);

            attributes->next->s[0] = p1[0];
            attributes->next->s[1] = p1[1];
            attributes->next->s[2] = p1[2];
            attributes->next->s[3] = p1[3];
            attributes->next->t[0] = p1[4];
            attributes->next->t[1] = p1[5];
            attributes->next->t[2] = p1[6];
            attributes->next->t[3] = p1[7];
            break;
        default:
            break;
    }
}

// The RIB parser passes the handle of a light it has been given (LightSource "name" 2, or a
// string handle) as the extra parameters "__handleid" (a number) and "__handlename" (a string).
// They are not shader parameters: this takes them out of the list, and turns them into the key
// the light's instance carries. Without a handle the key is the instance's ordinal in the order
// the scene created shader instances. (Instances made while rendering, by a procedural or a
// delayed archive, are numbered in the order they are expanded.)
uint64_t CRendererContext::takeInstanceKey() {
    uint64_t key;
    if (pendingInstanceKey != 0)
        key = pendingInstanceKey;
    else
        key = openrender::sampling::detail::mix(0x0D1AC0ull, shaderOrdinal);
    pendingInstanceKey = 0;
    shaderOrdinal++;
    return key;
}

static int extractLightHandle(int n, const char *tokens[], const void *params[], const char **tokensOut, const void **paramsOut, uint64_t &handleKey) {
    int m = 0;
    handleKey = 0;
    for (int i = 0; i < n; i++) {
        if (strcmp(tokens[i], "__handleid") == 0)
            handleKey = openrender::sampling::detail::mix(0x4A11Dull, (uint64_t)(int64_t)((const float *)params[i])[0]);
        else if (strcmp(tokens[i], "__handlename") == 0) {
            uint64_t h = 0x4A11Eull;
            for (const char *c = *(const char *const *)params[i]; *c != '\0'; ++c)
                h = openrender::sampling::detail::mix(h, (uint64_t)(unsigned char)*c);
            handleKey = h;
        }
        else {
            tokensOut[m] = tokens[i];
            paramsOut[m] = params[i];
            m++;
        }
    }
    if (handleKey == 0 && m != n)
        handleKey = 1;
    return m;
}

void *CRendererContext::RiLightSourceV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    log_debug("RiLightSourceV: '{}'", name);
    if (CRenderer::netNumServers > 0)
        return NULL;

    // Take the handle out of the parameter list
    const char **shaderTokens = (const char **)alloca((n + 1) * sizeof(const char *));
    const void **shaderParams = (const void **)alloca((n + 1) * sizeof(const void *));
    n = extractLightHandle(n, tokens, params, shaderTokens, shaderParams, pendingInstanceKey);
    tokens = shaderTokens;
    params = shaderParams;

    attributes = getAttributes(TRUE);
    if (refuseReferences("RiLightSource", name, "light", n, tokens)) {
        pendingInstanceKey = 0; // the handle it carried must not become the key of the next shader instance
        return NULL;
    }
    cShader = getShader(name, SL_LIGHTSOURCE, n, tokens, params);

    if (cShader != NULL) {
        attributes->addLight(cShader);

        return cShader;
    }

    // The statement failed ("null", a missing shader, a wrong-type shader): the handle it carried must not
    // become the key of the next shader instance. Not takeInstanceKey(): that would advance shaderOrdinal.
    pendingInstanceKey = 0;
    return NULL;
}

void *CRendererContext::RiAreaLightSourceV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return NULL;

    // Take the handle out of the parameter list
    const char **shaderTokens = (const char **)alloca((n + 1) * sizeof(const char *));
    const void **shaderParams = (const void **)alloca((n + 1) * sizeof(const void *));
    n = extractLightHandle(n, tokens, params, shaderTokens, shaderParams, pendingInstanceKey);
    tokens = shaderTokens;
    params = shaderParams;

    attributes = getAttributes(TRUE);
    if (refuseReferences("RiAreaLightSource", name, "light", n, tokens)) {
        // as a failed light statement does: no pending key, and the scope closes as "null" does
        pendingInstanceKey = 0;
        attributes->areaLight = nullptr;
        return NULL;
    }
    cShader = getShader(name, SL_LIGHTSOURCE, n, tokens, params);

    if (cShader != NULL) {
        // Active in its own block, as a light source is (FR-005: a bound light is in lightSources like any other)
        attributes->addLight(cShader);

        // The geometry created from here on in this block belongs to the light (FR-001). Identity only: the light
        // enters as its Graphics State base, converted once here
        const CShaderGroupRefTarget *light = cShader;
        CEmitterRegistry *emitters = frameEmitters();
        if (emitters != NULL) {
            attributes->areaLight = light;
            emitters->declareLight(light, attributes->areaLightSamples, attributes->areaLightMode, name);
        }
        else {
            // No frame (before WorldBegin): nothing to bind it to. The light is made and activated as LightSource does
            attributes->areaLight = nullptr;
            warning(CODE_BADTOKEN, "AreaLightSource outside the world block: the light is not bound\n");
        }

        return cShader;
    }

    // The statement failed ("null", a missing shader, a wrong-type shader): the handle it carried must not
    // become the key of the next shader instance. Not takeInstanceKey(): that would advance shaderOrdinal.
    pendingInstanceKey = 0;

    // A failed statement closes the scope as "null" does (FR-001, D-9): the geometry after it is ordinary
    attributes->areaLight = nullptr;
    return NULL;
}

void CRendererContext::RiIlluminate(const void *light, int onoff) {
    CShaderInstance *cInstance = (CShaderInstance *)light;
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;
    if (cInstance == NULL)
        return;

    attributes = getAttributes(TRUE);
    if (onoff)
        attributes->addLight(cInstance);
    else
        attributes->removeLight(cInstance);
}

void CRendererContext::RiSurfaceV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (firstReferenceToken(n, tokens) >= 0) {
        // Spec 034: a Surface with reference parameters goes through the builder; a refusal leaves the previous binding as it was
        bool refused = false;
        cShader = getShaderWithReferences("RiSurface", name, nullptr, SL_SURFACE, false, n, tokens, params, refused);
        if (refused)
            return;
    }
    else
        cShader = getShader(name, SL_SURFACE, n, tokens, params);

    attributes->bindSurface(ShaderGroupRef::adopt(cShader));
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	RiPatternV
// Description			:	Pattern "name" "handle" <parameters> (spec 034, contracts/pattern-statement.md steps 1-8)
// Return Value			:	-
// Comments				:	A refusal changes nothing: nothing is defined, no instance key is taken or left pending. The node takes exactly one key, in bind()
void CRendererContext::RiPatternV(const char *name, const char *handle, int n, const char *tokens[], const void *params[]) {
    // 1. A -P:N client never shades: the servers parse the RIB (FR-004)
    if (CRenderer::netNumServers > 0)
        return;

    // 2. and 3. the shader name and the handle: a reference could never name a node whose handle is not a valid name (F3: empty, white space, a keyword)
    if (name == NULL || name[0] == '\0') {
        error(CODE_BADTOKEN, "RiPattern: the shader name is missing\n");
        return;
    }
    if (handle == NULL || handle[0] == '\0') {
        error(CODE_BADTOKEN, "RiPattern \"%s\": the handle is empty; a reference could never name it, the statement is refused\n", name);
        return;
    }
    if (!validPatternHandle(handle)) {
        error(CODE_BADTOKEN, "RiPattern \"%s\" \"%s\": the handle is not a valid name (it contains white space or is a type keyword); a reference could never name it, the statement is refused\n", name,
              handle);
        return;
    }

    // 4. to 7. the split, the builder and its node rules; a node with references is a group (R10)
    CAttributes *attributes = getAttributes(TRUE);
    bool refused = false;
    CShaderInstance *node = getShaderWithReferences("RiPattern", name, handle, openrender::shading::kAnyShaderType, true, n, tokens, params, refused);
    if (node == NULL)
        return;

    // 8. defined in the current block; a same-block redefinition replaces the entry in place
    attributes->patterns.define(handle, ShaderGroupRef::adopt(node));
}

namespace {

    // What a Bxdf table reports from `create` (it may refuse with its own message): the host prints it and remembers that it did
    struct SBxdfCreateReport {
            bool reported = false;
    };
    void bxdfCreateReport(void *context, int code, const char *message) {
        static_cast<SBxdfCreateReport *>(context)->reported = true;
        error((EErrorCode)code, "RiBxdf: %s", message);
    }

} // namespace

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	RiBxdfV
// Description			:	The Bxdf statement (spec 035, contracts/bxdf.md steps 1-7)
// Return Value			:	-
// Comments				:	A refusal changes nothing: the binding stays and no instance key is pending. A Bxdf takes no instance key and no shader
//							ordinal, ever (FR-016): it draws nothing, so no later shader's stream may move because of it.
void CRendererContext::RiBxdfV(const char *name, const char *handle, int n, const char *tokens[], const void *params[]) {
    using namespace openrender::shading;

    // 1. A -P:N client never shades: the servers parse the RIB (R12)
    if (CRenderer::netNumServers > 0)
        return;

    if (name == NULL || name[0] == '\0') {
        error(CODE_BADTOKEN, "RiBxdf: the Bxdf name is missing\n");
        return;
    }

    // Spec 034 (contracts/bxdf-1.1.md 2a): split the references from the literals; a split refusal refuses the statement. What follows reads the literals only
    SReferenceSplit split;
    const std::string at = statementWhere("RiBxdf", name, nullptr);
    const bool hasReferences = firstReferenceToken(n, tokens) >= 0;
    if (hasReferences && !splitReferences(at, n, tokens, params, split))
        return;
    const int numLiterals = hasReferences ? (int)split.tokens.size() : n;
    const char *const *literalTokens = hasReferences ? split.tokens.data() : tokens;
    const void *const *literalParams = hasReferences ? split.values.data() : params;

    // 2. The name
    const SBxdfLookup found = findBxdf(name);
    if (found.table == nullptr) {
        switch (found.reason) {
            case BxdfLookupReason::PrefixReserved:
                error(CODE_BADTOKEN, "RiBxdf: Bxdf \"%s\": the prefixes \"sl:\" and \"osl:\" are reserved for RSL 2.0 / OSL Bxdfs (specs 036, 049); the statement is ignored\n", name);
                break;
            case BxdfLookupReason::VersionRefused:
                error(CODE_BADTOKEN, "RiBxdf: Bxdf \"%s\" was refused when it was registered: its interface MAJOR version %u is not supported; the statement is ignored\n", name, found.major);
                break;
            default:
                error(CODE_BADTOKEN, "RiBxdf: unknown Bxdf \"%s\"; the statement is ignored\n", name);
                break;
        }
        return;
    }
    const OrBxdfTable *table = found.table;

    // 3. The parameters: typed against the table, defaulted, range-handled
    const int numParams = table->numParams;
    std::vector<float> numbers((size_t)(numParams > 0 ? numParams : 1) * 3, 0.0f);
    std::vector<const char *> strings((size_t)(numParams > 0 ? numParams : 1), "");
    std::vector<const void *> values((size_t)(numParams > 0 ? numParams : 1), NULL);
    for (int p = 0; p < numParams; p++) {
        for (int k = 0; k < 3; k++)
            numbers[(size_t)p * 3 + k] = table->params[p].defaultValue[k];
        values[(size_t)p] = table->params[p].type == OR_BXDF_STRING ? (const void *)&strings[(size_t)p] : (const void *)&numbers[(size_t)p * 3];
    }

    COptions *options = getOptions(TRUE);
    bool refused = false;
    for (int i = 0; i < numLiterals; i++) {
        CVariable *cVar = CRenderer::retrieveVariable(literalTokens[i]);
        CVariable tVar;
        if (cVar == NULL)
            if (parseVariable(&tVar, NULL, literalTokens[i]) == TRUE)
                cVar = &tVar;
        if (cVar == NULL) {
            error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is not declared; the parameter is skipped\n", literalTokens[i], name);
            continue;
        }

        int p = -1;
        for (int k = 0; k < numParams; k++)
            if (strcmp(table->params[k].name, cVar->name) == 0)
                p = k;
        if (p < 0) {
            error(CODE_BADTOKEN, "RiBxdf: Bxdf \"%s\" has no parameter \"%s\"; the parameter is skipped\n", name, cVar->name);
            continue;
        }
        const OrBxdfParam &param = table->params[p];

        if (cVar->numItems != 1) {
            error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" takes one value; the parameter is skipped\n", param.name, name);
            continue;
        }

        float *dest = &numbers[(size_t)p * 3];
        int channels = 1;
        switch (param.type) {
            case OR_BXDF_FLOAT:
                if (cVar->type == TYPE_FLOAT)
                    dest[0] = ((const float *)literalParams[i])[0];
                else if (cVar->type == TYPE_INTEGER)
                    dest[0] = (float)((const int *)literalParams[i])[0];
                else {
                    error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is a float; the parameter is skipped\n", param.name, name);
                    continue;
                }
                break;
            case OR_BXDF_INT:
                if (cVar->type == TYPE_INTEGER)
                    dest[0] = (float)((const int *)literalParams[i])[0];
                else if (cVar->type == TYPE_FLOAT)
                    dest[0] = (float)(int)((const float *)literalParams[i])[0];
                else {
                    error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is an integer; the parameter is skipped\n", param.name, name);
                    continue;
                }
                break;
            case OR_BXDF_COLOR:
                if (cVar->type != TYPE_COLOR) {
                    error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is a color; the parameter is skipped\n", param.name, name);
                    continue;
                }
                {
                    vector converted; // from the current ColorSamples count, as RiColor's (RISpec 3.2 section 4.1.3)
                    options->convertColor(converted, (const float *)literalParams[i]);
                    movvv(dest, converted);
                }
                channels = 3;
                break;
            case OR_BXDF_STRING:
                if (cVar->type != TYPE_STRING) {
                    error(CODE_BADTOKEN, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is a string; the parameter is skipped\n", param.name, name);
                    continue;
                }
                strings[(size_t)p] = ((const char *const *)literalParams[i])[0];
                continue;
        }

        // The range: a value outside [min, max] (max < min: no upper bound) is clamped with a message naming the parameter, or refuses the statement
        for (int k = 0; k < channels; k++) {
            const float v = dest[k];
            const bool low = !(v >= param.minValue);
            const bool high = param.maxValue >= param.minValue && v > param.maxValue;
            if (!low && !high)
                continue;
            if (param.onOutOfRange == OR_BXDF_REFUSE) {
                error(CODE_RANGE, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is %g, outside its range; the statement is refused\n", param.name, name, v);
                refused = true;
            }
            else {
                warning(CODE_RANGE, "RiBxdf: parameter \"%s\" of Bxdf \"%s\" is %g, outside its range; it is clamped to %g\n", param.name, name, v, low ? param.minValue : param.maxValue);
                dest[k] = low ? param.minValue : param.maxValue;
            }
            break; // one message per parameter
        }
    }
    if (refused)
        return;

    // 3a. The references: resolved against the table and the pattern table of this block, the nodes' network assembled; a refusal binds nothing
    std::shared_ptr<const CShaderNetwork> network;
    std::vector<SBxdfConnection> connections;
    if (hasReferences) {
        std::vector<SBxdfReference> references;
        for (const SReferenceSplit::SRef &r : split.references)
            references.push_back({r.handle, r.output, r.parameter, r.type});
        if (!buildBxdfNetwork(*table, at, getAttributes(TRUE), references, network, connections))
            return;
    }

    // 4. The table's data (NULL refuses; the table may say why; a connected parameter's value here is its default)
    SBxdfCreateReport report;
    OrBxdfDiagnostics diagnostics = {&report, bxdfCreateReport};
    OrBxdfData *data = table->create(values.data(), &diagnostics);
    if (data == NULL) {
        if (!report.reported)
            error(CODE_RANGE, "RiBxdf: Bxdf \"%s\" refused its parameters; the statement is refused\n", name);
        return;
    }

    // 5. The instance, with the FR-026 substitute (A', RISpec 3.2 section 4.2.4): the defaultsurface RiWorldBegin bound, or empty (a pre-world
    //    Surface was given, defaultsurface could not load, or no WorldBegin yet: RiWorldBegin hands it over lazily, B2). Never a user Surface.
    CBxdfInstance *instance = new CBxdfInstance(table, data, handle);
    instance->substituteSurface = worldDefaultSurface;
    if (hasReferences) {
        // The statement's values are copied out of the RIB parser's arena, which the next statement rewinds (gotcha 40): the numbers, the strings and the pointer
        // array a string parameter's value is the address of. Nothing is resized after this, so the pointers in `values` stay valid for the life of the instance
        instance->network = network;
        instance->connections = connections;
        instance->numbers = numbers;
        instance->strings.assign((size_t)numParams, std::string());
        instance->stringPointers.assign((size_t)numParams, "");
        instance->values.assign((size_t)numParams, nullptr);
        for (int p = 0; p < numParams; p++) {
            if (table->params[p].type == OR_BXDF_STRING) {
                instance->strings[(size_t)p] = strings[(size_t)p];
                instance->stringPointers[(size_t)p] = instance->strings[(size_t)p].c_str();
                instance->values[(size_t)p] = &instance->stringPointers[(size_t)p];
            }
            else
                instance->values[(size_t)p] = &instance->numbers[(size_t)p * 3];
        }
        const std::string owner = instance->handle.empty() ? "@" + std::to_string((uintptr_t)instance) : instance->handle;
        for (SBxdfConnection &c : instance->connections)
            c.warnKey = "bxdfclamp:" + owner + ":" + table->params[c.param].name;
    }

    // 6. Bind: the last-bound record becomes Bxdf (D5)
    getAttributes(TRUE)->bindBxdf(ShaderGroupRef::adopt(instance));

    // 7. Never takeInstanceKey(): a Bxdf draws nothing, and no key or random stream of the scene changes (FR-016)
}

void CRendererContext::RiAtmosphereV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (refuseReferences("RiAtmosphere", name, "atmosphere", n, tokens))
        return;
    cShader = getShader(name, SL_ATMOSPHERE, n, tokens, params);

    attributes->bindAtmosphere(ShaderGroupRef::adopt(cShader));
}

void CRendererContext::RiInteriorV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (refuseReferences("RiInterior", name, "interior", n, tokens))
        return;
    cShader = getShader(name, SL_ATMOSPHERE, n, tokens, params);

    attributes->bindInterior(ShaderGroupRef::adopt(cShader));
}

void CRendererContext::RiExteriorV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (refuseReferences("RiExterior", name, "exterior", n, tokens))
        return;
    cShader = getShader(name, SL_ATMOSPHERE, n, tokens, params);

    attributes->bindExterior(ShaderGroupRef::adopt(cShader));
}

void CRendererContext::RiShadingRate(float size) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    if (size < C_EPSILON) {
        error(CODE_RANGE, "Invalid shading rate: %f\n", size);
        return;
    }

    // Note: we're converting area to distance here!
    // _all_ other sr calculations are by edge length
    attributes = getAttributes(TRUE);
    attributes->shadingRate = sqrtf(size);
}

void CRendererContext::RiShadingInterpolation(const char *type) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    if (strcmp(type, RI_CONSTANT) == 0) {
        attributes = getAttributes(TRUE);
        attributes->flags |= ATTRIBUTES_FLAGS_CONSTANT_SHADING;
    }
    else if (strcmp(type, RI_SMOOTH) == 0) {
        attributes = getAttributes(TRUE);
        attributes->flags &= ~ATTRIBUTES_FLAGS_CONSTANT_SHADING;
    }
    else
        error(CODE_RANGE, "Invalid shading interpolation: %s\n", type);
}

void CRendererContext::RiMatte(int onoff) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (onoff)
        attributes->flags |= ATTRIBUTES_FLAGS_MATTE;
    else {
        attributes->flags &= ~ATTRIBUTES_FLAGS_MATTE;
    }
}

void CRendererContext::RiBound(float *bound) {
    CAttributes *attributes;
    CXform *xform;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(TRUE);
    attributes->flags |= ATTRIBUTES_FLAGS_CUSTOM_BOUND;
    attributes->bmin[COMP_X] = bound[0];
    attributes->bmax[COMP_X] = bound[1];
    attributes->bmin[COMP_Y] = bound[2];
    attributes->bmax[COMP_Y] = bound[3];
    attributes->bmin[COMP_Z] = bound[4];
    attributes->bmax[COMP_Z] = bound[5];
    xform->transformBound(attributes->bmin, attributes->bmax);
}

void CRendererContext::RiDetail(float *bound) {
    CAttributes *attributes;
    CXform *xform;
    vector bmin, bmax;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(TRUE);

    bmin[COMP_X] = bound[0];
    bmax[COMP_X] = bound[1];
    bmin[COMP_Y] = bound[2];
    bmax[COMP_Y] = bound[3];
    bmin[COMP_Z] = bound[4];
    bmax[COMP_Z] = bound[5];

    // project the bound to screen space and calculate size

    attributes->lodSize = screenArea(xform, bmin, bmax);
}

void CRendererContext::RiDetailRange(float minvis, float lowtran, float uptran, float maxvis) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    attributes->lodRange[0] = minvis;
    attributes->lodRange[1] = lowtran;
    attributes->lodRange[2] = uptran;
    attributes->lodRange[3] = maxvis;

    if ((attributes->lodSize < minvis) || (attributes->lodSize > maxvis)) {
        // out of rance, discard all geometry
        attributes->flags |= ATTRIBUTES_FLAGS_DISCARD_GEOMETRY;
    }
    else {
        // Ensure we're no longer discarding geometry

        attributes->flags &= ~(ATTRIBUTES_FLAGS_DISCARD_GEOMETRY | ATTRIBUTES_FLAGS_LOD);

        if (attributes->lodSize <= lowtran) {
            // fade in
            attributes->lodImportance = (attributes->lodSize - minvis) / (lowtran - minvis);

            attributes->flags |= ATTRIBUTES_FLAGS_LOD;
        }

        if (attributes->lodSize > uptran) {
            // fade out
            attributes->lodImportance = -(1.0f - (attributes->lodSize - uptran) / (maxvis - uptran));
            attributes->flags |= ATTRIBUTES_FLAGS_LOD;
        }
    }
}

void CRendererContext::RiGeometricApproximation(const char *type, float value) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    if (strcmp(type, RI_NORMALDEVIATION) == 0) {
        warning(CODE_BADTOKEN, "Deprecated GeometricApproximation \"%s\" will be ignored\n", type);
    }
    else if (strcmp(type, RI_POINTDEVIATION) == 0) {
        warning(CODE_BADTOKEN, "Deprecated GeometricApproximation \"%s\" will be ignored\n", type);
    }
    else if (strcmp(type, RI_FLATNESS) == 0) {
        warning(CODE_BADTOKEN, "Deprecated GeometricApproximation \"%s\" will be ignored\n", type);
    }
    else if (strcmp(type, RI_FOCUSFACTOR) == 0) {
        attributes->focusFactor = value;
    }
    else if (strcmp(type, RI_MOTIONFACTOR) == 0) {
        attributes->motionFactor = value;
    }
    else {
        error(CODE_BADTOKEN, "Unknown geometric approximation: %s\n", type);
    }
}

void CRendererContext::RiGeometricRepresentation(const char *) {
    // Unimplemented: arbitrary geometric representation is not supported.
    if (CRenderer::netNumServers > 0)
        return;

    error(CODE_INCAPABLE, "Arbitrary geometric representation is not currently supported\n");

    return;
}

void CRendererContext::RiOrientation(const char *orientation) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    if ((strcmp(orientation, RI_OUTSIDE) == 0) || (strcmp(orientation, RI_LH) == 0)) {
        attributes->flags &= ~ATTRIBUTES_FLAGS_INSIDE;
    }
    else if ((strcmp(orientation, RI_INSIDE) == 0) || (strcmp(orientation, RI_RH) == 0)) {
        attributes->flags |= ATTRIBUTES_FLAGS_INSIDE;
    }
    else
        error(CODE_BADTOKEN, "Invalid orientation: %s\n", orientation);
}

void CRendererContext::RiReverseOrientation(void) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;
}

void CRendererContext::RiSides(int nsides) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    if (!((nsides == 1) || (nsides == 2)))
        error(CODE_RANGE, "Invalid number of sides: %d\n", nsides);
    else {

        attributes = getAttributes(TRUE);

        if (nsides == 1)
            attributes->flags &= ~ATTRIBUTES_FLAGS_DOUBLE_SIDED;
        else
            attributes->flags |= ATTRIBUTES_FLAGS_DOUBLE_SIDED;
    }
}

void CRendererContext::RiIdentity(void) {
    CXform *xform;
    float *p0, *p1;
    int nflip;

    switch (addMotion(NULL, 0, "CRendererContext::RiIdentity", p0, p1)) {
        case 0:
            break;
        case 1:
            xform = getXform(TRUE);

            if (CRenderer::world == NULL) {

                xform->identity();

                if (xform->next != NULL) {
                    delete xform->next;
                    xform->next = NULL;
                }
            }
            else {

                movmm(xform->from, CRenderer::world->from);
                movmm(xform->to, CRenderer::world->to);

                if (CRenderer::world->next == NULL) {
                    if (xform->next != NULL) {
                        delete xform->next;
                        xform->next = NULL;
                    }
                }
                else {
                    if (xform->next == NULL)
                        xform->next = new CXform(xform);

                    movmm(xform->next->from, CRenderer::world->next->from);
                    movmm(xform->next->to, CRenderer::world->next->to);
                }
            }

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }

            break;
        case 2:
            xform = getXform(TRUE);

            if (CRenderer::world == NULL) {
                xform->identity();
                if (xform->next != NULL) {
                    delete xform->next;
                    xform->next = NULL;
                }
            }
            else {

                movmm(xform->from, CRenderer::world->from);
                movmm(xform->to, CRenderer::world->to);

                if (CRenderer::world->next == NULL) {
                    movmm(xform->next->from, CRenderer::world->from);
                    movmm(xform->next->to, CRenderer::world->to);

                    if (xform->next != NULL) {
                        delete xform->next;
                        xform->next = NULL;
                    }
                }
                else {
                    if (xform->next == NULL)
                        xform->next = new CXform(xform);
                    movmm(xform->next->from, CRenderer::world->next->from);
                    movmm(xform->next->to, CRenderer::world->next->to);
                }
            }

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }
            break;
        default:
            break;
    }
}

void CRendererContext::RiTransform(float transform[][4]) {
    CXform *xform;
    matrix to0, to1, from;
    float *p0, *p1;
    int nflip;

    // Save the elements
    from[element(0, 0)] = transform[0][0];
    from[element(1, 0)] = transform[0][1];
    from[element(2, 0)] = transform[0][2];
    from[element(3, 0)] = transform[0][3];
    from[element(0, 1)] = transform[1][0];
    from[element(1, 1)] = transform[1][1];
    from[element(2, 1)] = transform[1][2];
    from[element(3, 1)] = transform[1][3];
    from[element(0, 2)] = transform[2][0];
    from[element(1, 2)] = transform[2][1];
    from[element(2, 2)] = transform[2][2];
    from[element(3, 2)] = transform[2][3];
    from[element(0, 3)] = transform[3][0];
    from[element(1, 3)] = transform[3][1];
    from[element(2, 3)] = transform[3][2];
    from[element(3, 3)] = transform[3][3];

    switch (addMotion(from, 16, "CRendererContext::RiTransform", p0, p1)) {
        case 0:
            break;
        case 1:
            if (invertm(to0, p0) == TRUE) {
                error(CODE_MATH, "Singular transformation matrix detected\n");
            }
            else {
                xform = getXform(TRUE);

                if (CRenderer::world == NULL) {
                    movmm(xform->from, p0);
                    movmm(xform->to, to0);

                    if (xform->next != NULL) {
                        delete xform->next;
                        xform->next = NULL;
                    }
                }
                else {
                    CXform *world = CRenderer::world;

                    mulmm(xform->from, world->from, p0);
                    mulmm(xform->to, to0, world->to);

                    if (world->next == NULL) {
                        if (xform->next != NULL) {
                            delete xform->next;
                            xform->next = NULL;
                        }
                    }
                    else {
                        if (xform->next == NULL) {
                            xform->next = new CXform(xform);
                        }

                        mulmm(xform->next->from, world->next->from, p0);
                        mulmm(xform->next->to, to0, world->next->to);
                    }
                }

                // Orientation check
                if (determinantm(xform->from) < 0)
                    nflip = 1;
                else
                    nflip = 0;

                if (nflip != xform->flip) {
                    CAttributes *attributes = getAttributes(TRUE);

                    attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                    xform->flip = nflip;
                }
            }
            break;
        case 2:
            if ((invertm(to0, p0) == TRUE) || (invertm(to1, p1) == TRUE)) {
                error(CODE_MATH, "Singular transformation matrix detected\n");
            }
            else {
                xform = getXform(TRUE);

                if (CRenderer::world == NULL) {
                    movmm(xform->from, p0);
                    movmm(xform->to, to0);
                    if (xform->next == NULL) {
                        xform->next = new CXform(xform);
                    }
                    movmm(xform->next->from, p1);
                    movmm(xform->next->to, to1);
                }
                else {
                    CXform *world = CRenderer::world;

                    mulmm(xform->from, CRenderer::world->from, p0);
                    mulmm(xform->to, to0, CRenderer::world->to);
                    if (xform->next == NULL) {
                        xform->next = new CXform(xform);
                    }

                    if (world->next == NULL) {
                        mulmm(xform->next->from, world->from, p1);
                        mulmm(xform->next->to, to1, world->to);
                    }
                    else {
                        mulmm(xform->next->from, world->next->from, p1);
                        mulmm(xform->next->to, to1, world->next->to);
                    }
                }

                // Orientation check
                if (determinantm(xform->from) < 0)
                    nflip = 1;
                else
                    nflip = 0;

                if (nflip != xform->flip) {
                    CAttributes *attributes = getAttributes(TRUE);

                    attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                    xform->flip = nflip;
                }
            }
            break;
        default:
            break;
    }
}

void CRendererContext::RiConcatTransform(float transform[][4]) {
    CXform *xform;
    matrix tmp;
    matrix to0, to1, from;
    float *p0, *p1;
    int nflip;

    // Save the elements
    from[element(0, 0)] = transform[0][0];
    from[element(1, 0)] = transform[0][1];
    from[element(2, 0)] = transform[0][2];
    from[element(3, 0)] = transform[0][3];
    from[element(0, 1)] = transform[1][0];
    from[element(1, 1)] = transform[1][1];
    from[element(2, 1)] = transform[1][2];
    from[element(3, 1)] = transform[1][3];
    from[element(0, 2)] = transform[2][0];
    from[element(1, 2)] = transform[2][1];
    from[element(2, 2)] = transform[2][2];
    from[element(3, 2)] = transform[2][3];
    from[element(0, 3)] = transform[3][0];
    from[element(1, 3)] = transform[3][1];
    from[element(2, 3)] = transform[3][2];
    from[element(3, 3)] = transform[3][3];

    switch (addMotion(from, 16, "CRendererContext::RiConcatTransform", p0, p1)) {
        case 0:
            break;
        case 1:
            if (invertm(to0, p0) == TRUE) {
                error(CODE_MATH, "Singular transformation matrix detected\n");
            }
            else {
                xform = getXform(TRUE);
                mulmm(tmp, xform->from, p0);
                movmm(xform->from, tmp);

                mulmm(tmp, to0, xform->to);
                movmm(xform->to, tmp);

                if (xform->next != NULL) {
                    mulmm(tmp, xform->next->from, p0);
                    movmm(xform->next->from, tmp);

                    mulmm(tmp, to0, xform->next->to);
                    movmm(xform->next->to, tmp);
                }

                // Orientation check
                if (determinantm(xform->from) < 0)
                    nflip = 1;
                else
                    nflip = 0;

                if (nflip != xform->flip) {
                    CAttributes *attributes = getAttributes(TRUE);

                    attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                    xform->flip = nflip;
                }
            }
            break;
        case 2:
            if ((invertm(to0, p0) == TRUE) || (invertm(to1, p1) == TRUE)) {
                error(CODE_MATH, "Singular transformation matrix detected\n");
            }
            else {
                xform = getXform(TRUE);

                if (xform->next == NULL) {
                    xform->next = new CXform(xform);
                }

                mulmm(tmp, xform->from, p0);
                movmm(xform->from, tmp);

                mulmm(tmp, to0, xform->to);
                movmm(xform->to, tmp);

                mulmm(tmp, xform->next->from, p1);
                movmm(xform->next->from, tmp);

                mulmm(tmp, to1, xform->next->to);
                movmm(xform->next->to, tmp);

                // Orientation check
                if (determinantm(xform->from) < 0)
                    nflip = 1;
                else
                    nflip = 0;

                if (nflip != xform->flip) {
                    CAttributes *attributes = getAttributes(TRUE);

                    attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                    xform->flip = nflip;
                }
            }
            break;
        default:
            break;
    }
}

void CRendererContext::RiPerspective(float fov) {
    CXform *xform;
    matrix to, from, tmp;
    double d;
    float p;
    float *p0, *p1;

    p = fov;

    switch (addMotion(&p, 1, "CRendererContext::RiPerspective", p0, p1)) {
        case 0:
            break;
        case 1:
            xform = getXform(TRUE);

            d = 1 / tan(p0[0] * C_PI / (double)360);

            from[element(0, 0)] = (float)d;
            from[element(0, 1)] = (float)0;
            from[element(0, 2)] = (float)0;
            from[element(0, 3)] = (float)0;

            from[element(1, 0)] = (float)0;
            from[element(1, 1)] = (float)d;
            from[element(1, 2)] = (float)0;
            from[element(1, 3)] = (float)0;

            from[element(2, 0)] = (float)0;
            from[element(2, 1)] = (float)0;
            from[element(2, 2)] = (float)1;
            from[element(2, 3)] = (float)0;

            from[element(3, 0)] = (float)0;
            from[element(3, 1)] = (float)0;
            from[element(3, 2)] = (float)1;
            from[element(3, 3)] = (float)0;

            identitym(to);

            mulmm(tmp, xform->from, from);
            movmm(xform->from, from);

            mulmm(tmp, to, xform->to);
            movmm(xform->to, tmp);

            if (xform->next != NULL) {
                mulmm(tmp, xform->next->from, from);
                movmm(xform->next->from, from);

                mulmm(tmp, to, xform->next->to);
                movmm(xform->next->to, tmp);
            }

            break;
        case 2:
            xform = getXform(TRUE);
            if (xform->next == NULL)
                xform->next = new CXform(xform);

            d = 1 / tan(p0[0] * C_PI / (double)360);

            from[element(0, 0)] = (float)d;
            from[element(0, 1)] = (float)0;
            from[element(0, 2)] = (float)0;
            from[element(0, 3)] = (float)0;
            from[element(1, 0)] = (float)0;
            from[element(1, 1)] = (float)d;
            from[element(1, 2)] = (float)0;
            from[element(1, 3)] = (float)0;
            from[element(2, 0)] = (float)0;
            from[element(2, 1)] = (float)0;
            from[element(2, 2)] = (float)1;
            from[element(2, 3)] = (float)0;
            from[element(3, 0)] = (float)0;
            from[element(3, 1)] = (float)0;
            from[element(3, 2)] = (float)1;
            from[element(3, 3)] = (float)0;

            invertm(to, from);

            mulmm(tmp, xform->from, from);
            movmm(xform->from, from);

            mulmm(tmp, to, xform->to);
            movmm(xform->to, tmp);

            d = 1 / tan(p1[0] * C_PI / (double)360);

            from[element(0, 0)] = (float)d;
            from[element(0, 1)] = (float)0;
            from[element(0, 2)] = (float)0;
            from[element(0, 3)] = (float)0;
            from[element(1, 0)] = (float)0;
            from[element(1, 1)] = (float)d;
            from[element(1, 2)] = (float)0;
            from[element(1, 3)] = (float)0;
            from[element(2, 0)] = (float)0;
            from[element(2, 1)] = (float)0;
            from[element(2, 2)] = (float)1;
            from[element(2, 3)] = (float)0;
            from[element(3, 0)] = (float)0;
            from[element(3, 1)] = (float)0;
            from[element(3, 2)] = (float)1;
            from[element(3, 3)] = (float)0;

            invertm(to, from);

            mulmm(tmp, xform->next->from, from);
            movmm(xform->next->from, from);

            mulmm(tmp, to, xform->next->to);
            movmm(xform->next->to, tmp);
            break;
        default:
            break;
    }
}

void CRendererContext::RiTranslate(float dx, float dy, float dz) {
    CXform *xform;
    vector par;
    float *p0, *p1;

    par[COMP_X] = dx;
    par[COMP_Y] = dy;
    par[COMP_Z] = dz;

    switch (addMotion(par, 3, "CRendererContext::RiTranslate", p0, p1)) {
        case 0:
            break;
        case 1:
            xform = getXform(TRUE);
            xform->translate(p0[COMP_X], p0[COMP_Y], p0[COMP_Z]);
            if (xform->next != NULL)
                xform->next->translate(p0[COMP_X], p0[COMP_Y], p0[COMP_Z]);
            break;
        case 2:
            xform = getXform(TRUE);
            if (xform->next == NULL)
                xform->next = new CXform(xform);

            xform->translate(p0[COMP_X], p0[COMP_Y], p0[COMP_Z]);
            xform->next->translate(p1[COMP_X], p1[COMP_Y], p1[COMP_Z]);
            break;
        default:
            break;
    }

    // Note that there's no orientation check as translation can not change the determinant
}

void CRendererContext::RiRotate(float angle, float dx, float dy, float dz) {
    CXform *xform;
    float tmp[4];
    float *p0, *p1;

    tmp[0] = dx;
    tmp[1] = dy;
    tmp[2] = dz;
    tmp[3] = angle;

    switch (addMotion(tmp, 4, "CRendererContext::RiRotate", p0, p1)) {
        case 0:
            break;
        case 1:
            xform = getXform(TRUE);
            xform->rotate(p0[3], p0[0], p0[1], p0[2]);
            if (xform->next != NULL)
                xform->next->rotate(p0[3], p0[0], p0[1], p0[2]);
            break;
        case 2:
            xform = getXform(TRUE);
            if (xform->next == NULL)
                xform->next = new CXform(xform);
            xform->rotate(p0[3], p0[0], p0[1], p0[2]);
            xform->next->rotate(p1[3], p1[0], p1[1], p1[2]);
            break;
        default:
            break;
    }

    // Rotation does not change determinant's sign
}

void CRendererContext::RiScale(float dx, float dy, float dz) {
    CXform *xform;
    vector tmp;
    float *p0, *p1;
    int nflip;

    if ((dx == 0) || (dy == 0) || (dz == 0)) {
        error(CODE_MATH, "The matrix is uninvertible (scale(%f,%f,%f))\n", dx, dy, dz);
        return;
    }

    tmp[COMP_X] = dx;
    tmp[COMP_Y] = dy;
    tmp[COMP_Z] = dz;

    switch (addMotion(tmp, 3, "CRendererContext::RiScale", p0, p1)) {
        case 0:
            break;
        case 1:
            if ((p0[0] == 0) || (p0[1] == 0) || (p0[2] == 0)) {
                error(CODE_MATH, "The matrix is uninvertible (scale(%f,%f,%f))\n", p0[0], p0[1], p0[2]);
                return;
            }

            xform = getXform(TRUE);
            xform->scale(p0[0], p0[1], p0[2]);
            if (xform->next != NULL)
                xform->next->scale(p0[0], p0[1], p0[2]);

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }
            break;
        case 2:
            if ((p0[0] == 0) || (p0[1] == 0) || (p0[2] == 0)) {
                error(CODE_MATH, "The matrix is uninvertible (scale(%f,%f,%f))\n", p0[0], p0[1], p0[2]);
                return;
            }

            if ((p0[0] == 0) || (p0[1] == 0) || (p0[2] == 0)) {
                error(CODE_MATH, "The matrix is uninvertible (scale(%f,%f,%f))\n", p1[0], p1[1], p1[2]);
                return;
            }

            xform = getXform(TRUE);
            if (xform->next == NULL)
                xform->next = new CXform(xform);
            xform->scale(p0[0], p0[1], p0[2]);
            xform->next->scale(p1[0], p1[1], p1[2]);

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }
            break;
        default:
            break;
    }
}

void CRendererContext::RiSkew(float angle, float dx1, float dy1, float dz1, float dx2, float dy2, float dz2) {
    CXform *xform;
    float tmp[7];
    float *p0, *p1;
    int nflip;

    tmp[0] = angle;
    tmp[1] = dx1;
    tmp[2] = dy1;
    tmp[3] = dz1;
    tmp[4] = dx2;
    tmp[5] = dy2;
    tmp[6] = dz2;

    switch (addMotion(tmp, 7, "CRendererContext::RiSkew", p0, p1)) {
        case 0:
            break;
        case 1:
            xform = getXform(TRUE);
            xform->skew(p0[0], p0[1], p0[2], p0[3], p0[4], p0[5], p0[6]);
            if (xform->next != NULL)
                xform->next->skew(p0[0], p0[1], p0[2], p0[3], p0[4], p0[5], p0[6]);

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }
            break;
        case 2:
            xform = getXform(TRUE);
            if (xform->next == NULL)
                xform->next = new CXform(xform);

            xform->skew(p0[0], p0[1], p0[2], p0[3], p0[4], p0[5], p0[6]);
            xform->next->skew(p1[0], p1[1], p1[2], p1[3], p1[4], p1[5], p1[6]);

            // Orientation check
            if (determinantm(xform->from) < 0)
                nflip = 1;
            else
                nflip = 0;

            if (nflip != xform->flip) {
                CAttributes *attributes = getAttributes(TRUE);

                attributes->flags ^= ATTRIBUTES_FLAGS_INSIDE;

                xform->flip = nflip;
            }
            break;
        default:
            break;
    }
}

void CRendererContext::RiDeformationV(const char *, int, const char *[], const void *[]) {
    // Unimplemented: deformation shaders are not supported.
    if (CRenderer::netNumServers > 0)
        return;

    error(CODE_INCAPABLE, "Arbitrary deformations are not currently supported\n");

    return;
}

void CRendererContext::RiDisplacementV(const char *name, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CShaderInstance *cShader;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);
    if (firstReferenceToken(n, tokens) >= 0) {
        bool refused = false;
        cShader = getShaderWithReferences("RiDisplacement", name, nullptr, SL_DISPLACEMENT, false, n, tokens, params, refused);
        if (refused)
            return;
    }
    else
        cShader = getShader(name, SL_DISPLACEMENT, n, tokens, params);

    attributes->bindDisplacement(ShaderGroupRef::adopt(cShader));
}

void CRendererContext::RiCoordinateSystem(const char *space) {
    CXform *xform;

    xform = getXform(FALSE);

    CRenderer::defineCoordinateSystem(space, xform->from, xform->to);
}

void CRendererContext::RiCoordSysTransform(const char *space) {
    const float *from, *to;
    ECoordinateSystem cSystem;
    CXform *xform;

    xform = getXform(TRUE);

    if (xform != NULL) {
        CRenderer::findCoordinateSystem(space, from, to, cSystem);

        movmm(xform->from, from);
        movmm(xform->to, to);
    }
}

RtPoint *CRendererContext::RiTransformPoints(const char *fromspace, const char *tospace, int npoints, RtPoint *points) {
    const float *from1, *to1;
    const float *from2, *to2;
    ECoordinateSystem cSystem1, cSystem2;

    if (!CRenderer::findCoordinateSystem(fromspace, from1, to1, cSystem1))
        return NULL;
    if (!CRenderer::findCoordinateSystem(tospace, from2, to2, cSystem2))
        return NULL;

    matrix tmp;
    mulmm(tmp, to2, from1);
    for (int i = 0; i < 16; i++)
        if (!isfinite(tmp[i]))
            return NULL;

    for (int i = 0; i < npoints; i++)
        mulmp(points[i], tmp, points[i]);

    return points;
}

void CRendererContext::RiTransformBegin(void) {
    xformBegin();
}

void CRendererContext::RiTransformEnd(void) {
    xformEnd();
}

void CRendererContext::RiAttributeV(const char *name, int n, const char *tokens[], const void *params[]) {
    int i, dummy;
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    if (attributes != NULL) {
        if (strcmp(name, RI_DICE) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_NUMPROBES) == 0) {
                    int *val = (int *)params[i];

                    if ((val[0] < 0) || (val[1] < 0))
                        error(CODE_RANGE, "Invalid number of probes: %dx%d\n", val[0], val[1]);
                    else {
                        attributes->numUProbes = val[0];
                        attributes->numVProbes = val[1];
                    }
                }
                else if (strcmp(tokens[i], RI_MINSUBDIVISION) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 1) || (val[0] > 100000)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MINSUBDIVISION);
                    }
                    else {
                        dummy = val[0];
                    }
                    warning(CODE_BADTOKEN, "Deprecated attribute \"%s\" will be ignored\n", tokens[i]);
                }
                else if (strcmp(tokens[i], RI_MAXSUBDIVISION) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 1) || (val[0] > 100000)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXSUBDIVISION);
                    }
                    else {
                        dummy = val[0];
                    }
                    warning(CODE_BADTOKEN, "Deprecated attribute \"%s\" will be ignored\n", tokens[i]);
                    (void)dummy;
                }
                else if (strcmp(tokens[i], RI_MINSPLITS) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 0) || (val[0] > 100000)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MINSPLITS);
                    }
                    else {
                        attributes->minSplits = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_BOUNDEXPAND) == 0) {
                    const float *val = (const float *)params[i];
                    if ((val[0] < -C_INFINITY) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_BOUNDEXPAND);
                    }
                    else {
                        attributes->rasterExpand = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_BINARY) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_BINARY_DICE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_BINARY_DICE);
                }
                else if (strcmp(tokens[i], RI_RASTERORIENT) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_NONRASTERORIENT_DICE);
                    else
                        attributes->flags |= ATTRIBUTES_FLAGS_NONRASTERORIENT_DICE;
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_DISPLACEMENTBOUND) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_SPHERE) == 0) {
                    float *val = (float *)params[i];

                    attributes->maxDisplacement = val[0];
                }
                else if (strcmp(tokens[i], RI_COORDINATESYSYTEM) == 0) {
                    char *val = ((char **)params[i])[0];

                    if (attributes->maxDisplacementSpace != NULL)
                        free(attributes->maxDisplacementSpace);

                    attributes->maxDisplacementSpace = strdup(val);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_SOLID) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_TESSELLATIONTOLERANCE) == 0) {
                    const float *val = (const float *)params[i];

                    // Retired by spec 021 (FR-023): still accepted and stored,
                    // read by nothing; one notice per frame
                    if (!toleranceNoticeGiven) {
                        warning(CODE_BADTOKEN, "The \"solid\" \"%s\" attribute no longer has any effect\n", RI_TESSELLATIONTOLERANCE);
                        toleranceNoticeGiven = TRUE;
                    }

                    if (val[0] < 0) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_TESSELLATIONTOLERANCE);
                    }
                    else {
                        attributes->tessellationTolerance = val[0];
                    }
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_TRACE) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_DISPLACEMENTS) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_DISPLACEMENTS;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_DISPLACEMENTS);
                }
                else if (strcmp(tokens[i], RI_BIAS) == 0) {
                    const float *val = (const float *)params[i];
                    if ((val[0] < -C_INFINITY) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_BIAS);
                    }
                    else {
                        attributes->bias = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_MAXDIFFUSEDEPTH) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 0) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXDIFFUSEDEPTH);
                    }
                    else {
                        attributes->maxDiffuseDepth = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_MAXSPECULARDEPTH) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 0) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXSPECULARDEPTH);
                    }
                    else {
                        attributes->maxSpecularDepth = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_SAMPLEMOTION) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_SAMPLEMOTION;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_SAMPLEMOTION);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
            // Check the irradiance cache options
        }
        else if (strcmp(name, RI_IRRADIANCE) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_HANDLE) == 0) {
                    const char *val = ((const char **)params[i])[0];
                    if (attributes->irradianceHandle != NULL)
                        free(attributes->irradianceHandle);
                    // An explicit empty string must behave like the unset default
                    // (CAttributes's ctor: strdup("")), not collapse to NULL --
                    // NULL then reaches CRenderer::getCache() as `name`/`mode` and
                    // crashes on strcmp() (GitHub #4).
                    attributes->irradianceHandle = strdup(val);
                }
                else if (strcmp(tokens[i], RI_FILEMODE) == 0) {
                    const char *val = ((const char **)params[i])[0];
                    if (attributes->irradianceHandleMode != NULL)
                        free(attributes->irradianceHandleMode);
                    attributes->irradianceHandleMode = strdup(val);
                }
                else if (strcmp(tokens[i], RI_MAXERROR) == 0) {
                    const float *val = (const float *)params[i];
                    if ((val[0] < 0) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXERROR);
                    }
                    else {
                        attributes->irradianceMaxError = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_MAXPIXELDIST) == 0) {
                    const float *val = (const float *)params[i];
                    if ((val[0] < 0) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_MAXPIXELDIST);
                    }
                    else {
                        attributes->irradianceMaxPixelDistance = val[0];
                    }
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_PHOTON) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_GLOBALMAP) == 0) {
                    if (attributes->globalMapName != NULL)
                        free(attributes->globalMapName);
                    attributes->globalMapName = strdup(((char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_CAUSTICMAP) == 0) {
                    if (attributes->causticMapName != NULL)
                        free(attributes->causticMapName);
                    attributes->causticMapName = strdup(((char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_SHADINGMODEL) == 0) {
                    attributes->shadingModel = CAttributes::findShadingModel(((const char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_IOR) == 0) {
                    float *val = (float *)params[i];
                    if (val[0] < 0) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_IOR);
                    }
                    else {
                        attributes->photonIor[0] = attributes->photonIor[1] = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_IORRANGE) == 0) {
                    float *val = (float *)params[i];
                    if ((val[0] < 0) || (val[1] < 0)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_IORRANGE);
                    }
                    else {
                        attributes->photonIor[0] = val[0];
                        attributes->photonIor[1] = val[1];
                    }
                }
                else if (strcmp(tokens[i], RI_ESTIMATOR) == 0) {
                    const int *val = (const int *)params[i];
                    if ((val[0] < 1) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_ESTIMATOR);
                    }
                    else {
                        attributes->photonEstimator = val[0];
                    }
                }
                else if (strcmp(tokens[i], RI_ILLUMINATEFRONT) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_ILLUMINATE_FRONT_ONLY;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_ILLUMINATE_FRONT_ONLY);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_AREALIGHT) == 0) {
            // Attribute "arealight" (spec 057, FR-018 to FR-020): the object level count and mode, and (at an AreaLightSource) the
            // light level. Same errors as the option: CODE_RANGE naming the value and the setting left alone, CODE_BADTOKEN for a token
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_SAMPLES) == 0) {
                    const int val = ((const int *)params[i])[0];
                    if (val >= 1)
                        attributes->areaLightSamples = val;
                    else
                        error(CODE_RANGE, "Attribute \"%s\" \"%s\" must be at least 1, not %d; keeping the current setting\n", name, tokens[i], val);
                }
                else if (strcmp(tokens[i], RI_MODE) == 0) {
                    const char *val = ((const char **)params[i])[0];
                    EAreaLightMode mode;
                    if (areaLightModeFromName(val, mode))
                        attributes->areaLightMode = mode;
                    else
                        error(CODE_RANGE, "Attribute \"%s\" \"%s\": unknown mode \"%s\" (valid: full, fast, off); keeping the current setting\n", name, tokens[i], val);
                }
                else {
                    // As in RiOptionV: strip an inline declaration and read again; a bare unknown token is an error
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE && strcmp(var.name, tokens[i]) != 0) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_VISIBILITY) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_TRANSMISSION) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE);
                }
                else if (strcmp(tokens[i], RI_CAMERA) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_PRIMARY_VISIBLE);
                }
                else if (strcmp(tokens[i], RI_DIFFUSE) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE);
                }
                else if (strcmp(tokens[i], RI_SPECULAR) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_SPECULAR_VISIBLE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_SPECULAR_VISIBLE);
                }
                else if (strcmp(tokens[i], RI_PHOTON) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags |= ATTRIBUTES_FLAGS_PHOTON_VISIBLE;
                    else
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_PHOTON_VISIBLE);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_SHADE) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_TRANSMISSIONHITMODE) == 0) {
                    attributes->transmissionHitMode = CAttributes::findHitMode(((const char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_DIFFUSEHITMODE) == 0) {
                    attributes->diffuseHitMode = CAttributes::findHitMode(((const char **)params[i])[0]);
                    if (attributes->diffuseHitMode != 'p')
                        warning(CODE_UNIMPLEMENT, "shading of diffuse rays not currently supported\n");
                }
                else if (strcmp(tokens[i], RI_SPECULARHITMODE) == 0) {
                    attributes->specularHitMode = CAttributes::findHitMode(((const char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_CAMERAHITMODE) == 0) {
                    attributes->cameraHitMode = CAttributes::findHitMode(((const char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_SHADERFORMAT) == 0) {
                    attributes->shaderFormat = CAttributes::setShaderFormat(((const char **)params[i])[0]);
                }
                else if (strcmp(tokens[i], RI_CLOSUREMODE) == 0) {
                    // spec 035: the object level mode; a bad value is CODE_RANGE and the previous value is kept (D-2: shaderformat is not changed)
                    const char *val = ((const char **)params[i])[0];
                    EClosureMode mode;
                    if (closureModeFromName(val, mode))
                        attributes->closureMode = mode;
                    else
                        error(CODE_RANGE, "Unknown closuremode: \"%s\" (expected \"color\", \"both\" or \"closures\")\n", val);
                }
                else if (strcmp(tokens[i], RI_SURFACEFALLBACK) == 0) {
                    // spec 042: the object level value; a bad value is CODE_RANGE and the previous value is kept
                    const char *val = ((const char **)params[i])[0];
                    SurfaceFallback mode;
                    if (surfaceFallbackFromName(val, mode))
                        attributes->surfaceFallback = mode;
                    else
                        error(CODE_RANGE, "Unknown surfacefallback: \"%s\" (expected \"emission\", \"hybrid\" or \"error\")\n", val);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_BLOBBY) == 0) {
            // FR-025: the fidelity control for blobby implicit surfaces.
            // Validation of the *value* lives with the primitive, in
            // blobbyCellSizeFromTolerance(), so a scene that sets a silly
            // tolerance far from any Blobby still gets its diagnostic where
            // the geometry is actually built.
            for (i = 0; i < n; i++) {
                CVariable var;
                const char *tokenName = tokens[i];

                // The token may arrive either as the pre-declared bare name
                // or as an inline declaration ("float tolerance"); both
                // forms are legal RIB, so resolve to the bare name first.
                if (parseVariable(&var, NULL, tokens[i]) == TRUE)
                    tokenName = var.name;

                if (strcmp(tokenName, RI_BLOBBYTOLERANCE) == 0) {
                    attributes->blobbyTolerance = ((const float *)params[i])[0];
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        else if (strcmp(name, RI_BOUND) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_DISPLACEMENT) == 0) {
                    const float *val = (const float *)params[i];
                    if ((val[0] < -C_INFINITY) || (val[0] > C_INFINITY)) {
                        error(CODE_RANGE, "Invalid value for \"%s\"\n", RI_DISPLACEMENT);
                    }
                    else {
                        attributes->maxDisplacement = val[0];
                    }
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_IDENTIFIER) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_NAME) == 0) {
                    const char *val = ((const char **)params[i])[0];
                    if (attributes->name != NULL)
                        free(attributes->name);
                    if (val[0] == '\0')
                        attributes->name = NULL;
                    else
                        attributes->name = strdup(val);
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_CULL) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_HIDDEN) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_SHADE_HIDDEN);
                    else
                        attributes->flags |= ATTRIBUTES_FLAGS_SHADE_HIDDEN;
                }
                else if (strcmp(tokens[i], RI_BACKFACING) == 0) {
                    const int *val = (const int *)params[i];
                    if (val[0] != 0)
                        attributes->flags &= ~(ATTRIBUTES_FLAGS_SHADE_BACKFACE);
                    else
                        attributes->flags |= ATTRIBUTES_FLAGS_SHADE_BACKFACE;
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        else if (strcmp(name, RI_USER) == 0) {
            CVariable var;

            for (i = 0; i < n; i++) {
                if (parseVariable(&var, NULL, tokens[i])) {
                    // got an inline declaration
                    attributes->userAttributes.insert(&var, params[i]);
                }
                else {
                    CVariable *cVar = CRenderer::retrieveVariable(tokens[i]);

                    if (cVar != NULL) {
                        attributes->userAttributes.insert(cVar, params[i]);
                    }
                    else {
                        error(CODE_BADTOKEN, "User attribute: \"%s\" is predeclared declared or declared inline\n", name);
                    }
                }
            }
        }
        else if (strcmp(name, RI_TRIMCURVE) == 0) {
            for (i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_SENSE) == 0) {
                    const char *val = ((const char **)params[i])[0];
                    if (strcmp(val, RI_OUTSIDE) == 0) {
                        attributes->trimSense = TS_OUTSIDE;
                    }
                    else if (strcmp(val, RI_INSIDE) == 0) {
                        attributes->trimSense = TS_INSIDE;
                    }
                    else {
                        error(CODE_BADTOKEN, "Invalid value for \"%s\": \"%s\"\n", RI_SENSE, val);
                    }
                }
                else {
                    CVariable var;
                    if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                        RiAttribute(name, var.name, params[i], RI_NULL);
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                    }
                }
            }
        }
        /*
        else if (strcmp(name, RI_SHADE) == 0) {
            for (i = 0; i < n; i++) {
                CVariable var;
                if (parseVariable(&var, NULL, tokens[i]) == TRUE) {
                    if (strcmp(var.name, RI_SHADERTYPE) == 0) {
                        const char *val = ((const char **)params[i])[0];
                        if (attributes->shaderType != NULL)
                            free(attributes->shaderType);

                        // Validate: only "slo" or "rslo" allowed
                        if (strcmp(val, "slo") == 0 || strcmp(val, "rslo") == 0) {
                            attributes->shaderType = strdup(val);
                        }
                        else {
                            warning(CODE_BADTOKEN, "Invalid shadertype '%s'; must be 'slo' or 'rslo'. Using default 'slo'.", val);
                            attributes->shaderType = strdup("slo");
                        }
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, var.name);
                    }
                }
                else {
                    error(CODE_BADTOKEN, "Unknown %s attribute: \"%s\"\n", name, tokens[i]);
                }
            }
        }
        */
        else {
            error(CODE_BADTOKEN, "Unknown attribute: \"%s\"\n", name);
        }
    }
}

void CRendererContext::RiPolygonV(int nvertices, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    CPl *pl;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    pl = parseParameterList(1, nvertices, 0, nvertices, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "RiPolygon", p0, p1)) {
        case 0:
            delete pl;
            return;
            break;
        case 1:
            // Restore the parameters
            if (pl->data0 != p0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);
            break;
    }

    int *vertices = (int *)alloca(nvertices * sizeof(int));
    int i;

    for (i = 0; i < nvertices; i++) {
        vertices[i] = i;
    }

    i = 1;

    addObject(new CPolygonMesh(attributes, xform, pl, 1, &i, &nvertices, vertices));
}

void CRendererContext::RiGeneralPolygonV(int nloops, int *nverts, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    CPl *pl;
    int i, nvertices;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    nvertices = 0;
    for (i = 0; i < nloops; i++) {
        nvertices += nverts[i];
    }

    pl = parseParameterList(1, nvertices, 0, nvertices, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "RiGeneralPolygon", p0, p1)) {
        case 0:
            delete pl;
            return;
            break;
        case 1:
            if (pl->data0 != p0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            break;
        case 2:
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);
            break;
    }

    // Get the core and allocate the polygon
    int *vertices = (int *)alloca(nvertices * sizeof(int));

    for (i = 0; i < nvertices; i++) {
        vertices[i] = i;
    }

    addObject(new CPolygonMesh(attributes, xform, pl, 1, &nloops, nverts, vertices));
}

void CRendererContext::RiPointsPolygonsV(int npolys, int *nverts, int *verts, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    CPl *pl;
    int i, nvertices, mvertex;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    nvertices = 0;
    mvertex = 0;

    for (i = 0; i < npolys; i++) {
        nvertices += nverts[i];
    }

    for (i = 0; i < nvertices; i++) {
        if (verts[i] > mvertex) {
            mvertex = verts[i];
        }
    }

    pl = parseParameterList(npolys, mvertex + 1, 0, nvertices, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "RiPointsPolygons", p0, p1)) {
        case 0:
            delete pl;
            return;
            break;
        case 1:
            // Restore the parameters
            if (pl->data0 != p0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);

            break;
        default:
            break;
    }

    // Get the core and allocate the polygon
    arenaBegin(globalArena);

    int *nloops = (int *)ralloc(npolys * sizeof(int), globalArena);
    int i;

    for (i = 0; i < npolys; i++) {
        nloops[i] = 1;
    }

    addObject(new CPolygonMesh(attributes, xform, pl, npolys, nloops, nverts, verts));

    arenaEnd(globalArena);
}

void CRendererContext::RiPointsGeneralPolygonsV(int npolys, int *nloops, int *nverts, int *verts, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    CPl *pl;
    int i, j, k;

    int sloops;      // The size of the loops array
    int sverts;      // The size of the verts array
    int numVertices; // The number of vertices

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    sloops = npolys;
    sverts = 0;
    numVertices = 0;
    k = 0;

    for (i = 0; i < sloops; i++) {
        for (j = 0; j < nloops[i]; j++, k++) {
            sverts += nverts[k];
        }
    }

    for (i = 0; i < sverts; i++) {
        if (verts[i] > numVertices) {
            numVertices = verts[i];
        }
    }

    pl = parseParameterList(npolys, numVertices + 1, 0, sverts, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "RiPointsGeneralPolygons", p0, p1)) {
        case 0:
            delete pl;
            return;
            break;
        case 1:
            // Restore the parameters
            if (pl->data0 != p0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);

            break;
        default:
            break;
    }

    addObject(new CPolygonMesh(attributes, xform, pl, npolys, nloops, nverts, verts));
}

void CRendererContext::RiBasis(float ubasis[][4], int ustep, float vbasis[][4], int vstep) {
    CAttributes *attributes;
    matrix mtmp;
    int i, j;

    // This is used in the client to parse the rib so we
    //  must not bail out when neterendering...

    attributes = getAttributes(TRUE);

    attributes->uStep = ustep;
    attributes->vStep = vstep;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            mtmp[element(i, j)] = ubasis[j][i];
    movmm(attributes->uBasis, mtmp);

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            mtmp[element(i, j)] = vbasis[j][i];
    movmm(attributes->vBasis, mtmp);
}

#define correct3begin(xv, yv)                                                                           \
    {                                                                                                   \
        int i;                                                                                          \
        const char **newTokens = (const char **)ralloc(n * sizeof(char *), globalArena);    \
        memcpy(newTokens, tokens, n * sizeof(char *));                                                  \
        tokens = newTokens;                                                                             \
        for (i = 0; i < n; i++) {                                                                       \
            if (strcmp(tokens[i], RI_PZ) == 0) {                                                        \
                float *newData = (float *)ralloc(xv * yv * 3 * sizeof(float), globalArena); \
                float *oldData = (float *)params[i];                                                    \
                int x, y;                                                                               \
                params[i] = (char *)newData;                                                            \
                tokens[i] = (char *)RI_P;                                                               \
                                                                                                        \
                for (y = 0; y < yv; y++) {                                                              \
                    for (x = 0; x < xv; x++) {                                                          \
                        *newData++ = x / (float)(xv - 1);                                               \
                        *newData++ = y / (float)(yv - 1);                                               \
                        *newData++ = *oldData++;                                                        \
                    }                                                                                   \
                }                                                                                       \
            }                                                                                           \
            else if (strcmp(tokens[i], RI_PW) == 0) {                                                   \
                float *newData = (float *)ralloc(xv * yv * 3 * sizeof(float), globalArena); \
                float *oldData = (float *)params[i];                                                    \
                int x, y;                                                                               \
                params[i] = (char *)newData;                                                            \
                tokens[i] = (char *)RI_P;                                                               \
                                                                                                        \
                for (y = 0; y < yv; y++) {                                                              \
                    for (x = 0; x < xv; x++) {                                                          \
                        *newData++ = oldData[0] / oldData[3];                                           \
                        *newData++ = oldData[1] / oldData[3];                                           \
                        *newData++ = oldData[2] / oldData[3];                                           \
                        oldData += 4;                                                                   \
                    }                                                                                   \
                }                                                                                       \
            }                                                                                           \
        }                                                                                               \
    }

#define correct3cbegin(xv)                                                                           \
    {                                                                                                \
        int i;                                                                                       \
        const char **newTokens = (const char **)ralloc(n * sizeof(char *), globalArena); \
        memcpy(newTokens, tokens, n * sizeof(char *));                                               \
        tokens = newTokens;                                                                          \
        for (i = 0; i < n; i++) {                                                                    \
            if (strcmp(tokens[i], RI_PW) == 0) {                                                     \
                float *newData = (float *)ralloc(xv * 3 * sizeof(float), globalArena);   \
                float *oldData = (float *)params[i];                                                 \
                int x;                                                                               \
                params[i] = (char *)newData;                                                         \
                tokens[i] = (char *)RI_P;                                                            \
                                                                                                     \
                for (x = 0; x < xv; x++) {                                                           \
                    *newData++ = oldData[0] / oldData[3];                                            \
                    *newData++ = oldData[1] / oldData[3];                                            \
                    *newData++ = oldData[2] / oldData[3];                                            \
                    oldData += 4;                                                                    \
                }                                                                                    \
            }                                                                                        \
        }                                                                                            \
    }

#define correct4begin(xv, yv)                                                                           \
    {                                                                                                   \
        int i;                                                                                          \
        const char **newTokens = (const char **)ralloc(n * sizeof(char *), globalArena);    \
        memcpy(newTokens, tokens, n * sizeof(char *));                                                  \
        tokens = newTokens;                                                                             \
        for (i = 0; i < n; i++) {                                                                       \
            if (strcmp(tokens[i], RI_PZ) == 0) {                                                        \
                float *newData = (float *)ralloc(xv * yv * 4 * sizeof(float), globalArena); \
                float *oldData = (float *)params[i];                                                    \
                int x, y;                                                                               \
                params[i] = (char *)newData;                                                            \
                tokens[i] = (char *)RI_PW;                                                              \
                                                                                                        \
                for (y = 0; y < yv; y++) {                                                              \
                    for (x = 0; x < xv; x++) {                                                          \
                        *newData++ = x / (float)(xv - 1);                                               \
                        *newData++ = y / (float)(yv - 1);                                               \
                        *newData++ = *oldData++;                                                        \
                        *newData++ = 1;                                                                 \
                    }                                                                                   \
                }                                                                                       \
            }                                                                                           \
            else if (strcmp(tokens[i], RI_P) == 0) {                                                    \
                float *newData = (float *)ralloc(xv * yv * 4 * sizeof(float), globalArena); \
                float *oldData = (float *)params[i];                                                    \
                int x, y;                                                                               \
                params[i] = (char *)newData;                                                            \
                tokens[i] = (char *)RI_PW;                                                              \
                                                                                                        \
                for (y = 0; y < yv; y++) {                                                              \
                    for (x = 0; x < xv; x++) {                                                          \
                        *newData++ = *oldData++;                                                        \
                        *newData++ = *oldData++;                                                        \
                        *newData++ = *oldData++;                                                        \
                        *newData++ = 1;                                                                 \
                    }                                                                                   \
                }                                                                                       \
            }                                                                                           \
        }                                                                                               \
    }

void CRendererContext::RiPatchV(const char *type, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    int uver, vver;
    int degree;
    CPl *pl;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    if (strcmp(type, RI_BILINEAR) == 0) {
        degree = 1;
        uver = 2;
        vver = 2;
    }
    else if (strcmp(type, RI_BICUBIC) == 0) {
        degree = 3;
        uver = 4;
        vver = 4;
    }
    else {
        error(CODE_BADTOKEN, "Unknown patch type: %s\n", type);
        return;
    }

    arenaBegin(globalArena);

    correct3begin(uver, vver);

    pl = parseParameterList(1, uver * vver, 4, 0, n, tokens, params, RI_P, 0, attributes);

    if (pl != NULL) {
        // We have the core
        switch (addMotion(pl->data0, pl->dataSize, "RiPatch", p0, p1)) {
            case 0:
                delete pl;
                break;
            case 1:
                // Restore the parameters
                if (pl->data0 != p0)
                    memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

                addObject(new CPatchMesh(attributes, xform, pl, degree, uver, vver, FALSE, FALSE));

                break;
            case 2:
                // Restore the parameters
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
                pl->append(p1);

                addObject(new CPatchMesh(attributes, xform, pl, degree, uver, vver, FALSE, FALSE));
                break;
            default:
                break;
        }
    }

    arenaEnd(globalArena);
}

void CRendererContext::RiPatchMeshV(const char *type, int nu, const char *uwrap, int nv, const char *vwrap, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    int uw, vw;
    int upatches, vpatches;
    CPl *pl;
    int numVertex, numVarying, numUniform;
    int degree;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    if (strcmp(uwrap, RI_PERIODIC) == 0) {
        uw = TRUE;
    }
    else if ((strcmp(uwrap, RI_NONPERIODIC) == 0) || (strcmp(uwrap, RI_NOWRAP) == 0)) {
        uw = FALSE;
    }
    else {
        error(CODE_BADTOKEN, "Wrapping mode unrecognized: \"%s\"\n", uwrap);
        return;
    }

    if (strcmp(vwrap, RI_PERIODIC) == 0) {
        vw = TRUE;
    }
    else if ((strcmp(vwrap, RI_NONPERIODIC) == 0) || (strcmp(vwrap, RI_NOWRAP) == 0)) {
        vw = FALSE;
    }
    else {
        error(CODE_BADTOKEN, "Wrapping mode unrecognized: \"%s\"\n", vwrap);
        return;
    }

    if (strcmp(type, RI_BICUBIC) == 0) {
        degree = 3;

        if (uw) {
            if ((nu % attributes->uStep) != 0) {
                error(CODE_MISSINGDATA, "Unexpected number of u vertices\n");
                return;
            }

            upatches = (nu) / attributes->uStep;
        }
        else {
            if (((nu - 4) % attributes->uStep) != 0) {
                error(CODE_MISSINGDATA, "Unexpected number of u vertices\n");
                return;
            }

            upatches = ((nu - 4) / attributes->uStep) + 1;
        }

        if (vw) {
            if ((nv % attributes->vStep) != 0) {
                error(CODE_MISSINGDATA, "Unexpected number of v vertices\n");
                return;
            }

            vpatches = (nv) / attributes->vStep;
        }
        else {
            if (((nv - 4) % attributes->vStep) != 0) {
                error(CODE_MISSINGDATA, "Unexpected number of v vertices\n");
                return;
            }

            vpatches = ((nv - 4) / attributes->vStep) + 1;
        }

        numVertex = nu * nv;
        numVarying = (upatches + 1 - uw) * (vpatches + 1 - vw);
        numUniform = upatches * vpatches;
    }
    else if (strcmp(type, RI_BILINEAR) == 0) {
        degree = 1;
        if (uw)
            upatches = nu;
        else
            upatches = nu - 1;

        if (vw)
            vpatches = nv;
        else
            vpatches = nv - 1;

        numVertex = nu * nv;
        numVarying = nu * nv;
        numUniform = upatches * vpatches;
    }
    else {
        error(CODE_BADTOKEN, "Unknown patch type: %s\n", type);
        return;
    }

    arenaBegin(globalArena);

    correct3begin(nu, nv);

    xform = getXform(FALSE);
    pl = parseParameterList(numUniform, numVertex, numVarying, 0, n, tokens, params, RI_P, 0, attributes);

    if (pl != NULL) {
        // We have the core
        switch (addMotion(pl->data0, pl->dataSize, "RiPatchMesh", p0, p1)) {
            case 0:
                delete pl;
                break;
            case 1:
                // Restore the parameters
                if (pl->data0 != p0)
                    memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

                addObject(new CPatchMesh(attributes, xform, pl, degree, nu, nv, uw, vw));

                break;
            case 2:
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
                pl->append(p1);

                addObject(new CPatchMesh(attributes, xform, pl, degree, nu, nv, uw, vw));

                break;
        }
    }

    arenaEnd(globalArena);
}

void CRendererContext::RiNuPatchV(int nu, int uorder, float *uknot, float /*umin*/, float /*umax*/, int nv, int vorder, float *vknot, float /*vmin*/, float /*vmax*/, int n, const char *tokens[], const void *params[]) {
    // Partial: NURBS patch created; umin/umax/vmin/vmax knot-range clamps are accepted per spec but not applied.
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    int upatches, vpatches;
    CPl *pl;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    arenaBegin(globalArena);

    correct4begin(nu, nv);

    upatches = nu - uorder + 1;
    vpatches = nv - vorder + 1;

    pl = parseParameterList(upatches * vpatches, nu * nv, (upatches + 1) * (vpatches + 1), 0, n, tokens, params, RI_PW, 0, attributes);

    if (pl != NULL) {
        // We have the core
        switch (addMotion(pl->data0, pl->dataSize, "RiNuPatch", p0, p1)) {
            case 0:
                delete pl;
                break;
            case 1:
                // Restore the parameters
                if (pl->data0 != p0)
                    memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

                addObject(new CNURBSPatchMesh(attributes, xform, pl, nu, nv, uorder, vorder, uknot, vknot));

                break;
            case 2:
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
                pl->append(p1);

                addObject(new CNURBSPatchMesh(attributes, xform, pl, nu, nv, uorder, vorder, uknot, vknot));

                break;
            default:
                break;
        }
    }

    arenaEnd(globalArena);
}

void CRendererContext::RiTrimCurve(int nloops, int *ncurves, int *order, float *knot, float *amin, float *amax, int *n, float *u, float *v, float *w) {
    CAttributes *attributes;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(TRUE);

    if (attributes->pendingTrimLoops != NULL) {
        delete[] attributes->pendingTrimLoops;
        attributes->pendingTrimLoops = NULL;
        attributes->numPendingTrimLoops = 0;
    }

    if (nloops <= 0)
        return;

    CTrimLoop *loops = new CTrimLoop[nloops];
    int knotOffset = 0, ptOffset = 0, curveIndex = 0;

    for (int i = 0; i < nloops; i++) {
        int curveCount = ncurves[i];

        loops[i].curveCount = curveCount;
        loops[i].order = new int[curveCount];
        loops[i].min = new double[curveCount];
        loops[i].max = new double[curveCount];
        loops[i].n = new int[curveCount];

        int loopKnotCount = 0, loopPointCount = 0;
        for (int c = 0; c < curveCount; c++) {
            loops[i].order[c] = order[curveIndex + c];
            loops[i].min[c] = amin[curveIndex + c];
            loops[i].max[c] = amax[curveIndex + c];
            loops[i].n[c] = n[curveIndex + c];
            loopKnotCount += n[curveIndex + c] + order[curveIndex + c];
            loopPointCount += n[curveIndex + c];
        }

        loops[i].knot = new double[loopKnotCount];
        loops[i].u = new double[loopPointCount];
        loops[i].v = new double[loopPointCount];
        loops[i].w = new double[loopPointCount];

        for (int k = 0; k < loopKnotCount; k++)
            loops[i].knot[k] = knot[knotOffset + k];
        for (int p = 0; p < loopPointCount; p++) {
            loops[i].u[p] = u[ptOffset + p];
            loops[i].v[p] = v[ptOffset + p];
            loops[i].w[p] = w[ptOffset + p];
        }

        knotOffset += loopKnotCount;
        ptOffset += loopPointCount;
        curveIndex += curveCount;
    }

    attributes->numPendingTrimLoops = nloops;
    attributes->pendingTrimLoops = loops;
}

void CRendererContext::RiCurvesV(const char *d, int ncurves, int nverts[], const char *w, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CXform *xform;
    float *p0, *p1;
    int numVertices, numVaryings;
    int i;
    int degree, wrap;
    CPl *pl;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);

    if (strcmp(d, RI_LINEAR) == 0) {
        degree = 1;

        if (strcmp(w, RI_PERIODIC) == 0) {
            for (numVertices = 0, numVaryings = 0, i = 0; i < ncurves; i++) {
                numVertices += nverts[i];
                numVaryings += nverts[i];
            }

            wrap = TRUE;
        }
        else {
            for (numVertices = 0, numVaryings = 0, i = 0; i < ncurves; i++) {
                numVertices += nverts[i];
                numVaryings += nverts[i];
            }

            wrap = FALSE;
        }
    }
    else if (strcmp(d, RI_CUBIC) == 0) {
        degree = 3;

        if (strcmp(w, RI_PERIODIC) == 0) {
            for (numVertices = 0, numVaryings = 0, i = 0; i < ncurves; i++) {
                numVertices += nverts[i];
                numVaryings += (nverts[i] - 4) / attributes->vStep + 1;
            }

            wrap = TRUE;
        }
        else {
            for (numVertices = 0, numVaryings = 0, i = 0; i < ncurves; i++) {
                numVertices += nverts[i];
                numVaryings += (nverts[i] - 4) / attributes->vStep + 2;
            }

            wrap = FALSE;
        }
    }
    else {
        error(CODE_BADTOKEN, "Unknown curve degree: \"%s\"\n", d);
        return;
    }

    arenaBegin(globalArena);

    correct3cbegin(numVertices);

    pl = parseParameterList(ncurves, numVertices, numVaryings, 0, n, tokens, params, RI_P, 0, attributes);
    if (pl == NULL)
        return;

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "CRendererContext::RiCurves", p0, p1)) {
        case 0:
            if (pl != NULL)
                delete pl;
            break;
        case 1:
            if (p0 != pl->data0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

            addObject(new CCurveMesh(attributes, xform, pl, degree, numVertices, ncurves, nverts, wrap));

            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);

            addObject(new CCurveMesh(attributes, xform, pl, degree, numVertices, ncurves, nverts, wrap));

            break;
        default:
            break;
    }

    arenaEnd(globalArena);
}

#undef correct3begin
#undef correct4begin
#undef correct3cbegin

void CRendererContext::RiSphereV(float radius, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;
    float tmp;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);
    xform = getXform(FALSE);

    checkGeometryOrDiscard();

    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(4 * sizeof(float), globalArena);
        dataSize = 4;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 4) * sizeof(float), globalArena);
        dataSize = 4 + pl->dataSize;
        memcpy(&data[4], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = radius;
    data[1] = zmin;
    data[2] = zmax;
    data[3] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiSphere", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a sphere ?
            if ((p0[0] != 0) &&
                (p0[1] != p0[2]) &&
                (p0[3] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                tmp = absf(p0[0]);
                float clampedP01;
                if (p0[1] < -tmp) {
                    clampedP01 = -tmp;
                }
                else {
                    clampedP01 = p0[1];
                }
                if (clampedP01 > tmp) {
                    p0[1] = tmp;
                }
                else {
                    p0[1] = clampedP01;
                }
                float clampedP02;
                if (p0[2] < -tmp) {
                    clampedP02 = -tmp;
                }
                else {
                    clampedP02 = p0[2];
                }
                if (clampedP02 > tmp) {
                    p0[2] = tmp;
                }
                else {
                    p0[2] = clampedP02;
                }
                p0[1] = (float)asin(p0[1] / p0[0]);
                p0[2] = (float)asin(p0[2] / p0[0]);

                addObject(new CSphere(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3])));
            }
            break;
        case 2:

            // Do we have a moving sphere ?
            if (((p0[0] != 0) || (p1[0] != 0)) &&
                ((p0[1] != p0[2]) || (p1[1] != p1[2])) &&
                ((p0[3] != 0) || (p1[3] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 4);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                tmp = absf(p0[0]);
                float clampedP01;
                if (p0[1] < -tmp) {
                    clampedP01 = -tmp;
                }
                else {
                    clampedP01 = p0[1];
                }
                if (clampedP01 > tmp) {
                    p0[1] = tmp;
                }
                else {
                    p0[1] = clampedP01;
                }
                float clampedP02;
                if (p0[2] < -tmp) {
                    clampedP02 = -tmp;
                }
                else {
                    clampedP02 = p0[2];
                }
                if (clampedP02 > tmp) {
                    p0[2] = tmp;
                }
                else {
                    p0[2] = clampedP02;
                }
                p0[1] = (float)asin(p0[1] / p0[0]);
                p0[2] = (float)asin(p0[2] / p0[0]);

                tmp = absf(p0[1]);
                float clampedP11;
                if (p1[1] < -tmp) {
                    clampedP11 = -tmp;
                }
                else {
                    clampedP11 = p1[1];
                }
                if (clampedP11 > tmp) {
                    p1[1] = tmp;
                }
                else {
                    p1[1] = clampedP11;
                }
                float clampedP12;
                if (p1[2] < -tmp) {
                    clampedP12 = -tmp;
                }
                else {
                    clampedP12 = p1[2];
                }
                if (clampedP12 > tmp) {
                    p1[2] = tmp;
                }
                else {
                    p1[2] = clampedP12;
                }
                p1[1] = (float)asin(p1[1] / p1[0]);
                p1[2] = (float)asin(p1[2] / p1[0]);

                addObject(new CSphere(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3]), p1[0], p1[1], p1[2], (float)radians(p1[3])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiConeV(float height, float radius, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(3 * sizeof(float), globalArena);
        dataSize = 3;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 3) * sizeof(float), globalArena);
        dataSize = 3 + pl->dataSize;
        memcpy(&data[3], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = radius;
    data[1] = height;
    data[2] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiCone", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a cone ?
            if ((p0[0] != 0) &&
                (p0[2] != 0)) {
                if (pl != NULL)
                    memcpy(pl->data0, &p0[3], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CCone(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2])));
            }
            break;
        case 2:

            // Do we have a moving cone ?
            if (((p0[0] != 0) || (p1[0] != 0)) &&
                ((p0[2] != 0) || (p1[2] != 0))) {
                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[3], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 3);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CCone(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2]), p1[0], p1[1], (float)radians(p1[2])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiCylinderV(float radius, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(4 * sizeof(float), globalArena);
        dataSize = 4;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 4) * sizeof(float), globalArena);
        dataSize = 4 + pl->dataSize;
        memcpy(&data[4], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = radius;
    data[1] = zmin;
    data[2] = zmax;
    data[3] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiCylinder", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a cylinder ?
            if ((p0[0] != 0) &&
                (p0[1] != p0[2]) &&
                (p0[3] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CCylinder(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3])));
            }
            break;
        case 2:

            // Do we have a moving cylinder ?
            if (((p0[0] != 0) || (p1[0] != 0)) &&
                ((p0[1] != p0[2]) || (p1[1] != p1[2])) &&
                ((p0[3] != 0) || (p1[3] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 4);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CCylinder(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3]), p1[0], p1[1], p1[2], (float)radians(p1[3])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiHyperboloidV(float *point1, float *point2, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;
    vector D0, D1;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(7 * sizeof(float), globalArena);
        dataSize = 7;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 7) * sizeof(float), globalArena);
        dataSize = 7 + pl->dataSize;
        memcpy(&data[7], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = point1[0];
    data[1] = point1[1];
    data[2] = point1[2];
    data[3] = point2[0];
    data[4] = point2[1];
    data[5] = point2[2];
    data[6] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiHyperboloid", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a hyperboloid ?
            subvv(D0, p0 + 3, p0);
            if ((dotvv(D0, D0) != 0) &&
                (p0[6] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[7], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CHyperboloid(attributes, xform, parameters, parametersF, &p0[0], &p0[3], (float)radians(p0[6])));
            }
            break;
        case 2:

            // Do we have a moving hyperboloid ?
            subvv(D0, p0 + 3, p0);
            subvv(D1, p1 + 3, p1);
            if (((dotvv(D0, D0) != 0) || (dotvv(D1, D1) != 0)) &&
                ((p0[6] != 0) || (p1[6] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[7], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 7);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CHyperboloid(attributes, xform, parameters, parametersF, &p0[0], &p0[3], (float)radians(p0[6]), &p1[0], &p1[3], (float)radians(p1[6])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiParaboloidV(float radius, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(4 * sizeof(float), globalArena);
        dataSize = 4;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 4) * sizeof(float), globalArena);
        dataSize = 4 + pl->dataSize;
        memcpy(&data[4], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = radius;
    data[1] = zmin;
    data[2] = zmax;
    data[3] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiParaboloid", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a paraboloid ?
            if ((p0[0] != 0) &&
                (p0[1] != p0[2]) &&
                (p0[3] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                if (p0[1] != p0[2])
                    addObject(new CParaboloid(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3])));
            }
            break;
        case 2:

            // Do we have a moving paraboloid ?
            if (((p0[0] != 0) || (p1[0] != 0)) &&
                ((p0[1] != p0[2]) || (p1[1] != p1[2])) &&
                ((p0[3] != 0) || (p1[3] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[4], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 4);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                if ((p0[1] != p0[2]) || (p1[1] != p1[2]))
                    addObject(new CParaboloid(attributes, xform, parameters, parametersF, p0[0], p0[1], p0[2], (float)radians(p0[3]), p1[0], p1[1], p1[2], (float)radians(p1[3])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiDiskV(float height, float radius, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(3 * sizeof(float), globalArena);
        dataSize = 3;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 3) * sizeof(float), globalArena);
        dataSize = 3 + pl->dataSize;
        memcpy(&data[3], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = radius;
    data[1] = height;
    data[2] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiDisk", p0, p1)) {
        case 0:
            break;
        case 1:

            // Do we have a disk ?
            if ((p0[0] != 0) &&
                (p0[2] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[3], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CDisk(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2])));
            }
            break;
        case 2:

            // Do we have a moving disk ?
            if (((p0[0] != 0) || (p1[0] != 0)) &&
                ((p0[2] != 0) | (p1[2] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[3], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 3);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CDisk(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2]), p1[0], p1[1], (float)radians(p1[2])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiTorusV(float majorrad, float minorrad, float phimin, float phimax, float thetamax, int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;
    float *data;
    int dataSize;
    CPl *pl;
    CParameter *parameters;
    unsigned int parametersF;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, 0, 4, 0, n, tokens, params, NULL, PL_VERTEX_TO_VARYING, attributes);

    arenaBegin(globalArena);

    if (pl == NULL) {
        data = (float *)ralloc(5 * sizeof(float), globalArena);
        dataSize = 5;
        parametersF = 0;
    }
    else {
        data = (float *)ralloc((pl->dataSize + 5) * sizeof(float), globalArena);
        dataSize = 5 + pl->dataSize;
        memcpy(&data[5], pl->data0, pl->dataSize * sizeof(float));
        parametersF = pl->parameterUsage();
    }

    data[0] = minorrad;
    data[1] = majorrad;
    data[2] = phimin;
    data[3] = phimax;
    data[4] = thetamax;

    // We have the core
    switch (addMotion(data, dataSize, "CRendererContext::RiTorus", p0, p1)) {
        case 0:
            break;
        case 1:
            // Do we have a torus ?
            if ((p0[0] != p0[1]) &&
                (p0[2] != p0[3]) &&
                (p0[4] != 0)) {

                if (pl != NULL)
                    memcpy(pl->data0, &p0[5], sizeof(float) * pl->dataSize);

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CToroid(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2]), (float)radians(p0[3]), (float)radians(p0[4])));
            }
            break;
        case 2:
            // Do we have a torus ?
            if (((p0[0] != p0[1]) || (p1[0] != p1[1])) &&
                ((p0[2] != p0[3]) || (p1[2] != p1[3])) &&
                ((p0[4] != 0) || (p1[4] != 0))) {

                // Restore the parameters
                if (pl != NULL) {
                    memcpy(pl->data0, &p0[5], sizeof(float) * pl->dataSize);
                    pl->append(p1 + 5);
                }

                parameters = pl->uniform(0, NULL);
                parameters = pl->varying(0, 1, 2, 3, parameters);
                ;

                addObject(new CToroid(attributes, xform, parameters, parametersF, p0[0], p0[1], (float)radians(p0[2]), (float)radians(p0[3]), (float)radians(p0[4]), p1[0], p1[1], (float)radians(p1[2]), (float)radians(p1[3]), (float)radians(p1[4])));
            }
            break;
        default:
            break;
    }

    if (pl != NULL)
        delete pl;

    arenaEnd(globalArena);
}

void CRendererContext::RiProcedural(void *data, float *bound, void (*subdivfunc)(void *, float), void (*freefunc)(void *)) {
    CDelayedObject *cObject;
    CXform *xform;
    CAttributes *attributes;
    vector bmin, bmax;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    // Inside an open solid block, addObject() captures the procedural as a leaf;
    // it expands when the solid's instance is first used (spec 021, FR-024)
    if ((xform != NULL) && (attributes != NULL)) {
        bmin[COMP_X] = bound[0];
        bmax[COMP_X] = bound[1];
        bmin[COMP_Y] = bound[2];
        bmax[COMP_Y] = bound[3];
        bmin[COMP_Z] = bound[4];
        bmax[COMP_Z] = bound[5];

        cObject = new CDelayedObject(attributes, xform, bmin, bmax, subdivfunc, freefunc, data);

        addObject(cObject);
    }
}

void CRendererContext::RiGeometryV(const char *type, int n, const char *tokens[], const void *params[]) {
    if (CRenderer::netNumServers > 0)
        return;

    if (strcmp(type, "implicit") == 0) {
        int i;
        const char *name = NULL;
        int frame = currentOptions->frame;
        float stepSize = (float)0.1;
        float scaleFactor = (float)0.5;
        CAttributes *attributes = getAttributes(FALSE);

        checkGeometryOrDiscard();

        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], "file") == 0) {
                name = ((const char **)params[i])[0];
            }
            else if (strcmp(tokens[i], "frame") == 0) {
                frame = (int)((float *)params[i])[0];
            }
            else if (strcmp(tokens[i], "stepSize") == 0) {
                stepSize = ((float *)params[i])[0];
            }
            else if (strcmp(tokens[i], "scaleFactor") == 0) {
                scaleFactor = ((float *)params[i])[0];
            }
            else {
                CVariable var;

                if (parseVariable(&var, NULL, tokens[i])) {
                    tokens[i] = var.name;
                    i--;
                }
                else {
                    error(CODE_BADTOKEN, "Unrecognized implicit parameter: %s\n", tokens[i]);
                }
            }
        }

        if (name == NULL) {
            error(CODE_BADTOKEN, "Implicit geometry requires a DSO name\n");
        }
        else {
            char location[OS_MAX_PATH_LENGTH];

            if (CRenderer::locateFileEx(location, name, osModuleExtension, currentOptions->proceduralPath)) {
                // The Procedures module loads and checks the module; it reports a failure and returns NULL
                CImplicitModule *module = acquireImplicitModule(location, name);
                CObject *cObject = new CImplicit(getAttributes(FALSE), getXform(FALSE), frame, module, name, stepSize, scaleFactor);

                addObject(cObject);
            }
            else {
                error(CODE_NOFILE, "Failed to find \"%s\" in the procedural path\n", name);
            }
        }
    }
    else if (strcmp(type, "dlo") == 0) {
        int i;
        const char *name = NULL;
        int frame = currentOptions->frame;
        CAttributes *attributes = getAttributes(FALSE);

        checkGeometryOrDiscard();

        for (i = 0; i < n; i++) {
            if (strcmp(tokens[i], "file") == 0) {
                name = *(const char **)params[i];
            }
            else {
                CVariable var;

                if (parseVariable(&var, NULL, tokens[i])) {
                    tokens[i] = var.name;
                    i--;
                }
                else {
                    error(CODE_BADTOKEN, "Unrecognized implicit parameter: %s\n", tokens[i]);
                }
            }
        }

        if (name == NULL) {
            error(CODE_BADTOKEN, "Dynamic object requires a DSO name\n");
        }
        else {
            char location[OS_MAX_PATH_LENGTH];

            if (CRenderer::locateFileEx(location, name, osModuleExtension, currentOptions->proceduralPath)) {
                void *data;
                vector bmin, bmax;

                // The module is the one the search located, not the name as written (FR-023, FR-032)
                CDloModule *module = acquireDloModule(location, name);

                if (module != NULL) {
                    data = module->init(frame, bmin, bmax);

                    if (data != NULL) {
                        addObject(new CDLObject(getAttributes(FALSE), getXform(FALSE), module, data, bmin, bmax));
                    }
                    else {
                        error(CODE_BADFILE, "DLO \"%s\" failed to initialize\n", name);
                        module->detach();
                    }
                }
            }
            else {
                error(CODE_NOFILE, "Failed to load \"%s\": %s\n", name, osModuleError());
            }
        }
    }
    else {
        // Spec 5.8: first argument is geometry name (RiToken); expand ObjectBegin "name" block from name.rib
        CAttributes *attributes = getAttributes(FALSE);
        checkGeometryOrDiscard();
        char location[OS_MAX_PATH_LENGTH];
        if (CRenderer::locateFileEx(location, type, "rib", CRenderer::geometryPath)) {
            loadAndExecuteNamedGeometry(location, type);
        }
        else {
            error(CODE_MISSINGDATA, "Geometry '%s' not found in geometry path\n", type);
        }
    }
}

namespace {
    static const int kGeometryExpandStackMax = 32;
    static const char *geometryExpandStack[kGeometryExpandStackMax];
    static int geometryExpandDepth = 0;

    static int isLineObjectBeginWithName(const char *line, const char *objectName) {
        const char *p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (strncmp(p, "ObjectBegin", 11) != 0)
            return 0;
        p += 11;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p != '"')
            return 0;
        p++;
        size_t len = strlen(objectName);
        if (strncmp(p, objectName, len) != 0)
            return 0;
        if (p[len] != '"')
            return 0;
        return 1;
    }
    static int lineStartsWith(const char *line, const char *prefix) {
        const char *p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        return strncmp(p, prefix, strlen(prefix)) == 0;
    }
} // namespace

void CRendererContext::loadAndExecuteNamedGeometry(const char *filename, const char *objectName) {
    int i;
    for (i = 0; i < geometryExpandDepth; i++) {
        if (strcmp(geometryExpandStack[i], objectName) == 0) {
            error(CODE_NESTING, "Geometry '%s': circular include detected\n", objectName);
            return;
        }
    }
    if (geometryExpandDepth >= kGeometryExpandStackMax) {
        error(CODE_NESTING, "Geometry expansion stack overflow\n");
        return;
    }
    geometryExpandStack[geometryExpandDepth++] = objectName;

    FILE *file = fopen(filename, "r");
    if (!file) {
        geometryExpandDepth--;
        error(CODE_NOFILE, "Could not open geometry file: %s\n", filename);
        return;
    }

    if (!osFileExists(CRenderer::temporaryPath))
        osCreateDir(CRenderer::temporaryPath);
    char tempPath[OS_MAX_PATH_LENGTH];
    osTempname(CRenderer::temporaryPath, "geom", tempPath);

    FILE *outFile = fopen(tempPath, "w");
    if (!outFile) {
        fclose(file);
        geometryExpandDepth--;
        error(CODE_NOFILE, "Could not create temporary file for geometry expansion\n");
        return;
    }

    char line[4096];
    int depth = 0;
    int found = 0;
    int collecting = 0;

    while (fgets(line, (int)sizeof(line), file)) {
        if (!collecting) {
            if (isLineObjectBeginWithName(line, objectName)) {
                found = 1;
                collecting = 1;
                depth = 1;
            }
            continue;
        }
        if (lineStartsWith(line, "ObjectBegin")) {
            depth++;
            fprintf(outFile, "%s", line);
            continue;
        }
        if (lineStartsWith(line, "ObjectEnd")) {
            depth--;
            if (depth == 0) {
                fclose(outFile);
                fclose(file);
                ribParse(tempPath, NULL);
                osDeleteFile(tempPath);
                geometryExpandDepth--;
                return;
            }
            fprintf(outFile, "%s", line);
            continue;
        }
        fprintf(outFile, "%s", line);
    }

    fclose(outFile);
    fclose(file);
    osDeleteFile(tempPath);
    geometryExpandDepth--;

    if (!found)
        error(CODE_MISSINGDATA, "Named geometry '%s' not found in file '%s'\n", objectName, filename);
    else
        error(CODE_MISSINGDATA, "Geometry '%s': ObjectEnd not found in '%s'\n", objectName, filename);
}

void CRendererContext::RiPointsV(int npts, int n, const char *tokens[], const void *params[]) {
    CAttributes *attributes;
    CXform *xform;
    float *p0, *p1;
    CPl *pl;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    xform = getXform(FALSE);
    pl = parseParameterList(1, npts, 0, 0, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    arenaBegin(globalArena);

    // We have the core
    switch (addMotion(pl->data0, pl->dataSize, "CRendererContext::RiPoints", p0, p1)) {
        case 0:
            if (pl != NULL)
                delete pl;
            break;
        case 1:
            if (p0 != pl->data0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);

            addObject(new CPoints(attributes, xform, pl, npts));
            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);

            addObject(new CPoints(attributes, xform, pl, npts));
            break;
        default:
            break;
    }

    arenaEnd(globalArena);
}

void CRendererContext::RiSubdivisionMeshV(const char *scheme, int nfaces, int nvertices[], int vertices[], int ntags, const char *tags[], int nargs[], int intargs[], float floatargs[], int n, const char *tokens[], const void *params[]) {
    int i, j;
    int numVertices;
    CPl *pl;
    CAttributes *attributes;
    CXform *xform;
    float *p0, *p1;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    // Catmull-Clark and Loop are supported for the time being
    const int isLoop = (strcmp(scheme, RI_LOOP) == 0);
    if (!isLoop && (strcmp(scheme, RI_CATMULLCLARK) != 0)) {
        error(CODE_INCAPABLE, "Unknown subdivision scheme: %s\n", scheme);
        return;
    }

    // Count the number of faces / vertices
    for (i = 0, j = 0; i < nfaces; j += nvertices[i], i++)
        ;

    for (numVertices = -1, i = 0; i < j; i++) {
        if (vertices[i] > numVertices)
            numVertices = vertices[i];
    }
    numVertices++;

    // Create the core
    pl = parseParameterList(nfaces, numVertices, numVertices, j, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    switch (addMotion(pl->data0, pl->dataSize, "RiSubdivisionMesh", p0, p1)) {
        case 0:
            // Clean up the unneeded pl
            delete pl;
            // Get out of here
            return;
            break;
        case 1:
            if (p0 != pl->data0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);
            break;
        default:
            break;
    }

    // Create the object
    if (isLoop)
        addObject(new CLoopSubdivMesh(attributes, xform, pl, nfaces, nvertices, vertices));
    else
        addObject(new CSubdivMesh(attributes, xform, pl, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs));
}

void CRendererContext::RiHierarchicalSubdivisionMeshV(const char *scheme, int nfaces, int nvertices[], int vertices[], int ntags, const char *tags[], int nargs[], int intargs[], float floatargs[], int noverrides, int overrideFaceIndex[], int overrideLevel[], const char *overrideTags[], float overrideValues[], int n, const char *tokens[], const void *params[]) {
    int i, j;
    int numVertices;
    CPl *pl;
    CAttributes *attributes;
    CXform *xform;
    float *p0, *p1;
    CHierarchicalOverride *overrides;

    if (CRenderer::netNumServers > 0)
        return;

    xform = getXform(FALSE);
    attributes = getAttributes(FALSE);

    checkGeometryOrDiscard();

    // Only catmull clark is supported for the time being
    if (strcmp(scheme, RI_CATMULLCLARK) != 0) {
        error(CODE_INCAPABLE, "Unknown subdivision scheme: %s\n", scheme);
        return;
    }

    // Count the number of faces / vertices
    for (i = 0, j = 0; i < nfaces; j += nvertices[i], i++)
        ;

    for (numVertices = -1, i = 0; i < j; i++) {
        if (vertices[i] > numVertices)
            numVertices = vertices[i];
    }
    numVertices++;

    // Create the core
    pl = parseParameterList(nfaces, numVertices, numVertices, j, n, tokens, params, RI_P, PL_VARYING_TO_VERTEX, attributes);
    if (pl == NULL)
        return;

    switch (addMotion(pl->data0, pl->dataSize, "RiHierarchicalSubdivisionMesh", p0, p1)) {
        case 0:
            // Clean up the unneeded pl
            delete pl;
            // Get out of here
            return;
            break;
        case 1:
            if (p0 != pl->data0)
                memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            break;
        case 2:
            // Restore the parameters
            memcpy(pl->data0, p0, sizeof(float) * pl->dataSize);
            pl->append(p1);
            break;
        default:
            break;
    }

    // Build the override list. This entry point only parses the base mesh and the raw
    // override arguments -- it does not resolve/apply overrides itself, that's the
    // geometry layer's job (CSubdivMesh::create(), per contracts/
    // hierarchical-subdivision-contract.md Layer 3/Layer 4 split).
    overrides = NULL;
    for (i = noverrides - 1; i >= 0; i--) {
        CHierarchicalOverride *ov = new CHierarchicalOverride;

        ov->faceIndex = overrideFaceIndex[i];
        ov->level = overrideLevel[i];
        ov->tagName = strdup(overrideTags[i]);
        ov->value = overrideValues[i];
        ov->next = overrides;
        overrides = ov;
    }

    // Create the object (the constructor clones the override list, so the temporary one
    // built above is ours to free)
    addObject(new CSubdivMesh(attributes, xform, pl, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, overrides));
    deleteHierarchicalOverrides(overrides);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRendererContext
// Method				:	RiBlobbyV
// Description			:	Validate a blobby declaration, derive its
//							surface, and hand the resulting mesh to
//							addObject() (spec 015, research Decision 1).
// Comments				:	The surface is derived here, once, in the
//							geometry domain, before any hider runs.
//							addObject() is the single chokepoint every
//							other primitive already uses, so the result is
//							hider-agnostic by construction (FR-022) and
//							picks up solid-block capture and instancing for
//							free.
//
//							The netNumServers guard is the same one every
//							geometric primitive in this file carries: a
//							client coordinating a distributed render builds
//							no geometry locally. Each server receives the
//							*name* of the original RIB (netSetup) and pulls
//							the file itself over NET_SEND_FILE if it cannot
//							find it, so it parses the author's stream, not
//							a re-emitted one -- CRibOut is not on that path
//							at all. What a blobby therefore depends on
//							across servers is that every server derive the
//							same surface from the same declaration, which
//							is why extraction is ordered rather than merely
//							correct (FR-023a): an ordering dependence would
//							be a visible seam between buckets.
///////////////////////////////////////////////////////////////////////
void CRendererContext::RiBlobbyV(int nleaf, int ncode, int code[], int nfloats, float floats[], int nstrings, const char *strings[], int n, const char *tokens[], const void *params[]) {
    CXform *xform;
    CAttributes *attributes;
    float *p0, *p1;

    if (CRenderer::netNumServers > 0)
        return;

    attributes = getAttributes(FALSE);
    xform = getXform(FALSE);

    checkGeometryOrDiscard();

    // The code array is integer and cannot interpolate, so the only part of
    // a blobby that can move within a motion block is its floats array --
    // which is where every field's position, size and shape lives.
    switch (addMotion(floats, nfloats, "CRendererContext::RiBlobby", p0, p1)) {
        case 0:
            return;
        case 1:
            p1 = NULL;
            break;
        case 2:
            break;
        default:
            return;
    }

    const EBlobbyOpcodeOrder order = (EBlobbyOpcodeOrder)currentOptions->blobbyOpcodeOrder;

    // The primitive's object-to-*world* transform, needed by the repelling
    // ground plane alone: its depth file is in world space, so an
    // object-space evaluation point cannot reach it without this. Every
    // other field stays a pure function of position.
    //
    // Note it is not xform->from. Inside a world block the CTM already
    // carries the world-to-camera transform, so xform->from takes an
    // object-space point to *camera* space; composing CRenderer::toWorld
    // (camera to world) on top of it is what actually gets to world space.
    // Using xform->from alone renders correctly only for a camera that
    // happens to sit at the origin, which is exactly the kind of bug that
    // survives a first look at the picture.
    matrix objectToWorld;

    mulmm(objectToWorld, CRenderer::toWorld, xform->from);

    CBlobbyProgram *program = new CBlobbyProgram(nleaf, ncode, code, nfloats, p0, nstrings, strings, order, objectToWorld);

    if (!program->isValid()) {
        // Every rejection has already produced a diagnostic naming the
        // offending instruction (FR-029, FR-031).
        delete program;
        return;
    }

    CBlobbyProgram *programClose = NULL;

    if (p1 != NULL) {
        programClose = new CBlobbyProgram(nleaf, ncode, code, nfloats, p1, nstrings, strings, order, objectToWorld);

        if (!programClose->isValid()) {
            delete programClose;
            programClose = NULL;
        }
    }

    CObject *object = blobbyCreate(attributes, xform, program, programClose, n, tokens, params);

    if (object != NULL)
        addObject(object);

    if (programClose != NULL)
        delete programClose;
    delete program;
}

void CRendererContext::RiSolidBegin(const char *type) {
    if (CRenderer::netNumServers > 0)
        return;

    ECSGOperation operation;

    // FR-001 / FR-013: only these four operation-type strings are recognized
    if (strcmp(type, "primitive") == 0) {
        operation = CSG_PRIMITIVE;
    }
    else if (strcmp(type, "union") == 0) {
        operation = CSG_UNION;
    }
    else if (strcmp(type, "intersection") == 0) {
        operation = CSG_INTERSECTION;
    }
    else if (strcmp(type, "difference") == 0) {
        operation = CSG_DIFFERENCE;
    }
    else {
        error(CODE_BADTOKEN, "Unknown solid operation: %s\n", type);
        operation = CSG_UNION; // Recover permissively; the error was already reported
    }

    // A procedural operand's expansion may not open a solid of its own: report
    // it once and discard the block and everything in it (spec 021)
    if (expandingOperand) {
        if (swallowedSolidDepth == 0)
            csgReportNestedSolidBegin();
        swallowedSolidDepth++;
        return;
    }

    if (currentSolid != NULL)
        csgValidateNestedSolidBegin(currentSolid);

    // A solid block saves and restores the attributes, as every begin-end pair does but the transform and motion pairs (RISpec 3.2 section 4)
    attributeBegin();

    savedSolids->push(currentSolid);
    currentSolid = new CSGTreeNode(operation, currentSolid);

    if (currentSolid->parent == NULL) {
        // Outermost SolidBegin: snapshot the local frame every captured
        // leaf will later be resolved into (research.md Decision 5)
        currentSolid->outerXform = getXform(FALSE);
        currentSolid->outerXform->attach();
    }
}

void CRendererContext::RiSolidEnd(void) {
    if (CRenderer::netNumServers > 0)
        return;

    if (swallowedSolidDepth > 0) {
        swallowedSolidDepth--;
        return;
    }

    assert(currentSolid != NULL);

    CSGTreeNode *closedNode = currentSolid;
    currentSolid = savedSolids->pop();

    if (closedNode->parent != NULL) {
        // Nested boolean node: hand it to its still-open parent as an operand
        closedNode->parent->operands->push(closedNode);
    }
    else {
        // Root node: the finished tree becomes a persistent definition and a
        // solid that resolves itself on first use (spec 021); an empty tree
        // yields nothing (spec 013 FR-016)
        stats.csgFrameHasSolid = TRUE; // Prints the CSG statistics (spec 021)
        CCSGDefinition *definition = buildCSGDefinition(closedNode);
        if (!definition->isEmpty()) {
            addObject(new CCSGSolid(getAttributes(FALSE), closedNode->outerXform, definition));
        }
        else {
            definition->attach();
            definition->detach();
        }
        freeCSGTree(closedNode);
    }

    // After the solid is built from the block's own attributes
    attributeEnd();
}

void *CRendererContext::RiObjectBegin(void) {
    CXform *xForm;

    if (CRenderer::netNumServers > 0)
        return NULL;

    // An object block saves and restores the attributes (RISpec 3.2 section 4)
    attributeBegin();

    // Reset the xform so that all the objects defined relative to the beginning of the block
    xformBegin();

    xForm = getXform(TRUE);
    xForm->identity();
    if (xForm->next != NULL)
        xForm->next->identity();

    // Create a new object
    instanceStack->push(instance);
    instance = new CInstance;
    instance->objects = NULL;
    return instance;
}

void CRendererContext::RiObjectEnd(void) {
    if (CRenderer::netNumServers > 0)
        return;

    CObject *cObject;

    // Attach to the instanciated objects so that we don't loose them later
    for (cObject = instance->objects; cObject != NULL; cObject = cObject->sibling)
        cObject->attach();

    allocatedInstances->push(instance);
    instance = instanceStack->pop();
    xformEnd();
    attributeEnd();
}

void CRendererContext::RiObjectInstance(const void *handle) {
    if (CRenderer::netNumServers > 0)
        return;

    addInstance(handle);
}

void CRendererContext::RiMotionBeginV(int N, float times[]) {
    COptions *options = getOptions(FALSE);

    int i;

    numExpectedMotions = N;
    numMotions = 0;
    keyTimes = new float[numExpectedMotions];
    for (i = 0; i < numExpectedMotions; i++) {
        keyTimes[i] = times[i] + options->shutterOffset;
    }
}

void CRendererContext::RiMotionEnd(void) {
    numExpectedMotions = 1;
    delete[] keyTimes;
    keyTimes = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImageIOCallParameters
// Description			:	The parameter list of a Make* call with the Option's image backend applied (spec 048,
//							data-model section 1): a call that names no "imageio" of its own takes
//							`Option "imageio" "backend"`, which only matters when that is "oiio", so then the list
//							gets "imageio" "oiio" appended. A call's own parameter always wins and a legacy Option
//							changes nothing: the list is passed on unchanged.
// Comments				:
class CImageIOCallParameters {
    public:
        CImageIOCallParameters(const COptions *options, int n, const char *tokens[], const void *params[]) : count(n), tokenList(tokens), valueList(params) {
            if (options->imageBackend != EImageIOBackend::OIIO)
                return;

            for (int i = 0; i < n; i++)
                if (namesImageIO(tokens[i]))
                    return;

            for (int i = 0; i < n; i++) {
                ownedTokens.push_back(tokens[i]);
                ownedValues.push_back(params[i]);
            }
            ownedTokens.push_back(RI_IMAGEIO);
            ownedValues.push_back(&oiioValue);
            count = n + 1;
            tokenList = ownedTokens.data();
            valueList = ownedValues.data();
        }

        int count;
        const char **tokenList;
        const void **valueList;

    private:
        // "imageio", or an inline declaration of it ("string imageio")
        static bool namesImageIO(const char *token) {
            const char *name = strrchr(token, ' ');
            return strcmp(name != NULL ? name + 1 : token, "imageio") == 0;
        }

        std::vector<const char *> ownedTokens;
        std::vector<const void *> ownedValues;
        const char *oiioValue = "oiio";
};

void CRendererContext::RiMakeTextureV(const char *pic, const char *tex, const char *swrap, const char *twrap, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    CImageIOCallParameters call(options, n, tokens, params);
    makeTexture(pic, tex, &resolver, swrap, twrap, filterfunc, swidth, twidth, call.count, call.tokenList, call.valueList);
}

void CRendererContext::RiMakeBumpV(const char *pic, const char *tex, const char *swrap, const char *twrap, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    CImageIOCallParameters call(options, n, tokens, params);
    makeTexture(pic, tex, &resolver, swrap, twrap, filterfunc, swidth, twidth, call.count, call.tokenList, call.valueList);
}

void CRendererContext::RiMakeLatLongEnvironmentV(const char *pic, const char *tex, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    CImageIOCallParameters call(options, n, tokens, params);
    makeCylindericalEnvironment(pic, tex, &resolver, RI_PERIODIC, RI_CLAMP, filterfunc, swidth, twidth, call.count, call.tokenList, call.valueList);
}

void CRendererContext::RiMakeCubeFaceEnvironmentV(const char *px, const char *nx, const char *py, const char *ny, const char *pz, const char *nz, const char *tex, float fov, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]) {
    // fov, the field of view the six faces were rendered with, reaches the bake, which crops a face wider than 90 degrees to the cube face (GitHub #558)
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    CImageIOCallParameters call(options, n, tokens, params);
    makeCubicEnvironment(px, py, pz, nx, ny, nz, tex, RI_CLAMP, RI_CLAMP, &resolver, filterfunc, swidth, twidth, call.count, call.tokenList, call.valueList, FALSE, fov);
}

void CRendererContext::RiMakeShadowV(const char *pic, const char *tex, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    CImageIOCallParameters call(options, n, tokens, params);
    makeSideEnvironment(pic, tex, &resolver, RI_CLAMP, RI_CLAMP, RiBoxFilter, 1, 1, call.count, call.tokenList, call.valueList, TRUE);
}

void CRendererContext::RiMakeBrickMapV(int nb, const char **src, const char *dest, int n, const char *tokens[], const void *params[]) {
    COptions *options;

    if (CRenderer::netClient != INVALID_SOCKET)
        return;

    options = getOptions(FALSE);
    CSearchPathResolver resolver(options->texturePath);
    makeBrickMap(nb, src, dest, &resolver, n, tokens, params);
}

void CRendererContext::RiArchiveRecord(const char *, const char *, va_list) {
    // Unimplemented: archive recording is not supported — calls are silently ignored.
}

// ReadArchive and ArchiveBegin define no standard parameters (RISpec 3.2, the 3.3 draft); "string __handleid" of ArchiveBegin is
// the one PRMan extension kept. Every other parameter is ignored, with one warning per statement that names them (GitHub #559).
static void warnIgnoredArchiveParameters(const char *statement, int n, const char *tokens[], int except) {
    std::string names;
    for (int i = 0; i < n; i++) {
        if (i == except)
            continue;
        if (!names.empty())
            names += ", ";
        names += "\"";
        names += archiveParameterName(tokens[i]);
        names += "\"";
    }
    if (!names.empty())
        warning(CODE_BADTOKEN, "%s defines no parameters; ignored: %s\n", statement, names.c_str());
}

void CRendererContext::RiReadArchiveV(const char *filename, void (*callback)(const char *, ...), int n, const char *tokens[], const void *[]) {
    // The archive file is parsed; the parameter list is reserved and ignored (warning above)
    warnIgnoredArchiveParameters("ReadArchive", n, tokens, -1);
    char tmp[OS_MAX_PATH_LENGTH];

    if ((filename[0] != '-') && (filename[0] != '|')) {
        COptions *options = getOptions(FALSE);

        // Try locating the file
        if (CRenderer::locateFile(tmp, filename, options->archivePath, TRUE)) {

            // Success, parse the file
            ribParse(tmp, callback);
        }
        else {
            error(CODE_BADFILE, "Failed to find \"%s\"\n", filename);
        }
    }
    else {
        ribParse(filename, callback);
    }
}

void *CRendererContext::RiArchiveBeginV(const char *name, int n, const char *tokens[], const void *parms[]) {
    // Archive begin/end supported; the parameter list is reserved except PRMan's "string __handleid", which overrides the name
    const int handle = archiveHandleIndex(n, tokens);
    if (handle >= 0)
        name = ((const char **)parms[handle])[0];
    warnIgnoredArchiveParameters("ArchiveBegin", n, tokens, handle);

    // Make sure we have the temporary directory created
    if (!osFileExists(CRenderer::temporaryPath))
        osCreateDir(CRenderer::temporaryPath);

    char fileName[OS_MAX_PATH_LENGTH];
    strcpy(fileName, CRenderer::temporaryPath);

    char normalizedName[OS_MAX_PATH_LENGTH];
    strcpy(normalizedName, name);
    CRenderer::normalizeFileName(normalizedName);

    // Concatenate the file names
    strcat(fileName, normalizedName);

    // The archive writer becomes the active context; the renderer is its previous one, and RiArchiveEnd
    // deletes the writer to get it back
    riInstallContext(new CRibOut(fileName));

    return NULL;
}

void CRendererContext::RiArchiveEnd(void) {
}

void CRendererContext::RiResourceV(const char *handle, const char *type, int n, const char *tokens[], const void *parms[]) {

    // Check the parameters
    if (n == 0) {
        error(CODE_BADTOKEN, "Was expecting arguments with resource");
        return;
    }

    // Does PrMan support anything other than attribute ?
    if (strcmp(type, "attributes") != 0) {
        error(CODE_BADTOKEN, "Don't know how to handle this type\nPlease tell us know what this type means at the openRender forums\n");
        return;
    }

    int i;
    CVariable tmp;
    CVariable *cVariable;
    int save = FALSE;
    int transform = TRUE;
    int shading = TRUE;
    int geometrymodification = TRUE;
    int geometrydefinition = TRUE;
    int hiding = TRUE;

    // Parse the parameter list
    for (i = 0; i < n; i++) {

        // Get the variable
        cVariable = CRenderer::retrieveVariable(tokens[i]);

        // Parse if necessary
        if (cVariable == NULL) {
            parseVariable(&tmp, NULL, tokens[i]);
            cVariable = &tmp;
        }

        // Do we have something?
        if (cVariable != NULL) {
            if (strcmp(cVariable->name, "operation") == 0) {
                const char *operation = ((const char **)parms[i])[0];
                if (strcmp(operation, "save") == 0)
                    save = TRUE;
                else if (strcmp(operation, "restore") == 0)
                    save = FALSE;
                else {
                    error(CODE_BADTOKEN, "Invalid operation for resource: %s\n", operation);
                    return;
                }
            }
            else if (strcmp(cVariable->name, "subset") == 0) {
                // subset, so don't do anything by default
                transform = FALSE;
                shading = FALSE;
                geometrymodification = FALSE;
                geometrydefinition = FALSE;
                hiding = FALSE;

                const char *subset = ((const char **)parms[i])[0];

                if (strcmp(subset, "shading") == 0)
                    shading = TRUE;
                else if (strcmp(subset, "geometrymodification") == 0)
                    geometrymodification = TRUE;
                else if (strcmp(subset, "geometrydefinition") == 0)
                    geometrydefinition = TRUE;
                else if (strcmp(subset, "hiding") == 0)
                    hiding = TRUE;
                else if (strcmp(subset, "transform") == 0)
                    transform = TRUE;
                else if (strcmp(subset, "all") == 0) {
                    transform = TRUE;
                    shading = TRUE;
                    geometrymodification = TRUE;
                    geometrydefinition = TRUE;
                    hiding = TRUE;
                }
                else {
                    error(CODE_BADTOKEN, "Invalid subset for resource: %s\n", subset);
                    return;
                }
            }
            else {
                error(CODE_BADTOKEN, "Unrecognized parameter in resource: %s\n", (const char *)tokens[i]);
                return;
            }
        }
        else {
            error(CODE_BADTOKEN, "Unrecognized parameter in resource: %s\n", (const char *)tokens[i]);
            return;
        }
    }

    // Are we saving ?
    if (save) {
        CResource *nResource = new CResource(handle, currentAttributes, currentXform);

        nResource->next = currentResource;
        currentResource = nResource;
    }
    else {
        CResource *cResource = NULL;
        int i;

        // Remporarily push the current resource list into the stack to make our life easier
        savedResources->push(currentResource);

        // Search the saved resources for the handle we're looking for
        for (i = savedResources->numItems; i > 0; i--) {
            for (cResource = savedResources->array[i - 1]; cResource != NULL; cResource = cResource->next) {

                // Did we find a match ?
                if (strcmp(cResource->name, handle) == 0)
                    break;
            }

            if (cResource != NULL)
                break;
        }
        savedResources->pop();

        if (cResource == NULL)
            error(CODE_NOTATTRIBS, "Named resource \"%s\" not found\n", handle);
        else {

            if (shading | geometrymodification | geometrydefinition | hiding) {
                CAttributes *cAttributes;

                cAttributes = getAttributes(FALSE);
                cAttributes->restore(cResource->attributes, shading, geometrymodification, geometrydefinition, hiding);
            }

            if (transform) {
                CXform *cXform;

                cXform = getXform(FALSE);
                cXform->restore(cResource->xform);
            }
        }
    }
}

void CRendererContext::RiResourceBegin(void) {

    // Save the resources
    savedResources->push(currentResource);
}

void CRendererContext::RiResourceEnd(void) {

    // Delete the resources
    CResource *cResource;
    while ((cResource = currentResource) != NULL) {
        currentResource = currentResource->next;
        delete cResource;
    }

    // Restore the resources
    currentResource = savedResources->pop();
}

void CRendererContext::RiIfBeginV(const char *expr, int, const char *[], const void *[]) {
    // Partial: conditional expression is parsed; inline parameters (n/tokens/parms) are accepted per spec but not evaluated.

    if (riExecTag == 0) {
        if (riEvaluateCondition(this, expr)) {
            // We're executing ...
        }
        else {
            ignoreCommand = TRUE;
            riExecTag++;
        }
    }
    else {
        assert(ignoreCommand == TRUE);
        riExecTag++;
    }
}

void CRendererContext::RiElseIfV(const char *expr, int, const char *[], const void *[]) {
    // Partial: conditional expression is parsed; inline parameters (n/tokens/parms) are accepted per spec but not evaluated.

    if (riExecTag == 0) {
        ignoreCommand = TRUE;
        riExecTag++;
    }
    else if (riExecTag == 1) {
        if (riEvaluateCondition(this, expr)) {
            // We're executing
            riExecTag--;
            ignoreCommand = FALSE;
        }
        else {
            // We're already ignoring
            assert(ignoreCommand == TRUE);
        }
    }
    else {
        // We're already ignoring
        assert(ignoreCommand == TRUE);
    }
}

void CRendererContext::RiElse(void) {
    if (riExecTag == 0) {
        ignoreCommand = TRUE;
        riExecTag++;
    }
    else if (riExecTag == 1) {
        riExecTag--;
        ignoreCommand = FALSE;
    }
    else {
        // We're already ignoring
        assert(ignoreCommand == TRUE);
    }
}

void CRendererContext::RiIfEnd(void) {
    if (riExecTag == 0) {
    }
    else {
        riExecTag--;
        if (riExecTag == 0)
            ignoreCommand = FALSE;
    }
}

void CRendererContext::RiError(int code, int severity, const char *mes) {
    char *tmp = NULL;
    CAttributes *attributes = NULL;

    if (CRenderer::offendingObject != NULL) {
        attributes = CRenderer::offendingObject->attributes;
    }

    if (attributes == NULL)
        attributes = currentAttributes;

    int len = strlen(mes) + 1; // '\0'
    if (severity != RIE_INFO && ribFile)
        len += strlen(ribFile) + 11; // ' (999999): '
    if (attributes && attributes->name)
        len += strlen(attributes->name) + 3; // '() '
    tmp = (char *)malloc(len);
    tmp[0] = '\0';

    if (severity != RIE_INFO && ribFile)
        snprintf(tmp, len, "%s (%d): ", ribFile, ribCommandLineno);

    if (attributes && attributes->name) {
        strcat(tmp, "(");
        strcat(tmp, attributes->name);
        strcat(tmp, ") ");
    }

    strcat(tmp, mes);

    // Log the file
    if (code == RIE_LOG) {
        if ((currentOptions != NULL) && (currentOptions->filelog != NULL)) {
            FILE *out = fopen(currentOptions->filelog, "a");

            if (out != NULL) {
                fprintf(out, "%s", tmp);

                fclose(out);
            }
        }
    }
    else {
        // The observer (spec 067) is given what the handler is about to get, with the file and line the prefix is made of
        if (IDiagnosticObserver *observer = diagnosticObserver()) {
            const SDiagnosticReport report = {code, severity, tmp, ribFile, ribFile ? ribCommandLineno : 0};
            observer->report(report);
        }
        if (errorHandler != NULL) {
            errorHandler(code, severity, tmp);
        }
    }
    free(tmp);
}

namespace {

    CRiInterface *makeDefaultRendererContext(const char *ribFile, const char *netString) {
        return new CRendererContext(ribFile, netString);
    }

    // Registers CRendererContext as RiBegin()'s "full render" implementation (see
    // riHooks.h) the moment this translation unit is linked -- ri.cpp itself never
    // names CRendererContext.
    struct CRendererContextRegistrar {
            CRendererContextRegistrar() { RiRegisterDefaultContextFactory(&makeDefaultRendererContext); }
    };
    const CRendererContextRegistrar g_rendererContextRegistrar;

} // namespace

// The anchor of the registrar above. In a static archive the linker keeps an object only when something
// references one of its symbols, and nothing in a program that calls only Ri*() names this translation unit
// (ri.cpp must not: it may not name CRendererContext). ribRender_static therefore carries a linker option
// (`-u ribrender_context_anchor`, src/ri/CMakeLists.txt) that references this symbol in every link of the
// archive, so the registration runs without -force_load or --whole-archive.
extern "C" void ribrender_context_anchor() {
}
