/**
 * Project: openRender
 *
 * File: shading.cpp
 *
 * Description:
 *   This file implements the functionality for shading.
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
//  File				:	shading.cpp
//  Classes				:	CShadingContext
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <algorithm>
#include <atomic>
#include <cmath>
#include <math.h>
#include <new>
#include <stdarg.h>
#include <string.h>
#include <typeinfo>
#include <vector>

#include "areaLightControls.h"
#include "bundles.h"
#include "closureFrame.h"
#include "closureStep.h"
#include "common/diagnostics.h"
#include "include/logging.hpp"
#include "common/memory.h"
#include "options.h"
#include "common/random.h"
#include "ri_config.h"
#include "shaderPl.h"
#include "shadowRay.h"
#include "shaderPayload.h"
#include "shaderGroup.h"
#include "shaderNetwork.h"
#include "rslOps.h" // libshader::concatStrings/formatStrings
#include "shaderRefs.h"
#include "shading.h"
#include "diffuseTerm.h"
#include "libshader/lights/lightAbi.h"
#include "libshader/lights/lightFrame.h" // OrLightRefBatch (CShadingContext::serviceRunClassicLight)
#include "specularTerm.h"
#include "common/stats.h"
#include "texture.h"
#include "texture3d.h"
#include "textureCalls.h"
#include "irradianceCalls.h"
#include "lightCategory.h"
#include "traceCalls.h"
#include "ray.h"

using namespace openrender::shading;

// Default services pointer injected by src/ri/ at renderer startup.
// nullptr until setDefaultServices() is called (standalone libshader mode).
CRendererServices *CShadingContext::s_defaultServices = nullptr;

// The services of this thread, when a caller installed its own (spec 052, E1); nullptr = the process default applies
static thread_local CRendererServices *t_threadServices = nullptr;

CRendererServices *CShadingContext::defaultServices() {
    return t_threadServices != nullptr ? t_threadServices : s_defaultServices;
}

CRendererServices *CShadingContext::installThreadServices(CRendererServices *svc) {
    CRendererServices *previous = t_threadServices;
    t_threadServices = svc;
    return previous;
}
openrender::shading::IIrradianceSampler *CShadingContext::s_defaultIrradianceSampler = nullptr;
openrender::shading::IClosureConsumer *CShadingContext::s_defaultClosureConsumer = nullptr;
openrender::shading::IClosureConsumer *CShadingContext::s_frameClosureConsumer = nullptr;

// George's extrapolated derivative extensions
#define USE_EXTRAPOLATED_DERIV

// Predefined ray labels used during raytracing
const char *rayLabelPrimary = "camera";
const char *rayLabelGather = "gather";

///////////////////////////////////////////////////////////////////////
// Function				:	complete
// Description			:	This function fills in the missing data (not filled by the object) from attributes
// Return Value			:
// Comments				:	Thread safe
inline void complete(int num, float **varying, unsigned int usedParameters, const CAttributes *attributes1, const CAttributes *attributes2, CRendererServices *svc, float *fractionStore, const float *&fraction) {
    int i;

    if (usedParameters & PARAMETER_ALPHA) {
        float *dest = varying[VARIABLE_ALPHA];

        for (i = num; i > 0; i--)
            *dest++ = 1;
    }

    if (usedParameters & PARAMETER_S) {
        const float *u = varying[VARIABLE_U];
        float *s = varying[VARIABLE_S];

        if (attributes1->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
            const float *v = varying[VARIABLE_V];
            const float *time = varying[VARIABLE_TIME];
            const float *s1 = attributes1->s;
            const float *s2 = attributes2->s;

            for (i = num; i > 0; i--) {
                const double ctime = *time++;
                const double cu = *u++;
                const double cv = *v++;

                *s++ = (float)(((s1[0] * (1.0 - ctime) + s2[0] * ctime) * (1.0 - cu) +
                                (s1[1] * (1.0 - ctime) + s2[1] * ctime) * cu) *
                                   (1.0 - cv) +
                               ((s1[2] * (1.0 - ctime) + s2[2] * ctime) * (1.0 - cu) +
                                (s1[3] * (1.0 - ctime) + s2[3] * ctime) * cu) *
                                   cv);
            }
        }
        else {
            memcpy(s, u, num * sizeof(float));
        }
    }

    if (usedParameters & PARAMETER_T) {
        const float *v = varying[VARIABLE_V];
        float *t = varying[VARIABLE_T];

        if (attributes1->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
            const float *u = varying[VARIABLE_U];
            const float *time = varying[VARIABLE_TIME];
            const float *t1 = attributes1->t;
            const float *t2 = attributes2->t;

            for (i = num; i > 0; i--) {
                const double ctime = *time++;
                const double cu = *u++;
                const double cv = *v++;

                *t++ = (float)(((t1[0] * (1.0 - ctime) + t2[0] * ctime) * (1.0 - cu) +
                                (t1[1] * (1.0 - ctime) + t2[1] * ctime) * cu) *
                                   (1.0 - cv) +
                               ((t1[2] * (1.0 - ctime) + t2[2] * ctime) * (1.0 - cu) +
                                (t1[3] * (1.0 - ctime) + t2[3] * ctime) * cu) *
                                   cv);
                u++;
                v++;
                time++;
            }
        }
        else {
            memcpy(t, v, num * sizeof(float));
        }
    }

    if (usedParameters & PARAMETER_CS) {
        float *dest = varying[VARIABLE_CS];
        const float *time = varying[VARIABLE_TIME];
        const float *c1 = attributes1->surfaceColor;
        const float *c2 = attributes2->surfaceColor;

        for (i = num; i > 0; i--) {
            interpolatev(dest, c1, c2, *time++);
            dest += 3;
        }
    }

    if (usedParameters & PARAMETER_OS) {
        float *dest = varying[VARIABLE_OS];
        const float *time = varying[VARIABLE_TIME];
        const float *c1 = attributes1->surfaceOpacity;
        const float *c2 = attributes2->surfaceOpacity;

        for (i = num; i > 0; i--) {
            interpolatev(dest, c1, c2, *time++);
            dest += 3;
        }
    }

    // If the coordinate system is right handed, flip the normal vector
    if (attributes1->flags & ATTRIBUTES_FLAGS_INSIDE) {
        float *src = varying[VARIABLE_NG];
        float *src2 = varying[VARIABLE_N];

        for (i = num; i > 0; i--) {
            mulvf(src, -1);
            mulvf(src2, -1);
            src += 3;
            src2 += 3;
        }
    }

    // Copy the normal vector
    if (usedParameters & PARAMETER_N) {
        memcpy(varying[VARIABLE_N], varying[VARIABLE_NG], 3 * num * sizeof(float));
        float *nPtr = varying[VARIABLE_N];
        for (int k = 0; k < num; k++, nPtr += 3) {
            if (isZerovf(nPtr)) {
                info(CODE_MATH, "Degenerate surface normal (zero Ng) at vertex %d; using default (0,1,0)\n", k);
                nPtr[0] = 0.0f;
                nPtr[1] = 1.0f;
                nPtr[2] = 0.0f;
            }
        }
    }

    // Ensure Oi and Ci are always filled in, with Cs and Os, whatever the shaders reference
    // (GitHub #60). They used to be filled only when no bound shader referenced them, on the
    // assumption that a shader that does writes them. An Interior/Exterior or atmosphere
    // shader that reads Oi (`Oi = Oi`) over a surface shader that never writes it then saw
    // whatever the thread's varying buffer last held, which depends on which grids that
    // thread shaded before. A shader that writes Ci or Oi overwrites these defaults.
    {
        float *dest = varying[VARIABLE_CI];
        const float *time = varying[VARIABLE_TIME];
        const float *c1 = attributes1->surfaceColor;
        const float *c2 = attributes2->surfaceColor;

        for (i = num; i > 0; i--) {
            interpolatev(dest, c1, c2, *time);
            dest += 3;
            time++;
        }
    }

    {
        float *dest = varying[VARIABLE_OI];
        const float *time = varying[VARIABLE_TIME];
        const float *c1 = attributes1->surfaceOpacity;
        const float *c2 = attributes2->surfaceOpacity;

        for (i = num; i > 0; i--) {
            interpolatev(dest, c1, c2, *time);
            dest += 3;
            time++;
        }
    }

    // Finally, range-correct time
    // Note: It is important this is last, as before this we assume a 0-1
    // range for time.  After this we must never use time assuing 0-1 range
    // The coordinate systems are read at the 0..1 fraction (GitHub #278): keep it where the rescale below cannot reach it
    fraction = varying[VARIABLE_TIME];
    if (usedParameters & (PARAMETER_TIME | PARAMETER_DTIME)) {

        varying[VARIABLE_DTIME][0] = svc ? (svc->shutterClose() - svc->shutterOpen()) : 0.f;

        float *time = varying[VARIABLE_TIME];
        memcpy(fractionStore, time, num * sizeof(float));
        fraction = fractionStore;
        // time = shutterOpen + fraction * (shutterClose - shutterOpen) (GitHub #107)
        const float length = varying[VARIABLE_DTIME][0];
        const float t0 = svc ? svc->shutterOpen() : 0.0f;

        for (i = num; i > 0; i--) {
            time[0] = (time[0] * length + t0);
            time++;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	complete
// Description			:	This function fills in the missing data (not filled by the object) from attributes
// Return Value			:
// Comments				:	Thread safe
inline void complete(int num, float **varying, unsigned int usedParameters, const CAttributes *attributes, CRendererServices *svc, float *fractionStore, const float *&fraction) {
    int i;

    if (usedParameters & PARAMETER_ALPHA) {
        float *dest = varying[VARIABLE_ALPHA];

        for (i = num; i > 0; i--)
            *dest++ = 1;
    }

    if (usedParameters & PARAMETER_S) {
        const float *u = varying[VARIABLE_U];
        float *s = varying[VARIABLE_S];

        if (attributes->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
            const float *v = varying[VARIABLE_V];
            const float *sCoord = attributes->s;

            for (i = num; i > 0; i--) {
                const double uu = *u;
                const double vv = *v;
                *s++ = (float)((sCoord[0] * (1.0 - uu) + sCoord[1] * uu) * (1.0 - vv) + (sCoord[2] * (1.0 - uu) + sCoord[3] * uu) * vv);
                u++;
                v++;
            }
        }
        else {
            memcpy(s, u, num * sizeof(float));
        }
    }

    if (usedParameters & PARAMETER_T) {
        const float *v = varying[VARIABLE_V];
        float *t = varying[VARIABLE_T];

        if (attributes->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
            const float *u = varying[VARIABLE_U];
            const float *tCoord = attributes->t;

            for (i = num; i > 0; i--) {
                const double uu = *u;
                const double vv = *v;
                *t++ = (float)((tCoord[0] * (1.0 - uu) + tCoord[1] * uu) * (1.0 - vv) + (tCoord[2] * (1.0 - uu) + tCoord[3] * uu) * vv);
                u++;
                v++;
            }
        }
        else {
            memcpy(t, v, num * sizeof(float));
        }
    }

    if (usedParameters & PARAMETER_CS) {
        float *dest = varying[VARIABLE_CS];
        const float *src = attributes->surfaceColor;

        for (i = num; i > 0; i--) {
            movvv(dest, src);
            dest += 3;
        }
    }

    if (usedParameters & PARAMETER_OS) {
        float *dest = varying[VARIABLE_OS];
        const float *src = attributes->surfaceOpacity;

        for (i = num; i > 0; i--) {
            movvv(dest, src);
            dest += 3;
        }
    }

    if (attributes->flags & ATTRIBUTES_FLAGS_INSIDE) {
        float *src = varying[VARIABLE_NG];

        for (i = num; i > 0; i--) {
            mulvf(src, -1);
            src += 3;
        }
    }

    if (usedParameters & PARAMETER_N) {
        memcpy(varying[VARIABLE_N], varying[VARIABLE_NG], 3 * num * sizeof(float));
        float *nPtr = varying[VARIABLE_N];
        for (int k = 0; k < num; k++, nPtr += 3) {
            if (isZerovf(nPtr)) {
                info(CODE_MATH, "Degenerate surface normal (zero Ng) at vertex %d; using default (0,1,0)\n", k);
                nPtr[0] = 0.0f;
                nPtr[1] = 1.0f;
                nPtr[2] = 0.0f;
            }
        }
    }

    // Ensure Oi and Ci are always filled in, with Cs and Os (GitHub #60: see the motion
    // overload above)
    {
        float *dest = varying[VARIABLE_CI];
        const float *src = attributes->surfaceColor;

        for (i = num; i > 0; i--) {
            movvv(dest, src);
            dest += 3;
        }
    }

    {
        float *dest = varying[VARIABLE_OI];
        const float *src = attributes->surfaceOpacity;

        for (i = num; i > 0; i--) {
            movvv(dest, src);
            dest += 3;
        }
    }

    // Finally, range-correct time
    // Note: It is important this is last, as before this we assume a 0-1
    // range for time.  After this we must never use time assuing 0-1 range
    // The coordinate systems are read at the 0..1 fraction (GitHub #278): keep it where the rescale below cannot reach it
    fraction = varying[VARIABLE_TIME];
    if (usedParameters & (PARAMETER_TIME | PARAMETER_DTIME)) {

        varying[VARIABLE_DTIME][0] = svc ? (svc->shutterClose() - svc->shutterOpen()) : 0.f;

        float *time = varying[VARIABLE_TIME];
        memcpy(fractionStore, time, num * sizeof(float));
        fraction = fractionStore;
        // time = shutterOpen + fraction * (shutterClose - shutterOpen) (GitHub #107)
        const float length = varying[VARIABLE_DTIME][0];
        const float t0 = svc ? svc->shutterOpen() : 0.0f;

        for (i = num; i > 0; i--) {
            time[0] = (time[0] * length + t0);
            time++;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	reportTraceRequest
// Description			:	Hand a trace request to the test hook (spec 026, Phase 1)
// Return Value			:	-
// Comments				:	The callers test traceRequestObserver for null first; null in production
CTraceRequestObserver CShadingContext::traceRequestObserver = nullptr;
CShadeBatchObserver CShadingContext::shadeBatchObserver = nullptr;

void CShadingContext::reportTraceRequest(int kind, const char *label, int bundleDepth, int numRays, CRay *const *rays) const {
    if (traceRequestObserver == nullptr)
        return;
    const CTraceRequestReport report{kind, label, bundleDepth, currentRayDepth, numRays, rays};
    traceRequestObserver(report);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	objectHandle
// Description			:	The shaded object as an opaque handle (spec 026)
// Return Value			:	null when there is no object
// Comments				:	The handle the producer stored with setShadedObject() (spec 029); this unit includes no Geometry header
openrender::shading::ObjectHandle CShadingContext::objectHandle() const {
    return currentShadingState->currentObject;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	objectAttributes
// Description			:	The shaded object's attributes (spec 026, FR-003, FR-027)
// Return Value			:	null when there is no current object
// Comments				:	The attributes the producer stored with setShadedObject() (spec 029)
const CAttributes *CShadingContext::objectAttributes() const {
    return currentShadingState->currentAttributes;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	CShadingContext
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPointKeyObserver CShadingContext::pointKeyObserver = nullptr;
CPointDisplacedObserver CShadingContext::pointDisplacedObserver = nullptr;

CShadingContext::CShadingContext(int t) : thread(t) {
    // Initialize the shading state
    currentShadingState = NULL;

    // Initialize the shader state memory stack
    memoryInit(shaderStateMemory);

    // Initialize the thread memory stack
    memoryInit(threadMemory);

    // Init the bucket we're rendering
    currentXBucket = 0;
    currentYBucket = 0;

    // Init the conditionals
    conditionals = NULL;
    currentRayDepth = 0;
    currentRayLabel = rayLabelPrimary;
    freeStates = NULL;
    inShadow = FALSE;

    // The context owns its object hash: allocated whether or not renderer
    // services are installed or globalArena is checkpointed (GitHub #53)
    traceObjectHash = new TObjectHash[SHADING_OBJECT_CACHE_SIZE];

    // Fill the object pointers with impossible data
    for (int i = 0; i < SHADING_OBJECT_CACHE_SIZE; i++)
        traceObjectHash[i].object = (CSurface *)this;

    // Init the PL hashes
    for (int i = 0; i < PL_HASH_SIZE; i++) {
        plHash[i] = NULL;
        jitPlHash[i] = NULL;
    }

    // Init the stats
    numIndirectDiffuseRays = 0;
    numIndirectDiffuseSamples = 0;
    numOcclusionRays = 0;
    numOcclusionSamples = 0;
    numIndirectDiffusePhotonmapLookups = 0;
    numShade = 0;
    numSampled = 0;
    numShaded = 0;
    vertexMemory = 0;
    peakVertexMemory = 0;
    numTracedRays = 0;
    numReflectionRays = 0;
    numTransmissionRays = 0;
    numGatherRays = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	~CShadingContext
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CShadingContext::~CShadingContext() {

    // Delete the conditionals we allocated
    CConditional *cConditional;
    while ((cConditional = conditionals) != NULL) {
        conditionals = conditionals->next;
        delete cConditional;
    }

    // Ditch the PL hashes
    for (int i = 0; i < PL_HASH_SIZE; i++) {
        CPLLookup *cLookup;
        while ((cLookup = plHash[i]) != NULL) {
            plHash[i] = cLookup->next;
            delete cLookup;
        }
        while ((cLookup = jitPlHash[i]) != NULL) {
            jitPlHash[i] = cLookup->next;
            delete cLookup;
        }
    }

    // Ditch the object hash (its overflow entries live in threadMemory)
    delete[] traceObjectHash;
    traceObjectHash = NULL;

    // Ditch the shading states that have been allocated. A context that never
    // received a state (updateState() was never called) has none to free and
    // no stats to flush (GitHub #53)
    // Save stats pointer before freeing states (pointer lives in state, not context)
    CStats *savedStats = NULL;
    if (currentShadingState != NULL) {
        savedStats = currentShadingState->stats;
        freeState(currentShadingState);
    }
    CShadingState *cState;
    while ((cState = freeStates) != NULL) {
        freeStates = cState->next;

        freeState(cState);
    }
    currentShadingState = NULL;

    // Ditch the thread memory stack
    memoryTini(threadMemory);

    // Ditch the shader state memory stack
    memoryTini(shaderStateMemory);

    // The frame assertions
    assert(vertexMemory == 0);

    // Flush local counters to renderer stats (null in standalone libshader use)
    if (savedStats) {
        // The contexts of several threads (or of several library sessions) flush into the one global CStats: atomic adds, as the counters' own
        // other writers (atomicIncrement) are; the totals are what they were
        auto flush = [](int &counter, int local) { std::atomic_ref<int>(counter).fetch_add(local, std::memory_order_relaxed); };
        flush(savedStats->numIndirectDiffuseRays, numIndirectDiffuseRays);
        flush(savedStats->numIndirectDiffuseSamples, numIndirectDiffuseSamples);
        flush(savedStats->numOcclusionRays, numOcclusionRays);
        flush(savedStats->numOcclusionSamples, numOcclusionSamples);
        flush(savedStats->numIndirectDiffusePhotonmapLookups, numIndirectDiffusePhotonmapLookups);
        flush(savedStats->numShade, numShade);
        flush(savedStats->numSampled, numSampled);
        flush(savedStats->numShaded, numShaded);
        flush(savedStats->numTracedRays, numTracedRays);
        flush(savedStats->numReflectionRays, numReflectionRays);
        flush(savedStats->numTransmissionRays, numTransmissionRays);
        flush(savedStats->numGatherRays, numGatherRays);
    }
}

///////////////////////////////////////////////////////////////////////
// CShadingContext renderer-service accessors (Phase B Steps B3/B4)
//
// All delegate to currentShadingState->services, which points to the
// CRendererServicesImpl singleton in renderer contexts and is nullptr
// in standalone libshader use.
///////////////////////////////////////////////////////////////////////

#define SVC (currentShadingState->services)

bool CShadingContext::rendererIlluminationHook() const { return SVC && SVC->hasIlluminationHook(); }

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	enterRayLevel
// Description			:	Go one ray level deeper (the body of what traceEx() did before the trace)
// Return Value			:	FALSE past the maximum ray depth, nothing changed
// Comments				:
bool CShadingContext::enterRayLevel(const CRayBundle &bundle, int maxRayDepth, CRayLevel &saved) {
    if (currentRayDepth >= maxRayDepth)
        return false;

    saved.savedState = currentShadingState;
    saved.savedLabel = currentRayLabel;

    currentRayDepth++;
    currentRayLabel = bundle.label;

    if (freeStates == NULL)
        freeStates = newState();
    assert(freeStates != NULL); // Rendering always has the renderer's services

    currentShadingState = freeStates;
    freeStates = currentShadingState->next;
    currentShadingState->postShader = bundle.postShader;
    currentShadingState->shutterFraction = nullptr; // set by the shade() that completes the state
    return true;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	leaveRayLevel
// Description			:	Come back from a ray level (what traceEx() did after the trace, in the same order)
// Return Value			:	-
// Comments				:
void CShadingContext::leaveRayLevel(const CRayLevel &saved) {
    currentRayDepth--;
    currentShadingState->next = freeStates;
    freeStates = currentShadingState;

    currentRayLabel = saved.savedLabel;
    currentShadingState = saved.savedState;
}
namespace {

    void resetCallSiteOccurrences(CDrawOccurrences *occurrences); // after CDrawOccurrences, below

    // The tag mixed into a volume step's batch key (Principle I: no magic number): "VSEG"
    constexpr uint64_t kVolumeSegmentBatchTag = 0x56534547ull;

    // The far exit of a ray from the world bound in double precision, clamped to >= s (research R5). A ray that never enters the
    // bound, an empty bound, no bound at all or a non-finite result gives s: a zero-length segment, so I is always finite (FR-007).
    double worldBoundExit(const float *bmin, const float *bmax, const float *from, const float *dir, double s) {
        if (bmin == nullptr || bmax == nullptr)
            return s;
        double tNear = 0, tFar = 1e300;
        for (int k = 0; k < 3; k++) {
            if (bmin[k] > bmax[k])
                return s;
            const double o = from[k], d = dir[k];
            if (d == 0) {
                if (o < bmin[k] || o > bmax[k])
                    return s;
                continue;
            }
            double t0 = (bmin[k] - o) / d, t1 = (bmax[k] - o) / d;
            if (t0 > t1) {
                const double tmp = t0;
                t0 = t1;
                t1 = tmp;
            }
            if (t0 > tNear)
                tNear = t0;
            if (t1 < tFar)
                tFar = t1;
        }
        if (!(tNear <= tFar) || !(tFar < 1e29))
            return s;
        return tFar < s ? s : tFar;
    }

} // namespace

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	shadeVolumeSegments
// Description			:	Run a volume shader once per ray segment (spec 056, research R2)
// Return Value			:	-
// Comments				:	The shader runs in a state of its own, so the hit's varyings (which the gather outputs read) are never
//							touched. The ray depth and label are unchanged (FR-009: the shader runs at its segment's depth). Its
//							globals are zero but P, I, Ci, Oi, time (E stays 0); the spawning surface is the shaded object.
void CShadingContext::shadeVolumeSegments(CShaderInstance *volume, const CSegmentSpawn &spawn, int n, CRay *const *rays, const float *segStart, const float *segEnd, float *Ci, float *Oi) {
    if (volume == nullptr || n <= 0 || currentShadingState == nullptr)
        return;

    CShadingState *const saved = currentShadingState;
    CRendererServices *const svc = saved->services;
    if (svc == nullptr)
        return;

    // A state of our own, from the free list as enterRayLevel() does
    if (freeStates == NULL)
        freeStates = newState();
    if (freeStates == NULL)
        return;
    CShadingState *const ss = freeStates;
    freeStates = ss->next;

    // The guard rails: the step's rays carry no volume, a transmission() inside it is an ordinary secondary call (FR-009, research R2)
    const int savedInShadow = inShadow;
    const openrender::sampling::SubstreamKey savedCursor = drawCursor;
    const uint32_t savedCursorDim = drawCursorDim;
    inShadow = FALSE;
    currentShadingState = ss;
    ss->volumeSegment = TRUE;
    ss->postShader = NULL;
    setShadedObject(spawn.surface, spawn.object, spawn.attributes);

    const float *const bmin = rendererWorldBmin();
    const float *const bmax = rendererWorldBmax();
    const int mgs = svc->maxGridSize();
    const int numVaryings = ss->numVaryings;

    for (int first = 0, chunkIndex = 0; first < n; first += mgs, chunkIndex++) {
        const int m = (n - first) < mgs ? (n - first) : mgs;

        ss->numVertices = ss->numRealVertices = m;
        ss->numUvertices = ss->numVvertices = 0;
        ss->shadingDim = SHADING_0D;
        ss->numActive = m;
        ss->numPassive = 0;
        memset(ss->tags, 0, m * sizeof(int));
        ss->lights = NULL;
        ss->alights = NULL;
        ss->currentLight = NULL;
        ss->currentGather = NULL;
        ss->freeLights = NULL;
        ss->lightsExecuted = FALSE;
        ss->ambientLightsExecuted = FALSE;
        ss->lightCategory = 0;
        ss->lightSideN = nullptr;
        ss->traceSuppressed = nullptr;
        ss->numTraceSuppressed = 0;
        ss->maskSensitive = FALSE;
        for (int a = 0; a < NUM_ACCESSORS; a++)
            ss->locals[a] = NULL;

        // Every global the services list is zero for the points (E is 0 already); then the ones a volume shader is promised
        float **varying = ss->varying;
        for (int j = 0; j < numVaryings; j++) {
            const CVariable *var = svc->globalVariable(j);
            if (var == NULL || var->container == CONTAINER_UNIFORM || var->container == CONTAINER_CONSTANT)
                continue;
            memset(varying[j], 0, (size_t)var->numFloats * m * (ss->isString[j] ? sizeof(char *) : sizeof(float)));
        }
        float *const P = varying[VARIABLE_P];
        float *const I = varying[VARIABLE_I];
        float *const time = varying[VARIABLE_TIME];
        memcpy(varying[VARIABLE_CI], Ci + 3 * first, m * 3 * sizeof(float));
        memcpy(varying[VARIABLE_OI], Oi + 3 * first, m * 3 * sizeof(float));
        for (int i = 0; i < m; i++) {
            const CRay *ray = rays[first + i];
            const double s = segStart[first + i];
            double e = segEnd[first + i];
            if (e >= C_INFINITY)
                e = worldBoundExit(bmin, bmax, ray->from, ray->dir, s);
            if (e < s)
                e = s;
            for (int k = 0; k < 3; k++) {
                P[3 * i + k] = (float)(ray->from[k] + e * ray->dir[k]);
                I[3 * i + k] = (float)((e - s) * ray->dir[k]);
            }
            time[i] = ray->time;
            ss->pointKeys[i] = ray->key;
        }
        ss->shutterFraction = time; // a ray's time is the 0..1 fraction (GitHub #278)

        // The points carry their rays' identities (spec 039), so the step is the same whichever thread runs it
        ss->pointKeysFromRays = TRUE;
        ss->batchKey = openrender::sampling::detail::mix(rays[first]->key.full, (uint64_t)currentRayDepth, kVolumeSegmentBatchTag, (uint64_t)chunkIndex);
        resetCallSiteOccurrences(ss->callSiteOccurrence);
        ss->irradianceBatch.reset();
        drawCursor = openrender::sampling::SubstreamKey{0, 0};
        drawCursorDim = 0;

        memBegin(shaderStateMemory);
        memBegin(threadMemory);
        ss->locals[ACCESSOR_POSTSHADER] = libshader::groupPrepare(volume, shaderStateMemory, varying, m);
        ss->currentShaderInstance = volume;
        libshader::groupExecute(*this, volume, ss->locals[ACCESSOR_POSTSHADER]);
        memEnd(threadMemory);
        memEnd(shaderStateMemory);

        ss->pointKeysFromRays = FALSE;
        ss->currentShaderInstance = NULL;
        memcpy(Ci + 3 * first, varying[VARIABLE_CI], m * 3 * sizeof(float));
        memcpy(Oi + 3 * first, varying[VARIABLE_OI], m * 3 * sizeof(float));
    }

    // Back to the caller's state; the step's state goes back on the free list
    for (int a = 0; a < NUM_ACCESSORS; a++)
        ss->locals[a] = NULL;
    ss->volumeSegment = FALSE;
    ss->lights = NULL;
    ss->freeLights = NULL;
    currentShadingState = saved;
    ss->next = freeStates;
    freeStates = ss;
    drawCursor = savedCursor;
    drawCursorDim = savedCursorDim;
    inShadow = savedInShadow;
}

const float *CShadingContext::rendererWorldBmin() const { return SVC ? SVC->worldBmin() : nullptr; }
const float *CShadingContext::rendererWorldBmax() const { return SVC ? SVC->worldBmax() : nullptr; }
float CShadingContext::rendererClipMin() const { return SVC ? SVC->clipMin() : 0.f; }
float CShadingContext::rendererClipMax() const { return SVC ? SVC->clipMax() : 1.f; }
openrender::shading::IPhotonLookup *CShadingContext::rendererGetPhotonMap(const char *n) { return SVC ? SVC->getPhotonMap(n) : nullptr; }
CTexture3d *CShadingContext::rendererGetCache(const char *h, const char *m, const float *f, const float *t) { return SVC ? SVC->getCache(h, m, f, t) : nullptr; }
CTexture3d *CShadingContext::rendererGetTexture3d(const char *n, int w, const char *ch, const float *f, const float *t, int hier) { return SVC ? SVC->getTexture3d(n, w, ch, f, t, hier) : nullptr; }
int CShadingContext::rendererTexture3dResolve(CTexture3d *t, int n, const char **names, int *entry, int *size) { return (SVC && t) ? SVC->texture3dResolve(t, n, names, entry, size) : 0; }
void CShadingContext::rendererTexture3dLookup(CTexture3d *t, float *dest, const float *P, const float *N, float radius) {
    if (SVC && t)
        SVC->texture3dLookup(t, dest, P, N, radius);
}
void CShadingContext::rendererTexture3dStore(CTexture3d *t, const float *data, const float *P, const float *N, float radius) {
    if (SVC && t)
        SVC->texture3dStore(t, data, P, N, radius);
}
void CShadingContext::rendererSetOffendingObject(openrender::shading::ObjectHandle object) {
    if (SVC)
        SVC->setOffendingObject(object);
}
TextureOpt CShadingContext::textureOptions() const {
    const CShadingScratch &sc = currentShadingState->scratch;
    TextureOpt opt;
    opt.filter = sc.textureParams.filter;
    opt.blur = sc.textureParams.blur;
    opt.width = sc.textureParams.width;
    opt.swidth = sc.textureParams.swidth;
    opt.twidth = sc.textureParams.twidth;
    opt.fill = sc.textureParams.fill;
    opt.samples = sc.textureParams.samples;
    opt.traceSamples = sc.traceParams.samples;
    // A shadow() call's own "bias" (spec 060, FR-014) when it gave one; every other lookup, as before, takes the trace bias of its list ("bias" of environment())
    opt.bias = std::isnan(sc.textureParams.bias) ? sc.traceParams.bias : sc.textureParams.bias;
    opt.stream = {sampling.backend, drawCursor, drawCursorDim};
    opt.sblur = sc.textureParams.sblur >= 0 ? sc.textureParams.sblur : sc.textureParams.blur;
    opt.tblur = sc.textureParams.tblur >= 0 ? sc.textureParams.tblur : sc.textureParams.blur;
    return opt;
}

void CShadingContext::lookupEnvironment(TextureHandle *environment, float *result, const float *D0, const float *D1, const float *D2, const float *D3) {
    TextureOpt opt = textureOptions();
    CTextureSystem *system = libshader::textureSystemOf(this);
    if (environment && system)
        system->environment(environment, opt, system->perthread(thread), D0, D1, D2, D3, result);
    else
        initv(result, opt.fill);
    commitTextureDraws(opt);
}

int CShadingContext::rendererGetGlobalID(const char *n) { return SVC ? SVC->getGlobalID(n) : 0; }
int CShadingContext::rendererShootStep() const { return SVC ? SVC->shootStep() : 1; }
RtFilterFunc CShadingContext::rendererGetFilter(const char *n) const { return SVC ? SVC->getFilter(n) : nullptr; }
RtStepFilterFunc CShadingContext::rendererGetStepFilter(const char *n) const { return SVC ? SVC->getStepFilter(n) : nullptr; }
CVariable *CShadingContext::rendererRetrieveVariable(const char *n) const { return SVC ? SVC->retrieveVariable(n) : nullptr; }

#undef SVC

///////////////////////////////////////////////////////////////////////
// Class				:	CDrawOccurrences
// Description			:	The occurrence counters of the stochastic call sites
//							of one shading invocation (spec 039, research R3.5)
// Comments				:	One array of counters per (shader, call site) that drew
//							so far, one counter per real vertex plus one for the
//							invocation-level (uniform) key. A counter is the number
//							of times its call site has drawn for that vertex, so the
//							n-th execution of a call site in a loop always opens the
//							same sub-stream, whatever other call sites drew.
class CDrawOccurrences {
    public:
        struct Site {
                uint64_t shaderKey;
                unsigned callSite;
                std::vector<uint32_t> counts;
        };

        void reset() { sites.clear(); }

        uint32_t *get(uint64_t shaderKey, unsigned callSite, int numReal) {
            for (Site &site : sites)
                if (site.callSite == callSite && site.shaderKey == shaderKey)
                    return site.counts.data();
            sites.push_back(Site{shaderKey, callSite, std::vector<uint32_t>((size_t)numReal + 1, 0u)});
            return sites.back().counts.data();
        }

    private:
        // A deque would keep the counters in place when a site is added; a vector of
        // vectors moves only the inner vectors' handles, never their storage.
        std::vector<Site> sites;
};

namespace {
    void resetCallSiteOccurrences(CDrawOccurrences *occurrences) {
        if (occurrences != nullptr)
            occurrences->reset();
    }
} // namespace

static uint64_t shaderNameKey(const char *name) {
    uint64_t h = 0x5AD3Eull;
    for (; name != nullptr && *name != '\0'; ++name)
        h = openrender::sampling::detail::mix(h, (uint64_t)(unsigned char)*name);
    return h;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	forgetShaderInstances
// Description			:	Drop everything this context keyed by the address of an instance that no longer exists (spec 052)
// Return Value			:	-
// Comments				:	Never called by the renderer, which frees no instance while its contexts live
void CShadingContext::forgetShaderInstances(const void *const *instances, size_t count) {
    auto gone = [&](const void *p) {
        for (size_t k = 0; k < count; ++k)
            if (instances[k] == p)
                return true;
        return false;
    };
    for (int i = 0; i < PL_HASH_SIZE; i++) {
        CPLLookup **tables[2] = {&plHash[i], &jitPlHash[i]};
        for (CPLLookup **head : tables) {
            CPLLookup **link = head;
            while (*link != NULL) {
                CPLLookup *cLookup = *link;
                if (gone(cLookup->instance)) {
                    *link = cLookup->next;
                    delete cLookup;
                }
                else
                    link = &cLookup->next;
            }
        }
    }
    shaderKeyInstance = nullptr;
    for (ShaderKeyCacheEntry &e : shaderKeyCache)
        if (gone(e.instance))
            e.instance = nullptr;
}

void CShadingContext::forgetAllShaderInstances() {
    for (int i = 0; i < PL_HASH_SIZE; i++) {
        CPLLookup *cLookup;
        while ((cLookup = plHash[i]) != NULL) {
            plHash[i] = cLookup->next;
            delete cLookup;
        }
        while ((cLookup = jitPlHash[i]) != NULL) {
            jitPlHash[i] = cLookup->next;
            delete cLookup;
        }
    }
    shaderKeyInstance = nullptr;
    for (ShaderKeyCacheEntry &e : shaderKeyCache)
        e.instance = nullptr;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	drawCounters
// Description			:	The occurrence counters of a call site of the shader
//							that is executing (spec 039)
// Return Value			:	-
// Comments				:	The shader's key is its
//							name: the same for the interpreter and the JIT, so a
//							shader draws the same values in both.
uint32_t *CShadingContext::drawCounters(unsigned callSite) {
    CShadingState *state = currentShadingState;
    if (state->callSiteOccurrence == nullptr)
        state->callSiteOccurrence = new CDrawOccurrences;
    if (state->currentShaderInstance != shaderKeyInstance) {
        shaderKeyInstance = state->currentShaderInstance;
        // The shader's name and the instance's own identity: two instances of one shader (two lights
        // of one kind) keep separate streams and occurrence counters.
        // The name hash is kept per context (each thread has its own) for the last instances
        // seen: under an illuminance loop the context switches between the surface and its
        // lights at every iteration (spec 039, T114).
        if (shaderKeyInstance == nullptr)
            shaderKeyValue = 0;
        else {
            ShaderKeyCacheEntry &e = shaderKeyCache[((uintptr_t)shaderKeyInstance >> 4) & (kShaderKeyCacheSize - 1)];
            if (e.instance != shaderKeyInstance || e.instanceKey != shaderKeyInstance->instanceKey) {
                e.instance = shaderKeyInstance;
                e.instanceKey = shaderKeyInstance->instanceKey;
                e.key = openrender::sampling::detail::mix(shaderNameKey(const_cast<CShaderInstance *>(shaderKeyInstance)->getName()), shaderKeyInstance->instanceKey);
            }
            shaderKeyValue = e.key;
        }
    }
    return state->callSiteOccurrence->get(shaderKeyValue, callSite, state->numRealVertices);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	drawSubstream
// Description			:	Open the sub-stream of one execution of a stochastic call
// Return Value			:	-
// Comments				:	vertex < 0: the invocation-level key, for a uniform call
//							(there is none in RSL source today: random() cannot be
//							assigned to a uniform). A real vertex consumes an
//							occurrence; a derivative-offset tail vertex (index >=
//							numRealVertices, interleaved pairs after the real
//							ones) takes its real vertex's current one, so the
//							draws, and with them Du()/Dv() of a draw, are the same.
openrender::sampling::SubstreamKey CShadingContext::drawSubstream(int vertex, uint32_t *counts, unsigned callSite, uint32_t samplesPerCall,
                                                                    openrender::sampling::SampleKey *pointOut, uint32_t *occurrenceOut) {
    using namespace openrender::sampling;
    CShadingState *state = currentShadingState;
    const int numReal = state->numRealVertices;
    SampleKey point;
    uint32_t occurrence;

    if (vertex < 0) {
        point.full = point.path = state->batchKey;
        point.pixelSampleIndex = -1;
        point.kind = static_cast<uint8_t>(SampleKind::Cell);
        occurrence = counts[numReal]++;
    }
    else {
        point = state->pointKeys[vertex];
        if (vertex < numReal)
            occurrence = counts[vertex]++;
        else {
            const uint32_t used = counts[(vertex - numReal) / 2];
            occurrence = used > 0 ? used - 1 : 0;
        }
    }
    if (pointOut != nullptr)
        *pointOut = point;
    if (occurrenceOut != nullptr)
        *occurrenceOut = occurrence;
    // The point-and-shader part of the key is kept per vertex for every call of this shader
    // at this point (spec 039, T114); it is recomputed when the point's key or the shader
    // changes, so the value is always substream()'s.
    uint64_t partial;
    if (vertex >= 0) {
        if ((size_t)vertex >= partialKeyCache.size())
            partialKeyCache.resize((size_t)vertex + 1);
        PartialKeyEntry &e = partialKeyCache[vertex];
        const uint64_t base = point.pixelSampleIndex >= 0 ? point.path : point.full;
        if (!e.valid || e.base != base || e.shaderKey != shaderKeyValue) {
            e.base = base;
            e.shaderKey = shaderKeyValue;
            e.partial = openrender::sampling::substreamPartial(point, shaderKeyValue);
            e.valid = true;
        }
        partial = e.partial;
    }
    else
        partial = openrender::sampling::substreamPartial(point, shaderKeyValue);
    return openrender::sampling::substreamFromPartial(partial, point, (uint16_t)callSite, occurrence, (uint16_t)currentRayDepth, samplesPerCall);
}

void CShadingContext::keyedRandom(int vertex, uint32_t *counts, unsigned callSite, float *res, int n) {
    const openrender::sampling::SubstreamKey sub = drawSubstream(vertex, counts, callSite, 1);
    for (int k = 0; k < n; k++)
        res[k] = openrender::sampling::drawAt1D(sampling.backend, sub, (uint32_t)k, 0);
}

void CShadingContext::resetDrawOccurrences() {
    if (currentShadingState->callSiteOccurrence != nullptr)
        currentShadingState->callSiteOccurrence->reset();
    currentShadingState->irradianceBatch.reset(); // a new batch (spec 040)
    drawCursor = openrender::sampling::SubstreamKey{0, 0};
    drawCursorDim = 0;
}

void CShadingContext::bindDraws(int vertex, uint32_t *counts, unsigned callSite, uint32_t samplesPerCall) {
    if (counts == nullptr)
        return;
    drawCursor = drawSubstream(vertex, counts, callSite, samplesPerCall);
    drawCursorDim = 0;
}

void CShadingContext::bindLocationDraws(CTraceLocation *location, int vertex, uint32_t *counts, unsigned callSite) {
    // GitHub #279: every call that makes a ray location comes through here with the point's index; a suppressed point's rays are not traced (traceReflection, traceTransmission)
    location->suppressed = false;
    if (currentShadingState->traceSuppressed != nullptr && vertex >= 0 && vertex < currentShadingState->numRealVertices && currentShadingState->traceSuppressed[vertex]) {
        location->suppressed = true;
        ++currentShadingState->numTraceSuppressed;
    }
    location->keyed = counts != nullptr;
    if (location->keyed) {
        location->sub = drawSubstream(vertex, counts, callSite, (uint32_t)location->numSamples, &location->key, &location->occurrence);
        location->callSite = callSite;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	fillPointKeys
// Description			:	Give the points about to be shaded their sample
//							identities (spec 039, research R3.3/R3.4/R3.7/R3.10a)
// Return Value			:	-
// Comments				:	Grid points get the cell key of (object, u, v): the
//							object's stable identity and the parametric coordinates
//							the sampler just wrote, so the same point has the same
//							key whichever grid, bucket, thread or process shades it.
//							A point set (shading dimension 0) has no (u, v): its key
//							comes from the point's index in the object. Ray hits
//							already carry the key of their ray (the hider set it);
//							only their derivative-offset tail vertices are filled,
//							from their real vertex.
void CShadingContext::fillPointKeys(const CSurface *surface, uint64_t stableId, EShadingDim dim, bool report) {
    using openrender::sampling::cellKey;
    CShadingState *state = currentShadingState;
    const int numReal = state->numRealVertices;
    if (state->callSiteOccurrence != nullptr)
        state->callSiteOccurrence->reset(); // a new shading invocation: every call site starts at occurrence 0
    state->irradianceBatch.reset();         // and the irradiance batch (spec 040) is empty
    drawCursor = openrender::sampling::SubstreamKey{0, 0}; // a lookup that nobody bound draws from a fixed sub-stream
    drawCursorDim = 0;
    const float *u = state->varying[VARIABLE_U];
    const float *v = state->varying[VARIABLE_V];

    if (!state->pointKeysFromRays) {
        const uint64_t id = stableId;
        if (dim == SHADING_0D) {
            // The whole point set is shaded in one call: the index is the point's identity
            for (int i = 0; i < numReal; i++)
                state->pointKeys[i] = cellKey(id, 0.0f, 0.0f, (uint32_t)i, sampling.frame, sampling.seed);
        }
        else {
            for (int i = 0; i < numReal; i++)
                state->pointKeys[i] = cellKey(id, u[i], v[i], 0u, sampling.frame, sampling.seed);
        }

        // The invocation-level key (uniform random()): the grid's parametric origin
        const float u0 = (dim == SHADING_0D || numReal == 0) ? 0.0f : u[0];
        const float v0 = (dim == SHADING_0D || numReal == 0) ? 0.0f : v[0];
        state->batchKey = openrender::sampling::detail::mix(cellKey(id, u0, v0, 0u, sampling.frame, sampling.seed).full, 0xBA7C4ull);
    }

    // Derivative-offset tail vertices copy their real vertex's key
    if (state->numVertices > numReal)
        for (int i = 0; i < numReal; i++) {
            state->pointKeys[numReal + 2 * i] = state->pointKeys[i];
            state->pointKeys[numReal + 2 * i + 1] = state->pointKeys[i];
        }

    // The hook reports the grids that are shaded, not the dicer's displacement-only probes
    if (report && pointKeyObserver != nullptr) {
        const CPointKeyReport keyReport{surface, numReal, state->pointKeys, u, v, dim, FALSE, inShadow, currentRayDepth,
                                        rendererIlluminationHook() ? 1 : 0};
        pointKeyObserver(keyReport);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	shade2D
// Description			:	Sample/Shade bunch of points
// Return Value			:	-
// Comments				:	Thread safe
//
//
//
//	Preconditions:
//	!!!	->	u,v,time,I		fields of varying must be set
// L, Cl and Ol of a shading state set to 0 (the state before the first light runs, GitHub #236; and an Atmosphere's, spec 059 FR-010).
static inline void zeroLightGlobals(float *const *varying, int numVertices) {
    memset(varying[VARIABLE_L], 0, sizeof(float) * 3 * numVertices);
    memset(varying[VARIABLE_CL], 0, sizeof(float) * 3 * numVertices);
    memset(varying[VARIABLE_OL], 0, sizeof(float) * 3 * numVertices);
}

void CShadingContext::shade(const ShaderGlobals &g, IPointSource &src) {
    const CAttributes *currentAttributes = src.attributes();
    const EShadingDim dim = (g.shape == BatchShape::Grid) ? SHADING_2D_GRID : (g.shape == BatchShape::Span) ? SHADING_2D : SHADING_0D;
    const int displaceOnly = (g.pass == ShadingPass::Full) ? FALSE : (g.pass == ShadingPass::DisplaceOnly) ? TRUE : 3;
    // The producer sets gridU and gridV for every shape; a description that does not (a test's span) is numPoints x 1
    const int uVertices = (g.gridU > 0) ? g.gridU : g.numPoints;
    const int vVertices = (g.gridV > 0) ? g.gridV : 1;
    unsigned int usedParameters = src.requestedParameters();
    float **varying = currentShadingState->varying;
    float ***locals = currentShadingState->locals;
    CShaderInstance *displacement;
    CShaderInstance *surface;
    CShaderInstance *atmosphere;
    int i;
    const CSurface *savedSurface;
    ObjectHandle savedObject;
    const CAttributes *savedAttributes;
    openrender::shading::SurfaceStepPlan plan; // spec 035: the color path unless the attribute or the scene mode says otherwise

    assert(uVertices > 0);
    assert(vVertices > 0);

    // Every call gives its points sample identities (spec 039), the displacement-only passes of
    // the dicer (bounding and grid-size probes) included: a displacement shader's random() must
    // draw the same for a point in a probe pass and in the full shading pass, whichever thread
    // runs them.

    // This is the number of vertices we will be sampling/shading
    int numVertices = g.numPoints;
    assert(numVertices == uVertices * vVertices);
    assert(!currentShadingState->services || numVertices <= currentShadingState->services->maxGridSize());
    assert(numVertices > 0);

    // The test observer sees the batch before the branch runs
    if (shadeBatchObserver != nullptr) {
        EShadeBranch branch = SHADEBRANCH_FULL;
        if (displaceOnly == 3)
            branch = SHADEBRANCH_DISPLACE_ESTIMATE;
        else if (displaceOnly != FALSE)
            branch = SHADEBRANCH_DISPLACE_ONLY;
        else if (g.rayType == RayType::Shadow)
            branch = (g.hitMode == HitMode::Primitive) ? SHADEBRANCH_SHADOW_PRIMITIVE : SHADEBRANCH_FULL;
        else if (g.rayType == RayType::Secondary)
            branch = (g.hitMode == HitMode::Primitive) ? SHADEBRANCH_SPECULAR_PRIMITIVE : SHADEBRANCH_FULL;
        else if (g.rayType == RayType::Camera && g.hitMode == HitMode::Primitive)
            branch = SHADEBRANCH_CAMERA_PRIMITIVE;
        const CShadeBatchReport batch{src.surface(), &g, dim, displaceOnly, inShadow, currentRayDepth, rendererIlluminationHook() ? 1 : 0, branch};
        shadeBatchObserver(batch);
    }

    // Update the stats
    numShade++;
    numSampled += numVertices;

    // Are we just displacing the surface ?
    if (displaceOnly == FALSE) {

        // Are we in a shadow ray ?
        if (g.rayType == RayType::Shadow) {

            // Yes, are we supposed to shade the objects in the shadow ?
            if (g.hitMode == HitMode::Primitive) {

                // No, just copy the color/opacity from the attributes field. The colour is written too, as the secondary branch
                // below does: nothing reads it for the opacity of a shadow ray, but the volume step the hider runs next
                // (postShade) must see the colour the hit produced, not whatever the state's buffer held (spec 056, FR-005)
                float *opacity = varying[VARIABLE_OI];
                float *color = varying[VARIABLE_CI];
                int i;
                const float *so = currentAttributes->surfaceOpacity;
                const float *sc = currentAttributes->surfaceColor;

                for (i = numVertices; i > 0; i--, opacity += 3, color += 3) {
                    movvv(opacity, so);
                    movvv(color, sc);
                }

                // Nothing more to do here, just return
                return;
            }

            // The transmission must be shade at this point
            assert(g.hitMode == HitMode::Shade);

            // We need to execute the shaders
            displacement = NULL; // currentAttributes->displacement;	// We probably don't need to execute the displacement shader
            surface = shaderInstanceOf(currentAttributes->surface());
            atmosphere = NULL;
        }
        else {
            // check the hit mode

            // A secondary hit with specularhitmode "primitive" is not shaded. A camera hit always is: camerahitmode only
            // replaces its opacity, after the shaders (below)
            if (g.rayType == RayType::Secondary && g.hitMode == HitMode::Primitive) {
                // No, just copy the color/opacity from the attributes field
                float *opacity = varying[VARIABLE_OI];
                float *color = varying[VARIABLE_CI];
                int i;
                const float *so = currentAttributes->surfaceOpacity;
                const float *sc = currentAttributes->surfaceColor;

                for (i = numVertices; i > 0; i--, opacity += 3, color += 3) {
                    movvv(opacity, so);
                    movvv(color, sc);
                }

                // Nothing more to do here, just return
                return;
            }

            // We need to execute the shaders
            if (currentAttributes->flags & ATTRIBUTES_FLAGS_MATTE) {
                displacement = shaderInstanceOf(currentAttributes->displacement());
                surface = shaderInstanceOf(currentAttributes->surface()); // execute the surface shader for the output opacity
                atmosphere = NULL;
            }
            else {
                displacement = shaderInstanceOf(currentAttributes->displacement());
                surface = shaderInstanceOf(currentAttributes->surface());
                atmosphere = shaderInstanceOf(currentAttributes->atmosphere());
            }
        }

        // Spec 035, the closure surface step. The inline fast test: when neither the attribute nor the scene mode says anything the code below
        // runs as it always did, with no call; otherwise planSurfaceStep() decides the plan (and ORs the geometry a consumer needs into
        // usedParameters, only when it builds trees). A governing Bxdf is the third term: it replaces the surface that runs (IR-026) or runs none.
        // Spec 042: the fourth term is a frame the direct integrator renders (the transport), whose plan applies `surfacefallback` to a Surface with no mode set.
        if (currentAttributes->closureMode != EClosureMode::Unset || (closureFrameObject != nullptr && closureFrameObject->sceneMode() != openrender::shading::ClosureMode::Unset) ||
            currentAttributes->governingMaterial() == EMaterialBinding::Bxdf ||
            (closureFrameObject != nullptr && closureFrameObject->transport() == openrender::shading::ClosureFrame::Transport::Direct))
            plan = openrender::shading::planSurfaceStep(*this, *currentAttributes, surface, g, usedParameters);

        // Prepare the used parameters by the shaders
        usedParameters |= currentAttributes->usedParameters | (currentShadingState->services ? currentShadingState->services->additionalParameters() : 0u);

        // The cell key reads (u, v)
        usedParameters |= PARAMETER_U | PARAMETER_V;

        // Prepare the locals
        for (int a = 0; a < NUM_ACCESSORS; a++)
            locals[a] = NULL;
    }
    else {

        // We are only interested in the surface position, not the color
#ifdef IGNORE_DISPLACEMENTS_FOR_DICING
        if ((!currentAttributes->displacement()) ||
            ((usedParameters & PARAMETER_RAYTRACE) && (!(currentAttributes->flags & ATTRIBUTES_FLAGS_DISPLACEMENTS))) ||
            (displaceOnly & 2)) {
#else
        if ((!currentAttributes->displacement()) ||
            ((usedParameters & PARAMETER_RAYTRACE) && (!(currentAttributes->flags & ATTRIBUTES_FLAGS_DISPLACEMENTS)))) {
#endif
            [[maybe_unused]] const int savedParameters = usedParameters;

            // No, just sample the geometry
            // Note: we pass NULL for each of the locals here because we do not wish
            // to expand them (we're not running shaders) yet.  This causes the
            // interpolation to local shader vars from the pl not to occur
            for (int a = 0; a < NUM_ACCESSORS; a++)
                locals[a] = NULL;

            src.sample(0, numVertices, varying, locals, usedParameters);
            src.interpolate(numVertices, varying, locals);

            // We're not shading just sampling
            if (usedParameters & PARAMETER_N) {
                assert(savedParameters & PARAMETER_NG);

                // Flip the normal vector ?
                if (currentAttributes->flags & ATTRIBUTES_FLAGS_INSIDE) {
                    int i = numVertices;
                    float *N = varying[VARIABLE_NG];

                    for (; i > 0; i--) {
                        *N++ *= -1;
                        *N++ *= -1;
                        *N++ *= -1;
                    }
                }

                memcpy(varying[VARIABLE_N], varying[VARIABLE_NG], numVertices * 3 * sizeof(float));
                {
                    float *nPtr = varying[VARIABLE_N];
                    for (int k = 0; k < numVertices; k++, nPtr += 3) {
                        if (isZerovf(nPtr)) {
                            info(CODE_MATH, "Degenerate surface normal (zero Ng) at vertex %d; using default (0,1,0)\n", k);
                            nPtr[0] = 0.0f;
                            nPtr[1] = 1.0f;
                            nPtr[2] = 0.0f;
                        }
                    }
                }
            }

            // We're done here
            return;
        }

        // Prepare the locals
        for (int a = 0; a < NUM_ACCESSORS; a++)
            locals[a] = NULL;

        // We need to execute the displacement shader, so get ready
        displacement = shaderInstanceOf(currentAttributes->displacement());
        surface = NULL;
        atmosphere = NULL;

        // Note: we check for message passing with displacement and prepare appopriately below
    }

    // We're shading
    savedSurface = currentShadingState->currentSurface;
    savedObject = currentShadingState->currentObject;
    savedAttributes = currentShadingState->currentAttributes;
    setShadedObject(src.surface(), g.object, currentAttributes);
    currentShadingState->numUvertices = uVertices;
    currentShadingState->numVvertices = vVertices;
    currentShadingState->numVertices = numVertices;

    // Checkpoint the shader state stack
    memBegin(shaderStateMemory);

    // Allocate the caches for the shaders being executed
    // Spec 035: while a Bxdf governs the surface that runs is the substitute, but displacement and atmosphere shaders that pass messages read
    // the Surface of the slot (RISpec 3.2 section 15.8): its locals are prepared, not run, in ACCESSOR_SURFACE and the substitute gets its own
    float **substituteLocals = NULL;
    if (plan.messageSurface != NULL) {
        if (surface != NULL)
            substituteLocals = libshader::groupPrepare(surface, shaderStateMemory, varying, numVertices);
        locals[ACCESSOR_SURFACE] = libshader::groupPrepare(plan.messageSurface, shaderStateMemory, varying, numVertices);
    }
    else if (surface != NULL)
        locals[ACCESSOR_SURFACE] = libshader::groupPrepare(surface, shaderStateMemory, varying, numVertices);
    if (displacement != NULL)
        locals[ACCESSOR_DISPLACEMENT] = libshader::groupPrepare(displacement, shaderStateMemory, varying, numVertices);
    if (atmosphere != NULL)
        locals[ACCESSOR_ATMOSPHERE] = libshader::groupPrepare(atmosphere, shaderStateMemory, varying, numVertices);

    if (displaceOnly == TRUE) {
        // Verify if we have to prepare other shaders, even though displacing
        // due to message passing this _has_ to be after the shaderStateMemory checkPoint
        usedParameters = displacement->requiredParameters() | PARAMETER_P | PARAMETER_N;

        // The cell key reads (u, v), in the surface's own parametric space as the full pass has them
        usedParameters |= PARAMETER_U | PARAMETER_V;

        if (usedParameters & PARAMETER_MESSAGEPASSING) {
            // displacement shader uses messsage passing, must prepare but not execute
            // the surface and atmosphere shaders
            if (currentAttributes->surface())
                locals[ACCESSOR_SURFACE] = libshader::groupPrepare(currentAttributes->surface().get(), shaderStateMemory, varying, numVertices);
            if (currentAttributes->atmosphere())
                locals[ACCESSOR_ATMOSPHERE] = libshader::groupPrepare(currentAttributes->atmosphere().get(), shaderStateMemory, varying, numVertices);
        }
    }

    // We do not prepare interior or exterior as these are limited to passing default values (no outputs, they don't recieve pl variables)

    // If we need derivative information, treat differently
    if ((usedParameters & PARAMETER_DERIVATIVE) && (dim != SHADING_0D)) { // Notice: we can not differentiate a 0 dimentional point set

        if (dim == SHADING_2D) { // We're raytracing, so the derivative computation is different
            const int numRealVertices = numVertices;
            numVertices *= 3; // For the extra derivative vertices
            currentShadingState->numVertices = numVertices;
            currentShadingState->numRealVertices = numRealVertices;
            currentShadingState->shadingDim = SHADING_2D;
            currentShadingState->numActive = numVertices;
            currentShadingState->numPassive = 0;

            // Sample the object at the main intersection points
            usedParameters |= PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_P;
            const unsigned int shadingParameters = usedParameters;
            src.sample(0, numRealVertices, varying, locals, usedParameters);
            usedParameters = shadingParameters; // Restore the required parameters for the second round of shading

            float *dPdu = varying[VARIABLE_DPDU];
            float *dPdv = varying[VARIABLE_DPDV];
            float *du = varying[VARIABLE_DU];
            float *dv = varying[VARIABLE_DV];
            float *u = varying[VARIABLE_U];
            float *v = varying[VARIABLE_V];
            float *time = varying[VARIABLE_TIME];
            float *I = varying[VARIABLE_I];
            int j;

            // Compute du/dv
            for (i = 0, j = numRealVertices; i < numRealVertices; i++, I += 3, dPdu += 3, dPdv += 3) {
                const float lengthu = dotvv(dPdu, dPdu);
                const float lengthv = dotvv(dPdv, dPdv);
                const float lengthi = dotvv(I, I);

                float ku = dotvv(I, dPdu);
                ku = isqrtf((lengthu * lengthi - (ku * ku)) / (lengthu * lengthi + C_EPSILON));
                float kv = dotvv(I, dPdv);
                kv = isqrtf((lengthv * lengthi - (kv * kv)) / (lengthv * lengthi + C_EPSILON));

                const float dest = du[i]; // The ray crosssection at the intersection
                // Note: we are clamping the maximal du dv because otherwise the surface
                // sampling becomes grossly inaccurate, and in recursive raytracing, db
                // grows unboundedly, causing inf and nan, and messing up filtering
                // These are the 0-1 patch uvs, not the expanded range uvs, so this is OK.
                float computedDud = ku * dest * isqrtf(lengthu) + C_EPSILON;
                float dud;
                if (1.0f < computedDud) {
                    dud = 1.0f;
                }
                else {
                    dud = computedDud;
                }
                float computedDvd = kv * dest * isqrtf(lengthv) + C_EPSILON;
                float dvd;
                if (1.0f < computedDvd) {
                    dvd = 1.0f;
                }
                else {
                    dvd = computedDvd;
                }

                // Create one more shading point at (u + du,v)
                u[j] = u[i] + dud;
                v[j] = v[i];
                time[j] = time[i];
                movvv(varying[VARIABLE_I] + j * 3, I);
                du[i] = dud;
                du[j] = dud;
                dv[j] = dvd;
                j++;

                // Create one more shading point at (u,v + dv)
                u[j] = u[i];
                v[j] = v[i] + dvd;
                time[j] = time[i];
                movvv(varying[VARIABLE_I] + j * 3, I);
                dv[i] = dvd;
                du[j] = dud;
                dv[j] = dvd;
                j++;
            }

            // Sample the object again, this time at the extra shading points
            src.sample(numRealVertices, 2 * numRealVertices, varying, locals, usedParameters);

            // Interpolate the various variables defined on the object
            src.interpolate(numVertices, varying, locals);
        }
        else {
            // We're shading a regular grid, so take the shortcut while computing the surface derivatives
            int i;
            const float shadingRate = currentAttributes->shadingRate;

            assert(dim == SHADING_2D_GRID);

            currentShadingState->numRealVertices = numVertices;
            currentShadingState->shadingDim = SHADING_2D_GRID;
            currentShadingState->numActive = numVertices;
            currentShadingState->numPassive = 0;

            // First sample the object at the grid vertices
            usedParameters |= PARAMETER_P | PARAMETER_DPDU | PARAMETER_DPDV;

            // Sample the object
            src.sample(0, numVertices, varying, locals, usedParameters);

            // Interpolate the various variables defined on the object
            src.interpolate(numVertices, varying, locals);

            // Compute I (incident ray direction, camera space), unless the source provided it (E9)
            const unsigned int provided = src.providedParameters();
            if ((provided & PARAMETER_I) == PARAMETER_I) {
                // the caller's I stays
            }
            else if (currentShadingState->services && currentShadingState->services->projection() == OPTIONS_PROJECTION_PERSPECTIVE) {
                // For perspective: I = P (camera-space position is the ray direction * t)
                memcpy(varying[VARIABLE_I], varying[VARIABLE_P], numVertices * 3 * sizeof(float));
            }
            else {
                float *I = varying[VARIABLE_I];
                const float *P = varying[VARIABLE_P];
                for (i = numVertices; i > 0; i--, I += 3, P += 3)
                    initv(I, 0, 0, P[COMP_Z]);
            }

            // Compute per-vertex du/dv using the same geometry-based formula as the
            // raytrace hider (SHADING_2D path, lines 757-786), scaled by shadingRate
            // so REYES shading-rate semantics are preserved.  This replaces the old
            // screen-projection approach, which was tessellation-dependent and lacked
            // the sin(angle) correction for oblique surfaces.
            {
                float *du = varying[VARIABLE_DU];
                float *dv = varying[VARIABLE_DV];
                const float *dPdu_p = varying[VARIABLE_DPDU];
                const float *dPdv_p = varying[VARIABLE_DPDV];
                const float *I_p = varying[VARIABLE_I];
                const bool isPersp = (currentShadingState->services && currentShadingState->services->projection() == OPTIONS_PROJECTION_PERSPECTIVE);

                for (i = 0; i < numVertices; i++, I_p += 3, dPdu_p += 3, dPdv_p += 3) {
                    const float lengthu = dotvv(dPdu_p, dPdu_p);
                    const float lengthv = dotvv(dPdv_p, dPdv_p);
                    const float lengthi = dotvv(I_p, I_p);

                    // Ray footprint in camera space at depth t, scaled by shadingRate
                    const float dest = isPersp
                                           ? shadingRate * currentShadingState->services->dxdPixel() / currentShadingState->services->imagePlane() * sqrtf(lengthi)
                                           : shadingRate * (currentShadingState->services ? currentShadingState->services->dxdPixel() : 1.0f);

                    // ku = sin(angle between I and dPdu): perpendicular component
                    float ku = dotvv(I_p, dPdu_p);
                    ku = isqrtf((lengthu * lengthi - ku * ku) / (lengthu * lengthi + C_EPSILON));
                    float dud = ku * dest * isqrtf(lengthu) + C_EPSILON;
                    if (dud > 1.0f)
                        dud = 1.0f;

                    float kv = dotvv(I_p, dPdv_p);
                    kv = isqrtf((lengthv * lengthi - kv * kv) / (lengthv * lengthi + C_EPSILON));
                    float dvd = kv * dest * isqrtf(lengthv) + C_EPSILON;
                    if (dvd > 1.0f)
                        dvd = 1.0f;

                    if ((provided & PARAMETER_DU) != PARAMETER_DU)
                        du[i] = dud;
                    if ((provided & PARAMETER_DV) != PARAMETER_DV)
                        dv[i] = dvd;
                }
            }
        }
    }
    else {
        // No derivative information is needed
        currentShadingState->shadingDim = dim;
        currentShadingState->numRealVertices = numVertices;
        currentShadingState->numActive = numVertices;
        currentShadingState->numPassive = 0;

        // Sample the object
        src.sample(0, numVertices, varying, locals, usedParameters);

        // Interpolate the various variables defined on the object
        src.interpolate(numVertices, varying, locals);

        // Compute the I (unless the source provided it: E9)
        if (currentRayDepth == 0 && (src.providedParameters() & PARAMETER_I) != PARAMETER_I) {
            if (currentShadingState->services && currentShadingState->services->projection() == OPTIONS_PROJECTION_PERSPECTIVE) {
                memcpy(varying[VARIABLE_I], varying[VARIABLE_P], numVertices * 3 * sizeof(float));
            }
            else {
                float *I = varying[VARIABLE_I];
                const float *P = varying[VARIABLE_P];
                for (i = numVertices; i > 0; i--, I += 3, P += 3)
                    initv(I, 0, 0, P[COMP_Z]);
            }
        }
    }

    // Give the points their sample identities (spec 039)
    fillPointKeys(src.surface(), src.stableId(), dim, displaceOnly == FALSE);

    // Clear the tags for shader execution
    memset(currentShadingState->tags, 0, numVertices * sizeof(int));

    // Fill in the uninitialized variables from the attributes
    CRendererServices *svc = currentShadingState->services;
    if (currentAttributes->next != NULL) {
        complete(numVertices, varying, usedParameters, currentAttributes, currentAttributes->next, svc, currentShadingState->shutterFractionStore, currentShadingState->shutterFraction);
    }
    else {
        complete(numVertices, varying, usedParameters, currentAttributes, svc, currentShadingState->shutterFractionStore, currentShadingState->shutterFraction);
    }

    // L, Cl and Ol are defined only inside illuminance (RISpec 3.2, table 12.1): outside it they read as zero, not as what the last point's
    // lights left in the buffers (GitHub #236). Illuminance writes them for every point it runs a light for.
    zeroLightGlobals(varying, numVertices);

    // A parameter default that reads a moving coordinate system has the value it has at each point's shutter fraction (GitHub #285): prepare()
    // copied the shutter-open one, and the fractions are only known now. Nothing happens for a shader whose init read no moving system.
    if (currentShadingState->shutterFraction != nullptr) {
        const float *const fraction = currentShadingState->shutterFraction;
        if (plan.messageSurface != NULL) {
            if (surface != NULL)
                libshader::groupRefreshMovingDefaults(surface, substituteLocals, numVertices, fraction);
            libshader::groupRefreshMovingDefaults(plan.messageSurface, locals[ACCESSOR_SURFACE], numVertices, fraction);
        }
        else if (surface != NULL)
            libshader::groupRefreshMovingDefaults(surface, locals[ACCESSOR_SURFACE], numVertices, fraction);
        if (displacement != NULL)
            libshader::groupRefreshMovingDefaults(displacement, locals[ACCESSOR_DISPLACEMENT], numVertices, fraction);
        if (atmosphere != NULL)
            libshader::groupRefreshMovingDefaults(atmosphere, locals[ACCESSOR_ATMOSPHERE], numVertices, fraction);
    }

    // Save the memory here
    memBegin(threadMemory);

    // Set up lighting here incase displacement shader uses lighting

    // No lights are executed yet
    currentShadingState->lightsExecuted = FALSE;
    currentShadingState->ambientLightsExecuted = FALSE;
    currentShadingState->lightCategory = 0;

    // Clear out previous lights etc
    currentShadingState->lights = NULL;
    currentShadingState->alights = NULL;
    currentShadingState->currentLight = NULL;
    currentShadingState->currentGather = NULL;
    currentShadingState->freeLights = NULL;

    // Run the displacement shader here
    if (displacement != NULL) {
        libshader::groupExecute(*this, displacement, locals[ACCESSOR_DISPLACEMENT]);

        if (pointDisplacedObserver != nullptr) {
            const CPointDisplacedReport report{src.surface(), displaceOnly, currentShadingState->numRealVertices, varying[VARIABLE_U],
                                               varying[VARIABLE_V], varying[VARIABLE_P], dim, inShadow, currentRayDepth,
                                               rendererIlluminationHook() ? 1 : 0};
            pointDisplacedObserver(report);
        }
    }

    // Do we need to run the surface shader?
    if (displaceOnly == FALSE) {

        // Is there a surface shader ?
        if (plan.buildTrees) {
            // spec 035: both / closures, or a Bxdf with a consumer (no surface runs, `surface` is null)
            if (surface != NULL)
                numShaded += numVertices;
            openrender::shading::runSurfaceStep(*this, plan, surface, locals[ACCESSOR_SURFACE], threadMemory);
        }
        else if (surface != NULL) {
            numShaded += numVertices;
            libshader::groupExecute(*this, surface, plan.messageSurface != NULL ? substituteLocals : locals[ACCESSOR_SURFACE]);
        }
        else {
            // No surface shader eh, make up a color

            // Overwrite the colors if not specified by the primitives
            if (usedParameters & PARAMETER_CS) {
                const float *Cs = currentAttributes->surfaceColor;
                float *C = varying[VARIABLE_CI];
                for (i = numVertices; i > 0; i--, C += 3)
                    movvv(C, Cs);
            }

            // Overwrite the opacity if not specified by the primitive
            if (usedParameters & PARAMETER_OS) {
                const float *Os = currentAttributes->surfaceOpacity;
                float *O = varying[VARIABLE_OI];
                for (i = numVertices; i > 0; i--, O += 3)
                    movvv(O, Os);
            }

            // Get the variables
            float *C = varying[VARIABLE_CI];
            float *N = varying[VARIABLE_N];
            float *I = varying[VARIABLE_I];

            // Do a simple dot product shading here
            for (i = numVertices; i > 0; i--) {
                normalizevf(N);
                normalizevf(I);

                mulvf(C, absf(dotvv(I, N)));
                C += 3;
                N += 3;
                I += 3;
            }
        }

        // Is there an atmosphere shader ?
        // Spec 042 (FR-021, contracts/estimator-and-cells.md section 3): when the plan delivers to a consumer that writes outputs, the atmosphere runs after the outputs are copied into
        // Ci and Oi (it fogs the colour the consumer lit, not the Ci of 0 a Bxdf leaves); every other plan runs it where it always ran, before delivery
        const bool deferAtmosphere = plan.buildTrees && plan.deliver && plan.consumer != nullptr && plan.consumer->wantsOutput();
        auto runAtmosphereShader = [&]() {
            if (atmosphere != NULL) {

                // Do not execute atmosphere for non-camera rays
                if (g.pathDepth == 0) {
                    // An atmosphere starts with L, Cl and Ol at 0, whatever the surface's last light loop left in the buffers (spec 059, FR-010).
                    // lightsExecuted is not reset: a cache hit restores each light's saved values on copy-in.
                    zeroLightGlobals(varying, numVertices);
                    libshader::groupExecute(*this, atmosphere, locals[ACCESSOR_ATMOSPHERE]);
                }
            }
        };
        if (deferAtmosphere) {
            openrender::shading::deliverClosures(*this, plan, g, threadMemory);
            // a batch the consumer keeps for lighting later runs no atmosphere here: the hider runs it on the lit result (the captured Ci of 0 would be fogged for nothing)
            if (!plan.consumer->defersAtmosphere(g))
                runAtmosphereShader();
        }
        else
            runAtmosphereShader();
    }

    // A camera hit (a grid, points or a raytrace camera ray) with camerahitmode "primitive": the shaders ran, the opacity
    // is the attribute's (PRMan)
    if (g.rayType == RayType::Camera && g.hitMode == HitMode::Primitive) {
        // Yes, take the attribute opacity
        float *opacity = varying[VARIABLE_OI];
        const float *so = currentAttributes->surfaceOpacity;
        int i;

        for (i = numVertices; i > 0; i--, opacity += 3)
            movvv(opacity, so);
    }

    // Spec 035: hand the batch's closure trees to the consumer, before the batch's arena is released (a no-op without a plan that delivers)
    // (a plan whose consumer writes outputs delivered above, before the atmosphere: spec 042)
    if (plan.buildTrees && !(plan.deliver && plan.consumer != nullptr && plan.consumer->wantsOutput() && displaceOnly == FALSE))
        openrender::shading::deliverClosures(*this, plan, g, threadMemory);

    // Restore the thread memory
    memEnd(threadMemory);

    // Unwind the stack of shader states
    memEnd(shaderStateMemory);

    // Restore the shaded object
    currentShadingState->currentSurface = savedSurface;
    currentShadingState->currentObject = savedObject;
    currentShadingState->currentAttributes = savedAttributes;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	runShaderNetwork
// Description			:	Run the nodes of a shader group (spec 034, contracts/shader-group.md "Run", R2, R3)
// Return Value			:	The node locals of every layer
// Comments				:	Every node runs over every vertex of the batch, the derivative vertices of a ray hit included (the state's numVertices), behind the lighting
//							gate and over a composite copy of the standard globals: a global a node writes lands in a scratch copy, so neither the batch, nor another
//							node, nor the terminal sees it, and only the node's own output parameters are its result. The copy of each connection out of a node
//							runs right after the node, so it overwrites what the primitive-variable dispatch put in a connected parameter of the terminal.
//							The backends set currentShaderInstance and currentLocals and restore neither, so both are saved here and restored on every exit (on
//							the Bxdf path no terminal runs after the nodes to set them again: L7). The defaults of a node that read a moving coordinate system
//							are refreshed with the state's own shutter fractions (GitHub #285, F7): the node locals exist only here, after shade()'s refresh.
float ***CShadingContext::runShaderNetwork(const openrender::shading::CShaderNetwork &network, float **terminalLocals) {
    using namespace openrender::shading;
    CShadingState *const ss = currentShadingState;
    CShaderInstance *const savedInstance = ss->currentShaderInstance;
    float **const savedLocals = ss->currentLocals;
    float **const savedVarying = ss->varying;
    const int numRealVertices = ss->numRealVertices;
    const int numVertices = ss->numVertices;
    const int numLayers = (int)network.layers.size();

    // The locals of every node, with the defaults, for the real vertices (prepare() sizes them for three times as many: the derivative vertices)
    float ***const nodeLocals = (float ***)ralloc(sizeof(float **) * (numLayers > 0 ? numLayers : 1), shaderStateMemory);
    for (int i = 0; i < numLayers; ++i)
        nodeLocals[i] = network.layers[i]->prepare(shaderStateMemory, savedVarying, numRealVertices);
    for (int i = 0; i < numLayers; ++i)
        network.layers[i]->refreshMovingDefaults(nodeLocals[i], numVertices, ss->shutterFraction);

    // The composite table: the batch's own buffers, except the standard globals, which are scratch copies refilled before each node
    const std::vector<SStandardGlobal> &globals = standardGlobals(*ss->services);
    float **const composite = (float **)ralloc(sizeof(float *) * ss->numVaryings, shaderStateMemory);
    memcpy(composite, savedVarying, sizeof(float *) * ss->numVaryings);
    // A scratch buffer is sized for numVertices points whatever the declared container: the compiler lets a shader read a uniform global (`ncomps`, `dtime`)
    // as a varying one, and a JIT module then reads one value per point from the buffer; the points past the declared data read zero, not the neighbour of a
    // four-byte allocation
    std::vector<float *> scratch(globals.size(), nullptr);
    std::vector<size_t> bytes(globals.size(), 0);      // what is copied from the batch
    std::vector<size_t> allocated(globals.size(), 0);  // what the scratch holds
    for (size_t g = 0; g < globals.size(); ++g) {
        bytes[g] = sizeof(float) * (size_t)(globals[g].uniform ? globals[g].numFloats : globals[g].numFloats * numVertices);
        allocated[g] = sizeof(float) * (size_t)globals[g].numFloats * (size_t)(numVertices > 0 ? numVertices : 1);
        scratch[g] = (float *)ralloc((int)allocated[g], shaderStateMemory);
        composite[globals[g].variable] = scratch[g];
    }

    NetworkRunObserver observer = networkRunObserver();
    for (int i = 0; i < numLayers; ++i) {
        for (size_t g = 0; g < globals.size(); ++g) {
            memcpy(scratch[g], savedVarying[globals[g].variable], bytes[g]);
            if (allocated[g] > bytes[g])
                memset((char *)scratch[g] + bytes[g], 0, allocated[g] - bytes[g]);
        }

        ss->varying = composite;
        {
            LightingGate gate(ss, true);
            network.layers[i]->execute(this, nodeLocals[i]);
        }
        ss->varying = savedVarying;

        if (observer != nullptr)
            observer(network.layers[i], numVertices);

        // The connections out of this node: per the container rule, numVertices being the state's current count
        for (const SConnection &c : network.connections) {
            if (c.sourceLayer != i)
                continue;
            const float *const source = nodeLocals[i][c.sourceEntry];
            float *const dest = (c.destLayer == kTerminal) ? terminalLocals[c.destEntry] : nodeLocals[c.destLayer][c.destEntry];
            if (c.destUniform) {
                memcpy(dest, source, sizeof(float) * (size_t)c.numFloats); // uniform to uniform
            }
            else if (c.sourceUniform) {
                for (int v = 0; v < numVertices; ++v) // uniform to varying: broadcast
                    memcpy(dest + (size_t)v * c.numFloats, source, sizeof(float) * (size_t)c.numFloats);
            }
            else
                memcpy(dest, source, sizeof(float) * (size_t)c.numFloats * (size_t)numVertices); // varying to varying
        }
    }

    ss->currentShaderInstance = savedInstance;
    ss->currentLocals = savedLocals;
    return nodeLocals;
}


///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	newState
// Description			:	Allocate a new shading state
// Return Value			:	-
// Comments				:
CShadingState *CShadingContext::newState() {

    if (freeStates == NULL) {
        // A state needs services with at least the built-in globals and a positive
        // grid size: the interpreter and the JIT index varying[VARIABLE_*] with no
        // bounds check (GitHub #59)
        CRendererServices *svc = defaultServices();
        if (svc == NULL) {
            static std::atomic<bool> s_warnedNoServices{false};
            if (!s_warnedNoServices.exchange(true))
                warning(CODE_NOTSTARTED, "renderer services are not installed: no shading state can be created\n");
            return NULL;
        }

        const int numGlobalVariables = svc->numGlobalVariables();
        const int mgs = svc->maxGridSize();
        if (numGlobalVariables <= (int)VARIABLE_CONSTANTWIDTH || mgs <= 0) {
            error(CODE_CONSISTENCY, "renderer services report %d global variables (at least %d needed) and a grid size of %d: no shading state can be created\n",
                  numGlobalVariables, (int)VARIABLE_CONSTANTWIDTH + 1, mgs);
            return NULL;
        }

        CShadingState *newState = new CShadingState;
        int j;
        float *E;
        int bytes = 0;

        newState->varying = new float *[numGlobalVariables];
        bytes += numGlobalVariables * sizeof(float *);
        newState->isString = new unsigned char[numGlobalVariables];
        newState->numVaryings = numGlobalVariables;
        newState->tags = new int[mgs * 3];
        bytes += mgs * 3 * sizeof(int);
        newState->lightingTags = new int[mgs * 3];
        bytes += mgs * 3 * sizeof(int);
        newState->Ns = new float[mgs * 9];
        bytes += mgs * 9 * sizeof(float);
        newState->lightSideNStore = new float[mgs * 9]; // numVertices can be 3 * mgs (the derivative-offset tail), like Ns
        bytes += mgs * 9 * sizeof(float);
        newState->lightSideN = nullptr;
        newState->traceSuppressed = nullptr;
        newState->numTraceSuppressed = 0;
        newState->maskSensitive = FALSE;
        newState->shutterFractionStore = new float[mgs * 3]; // like Ns: numVertices can be 3 * mgs
        bytes += mgs * 3 * sizeof(float);
        newState->shutterFraction = nullptr;
        newState->volumeSegment = FALSE;
        newState->alights = NULL;
        newState->freeLights = NULL;
        newState->lightsExecuted = FALSE;
        newState->ambientLightsExecuted = FALSE;
        newState->postShader = NULL;
        newState->currentSurface = NULL;
        newState->currentObject = openrender::shading::ObjectHandle{};
        newState->currentAttributes = NULL;
        newState->stats = &stats;
        newState->services = svc;
        newState->diffuseReady = FALSE;
        newState->lightingSuppressed = 0;
        newState->solarCone = false;
        newState->pointKeys = new openrender::sampling::SampleKey[mgs * 3]();
        bytes += mgs * 3 * sizeof(openrender::sampling::SampleKey);
        newState->batchKey = 0;
        newState->pointKeysFromRays = FALSE;
        newState->callSiteOccurrence = nullptr;
        newState->currentShaderKey = 0;

        for (j = 0; j < numGlobalVariables; j++) {
            const CVariable *var = svc->globalVariable(j);

            assert(var != NULL);

            const int count = ((var->container == CONTAINER_UNIFORM) || (var->container == CONTAINER_CONSTANT)) ? var->numFloats : var->numFloats * mgs * 3;

            if (var->type == TYPE_STRING) {
                newState->varying[j] = (float *)new char *[count];
                newState->isString[j] = TRUE;
                bytes += count * sizeof(char *);
            }
            else {
                newState->varying[j] = new float[count];
                newState->isString[j] = FALSE;
                bytes += count * sizeof(float);
            }
        }

        // E is always (0,0,0)
        E = newState->varying[VARIABLE_E];
        for (j = mgs * 3; j > 0; j--, E += 3)
            initv(E, 0, 0, 0);

        newState->allocatedBytes = bytes;
        vertexMemory += bytes;
        if (vertexMemory > peakVertexMemory)
            peakVertexMemory = vertexMemory;

        newState->next = NULL;
        return newState;
    }
    else {
        CShadingState *newState = freeStates;
        freeStates = newState->next;
        newState->shutterFraction = nullptr;

        return newState;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	newState
// Description			:	Allocate a new shading state
// Return Value			:	-
// Comments				:
void CShadingContext::deleteState(CShadingState *cState) {
    cState->next = freeStates;
    freeStates = cState;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	freeState
// Description			:	Ditch a shading state
// Return Value			:	-
// Comments				:
void CShadingContext::freeState(CShadingState *cState) {
    // Freed by the shape recorded at newState(), never by the services' current
    // table: a global declared while the state is live (makeGlobalVariable())
    // grows that table before the state is rebuilt (GitHub #59)
    for (int j = 0; j < cState->numVaryings; j++) {
        if (cState->isString[j])
            delete[] (char **)cState->varying[j];
        else
            delete[] cState->varying[j];
    }

    delete[] cState->varying;
    delete[] cState->isString;
    delete[] cState->tags;
    delete[] cState->lightingTags;
    delete[] cState->Ns;
    delete[] cState->lightSideNStore;
    delete[] cState->shutterFractionStore;
    delete[] cState->pointKeys;
    delete cState->callSiteOccurrence;
    vertexMemory -= cState->allocatedBytes;

    delete cState;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	variableUpdate
// Description			:	This function is called to signal that there has been
//							a modification on the set of active variables
// Return Value			:	-
// Comments				:
void CShadingContext::updateState() {
    CShadingState *cState;

    // Ditch the shading states that have been allocated
    while ((cState = freeStates) != NULL) {
        freeStates = cState->next;
        freeState(cState);
    }

    // Recreate
    if (currentShadingState != NULL)
        freeState(currentShadingState);

    // NULL when no usable services are installed (newState() has reported why)
    currentShadingState = newState();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	saveState
// Description			:	Save the shading state so a nested tesselation
//							doesn't trash our variables
// Return Value			:	an opaque shading state reference
// Comments				:
void *CShadingContext::saveState() {
    CShadingState *savedState = currentShadingState;
    if (freeStates == NULL)
        freeStates = newState();
    assert(freeStates != NULL); // Only reached while rendering, with the renderer's services

    currentShadingState = freeStates;
    freeStates = currentShadingState->next;

    return (void *)savedState;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	restoreState
// Description			:	Restore the shading state from a previous save
// Return Value			:	-
// Comments				:
void CShadingContext::restoreState(void *state) {
    CShadingState *savedState = (CShadingState *)state;

    currentShadingState->next = freeStates;
    freeStates = currentShadingState;

    currentShadingState = savedState;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	queryMessage
// Description			:	surface(), displacement(), atmosphere(), incident(), opposite() and lightsource(): ask the services (spec 026, FR-006, FR-026, FR-027)
// Return Value			:	TRUE when the parameter was found
// Comments				:	One request per call. Found: the services wrote the default into dest, or returned the producer's
//							variable (and the light's saved-state index) that the caller reads the current value from.
//							NotFound (including a null object, F2) and Unavailable leave dest untouched. TypeMismatch (decided
//							before anything is written) is refused the same way, with one warning per builtin kind per process.
//							A missing or unavailable service warns once per kind.
// The QueryType to ask the services with for a destination of `destBytes` (GitHub #505). A numeric destination of more than one item of
// its kind (a float[3], a color[2], a matrix[2]) is asked as Float, so that the services' class bounds for one triple or matrix do not
// refuse it before destBytes, the exact size, decides: a stored value copies when it is of the same class and the same total count, tags
// ignored (a float[3] into a color, a color[2] into a float[6]). A string stays a string: its count is the destination's too.
static openrender::shading::QueryType queryTypeForDestination(openrender::shading::QueryType expected, size_t destBytes) {
    using openrender::shading::QueryType;
    switch (expected) {
        case QueryType::Float:
            return QueryType::Float;
        case QueryType::Triple:
            return destBytes > 3 * sizeof(float) ? QueryType::Float : expected;
        case QueryType::Matrix:
            return destBytes > 16 * sizeof(float) ? QueryType::Float : expected;
        default:
            return expected;
    }
}

int CShadingContext::queryMessage(openrender::shading::MessageSource source, const char *builtin, openrender::shading::ShaderHandle light, bool wantVariable, void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes) {
    using namespace openrender::shading;

    // Kinds: the five object sources in the enumeration's order, then lightsource()
    static std::atomic<bool> s_warnedUnavailable[6] = {false, false, false, false, false, false};
    static std::atomic<bool> s_warnedMismatch[6] = {false, false, false, false, false, false};
    const int kind = (int)source;

    CRendererServices *svc = currentShadingState->services;
    MessageAnswer answer;
    if (svc != nullptr)
        // The destination's size goes to the services for the five object sources, so that a stored value larger than it is refused
        // (RISpec 3.2 section 15.8; GitHub #121). A scalar lightsource() states none: it applies the same-type rule, which bounds it
        // (GitHub #115); an array destination states its size, as the others do (GitHub #505).
        answer = svc->getMessage(MessageRequest{source, objectHandle(), light, name,
                                                queryTypeForDestination(expected, destBytes), dest, wantVariable, destBytes});

    switch (answer.status) {
        case EQueryStatus::Found:
            if (wantVariable && var != nullptr)
                *var = answer.variable;
            if (wantVariable && globalIndex != nullptr)
                *globalIndex = answer.globalIndex;
            return TRUE;

        case EQueryStatus::TypeMismatch:
            if (!s_warnedMismatch[kind].exchange(true)) {
                static const char *const typeNames[4] = {"a float", "a vector", "a matrix", "a string"};
                warning(CODE_BADTOKEN, "%s(\"%s\"): the parameter's stored value cannot be copied into %s destination; the query is refused and the destination is left untouched\n",
                        builtin, name, typeNames[(int)expected]);
            }
            return FALSE;

        case EQueryStatus::Unavailable:
        default:
            if (svc == nullptr || answer.status == EQueryStatus::Unavailable) {
                if (!s_warnedUnavailable[kind].exchange(true))
                    warning(CODE_NOTSTARTED, "renderer services do not provide %s(): the lookup of \"%s\" returns not found\n", builtin, name);
            }
            return FALSE;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	surfaceParameter and its siblings
// Description			:	The message-passing builtins of the object's bound shaders
// Return Value			:	TRUE when the parameter was found
// Comments				:	incident() reads the volume the incoming ray is in and opposite() the other one (spec 056). surface(), displacement() and
//							atmosphere() may return the producer's variable; incident() and opposite() skip mutable parameters.
int CShadingContext::surfaceParameter(void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes) {
    return queryMessage(openrender::shading::MessageSource::Surface, "surface", openrender::shading::ShaderHandle{}, true, dest, name, var, globalIndex, expected, destBytes);
}

int CShadingContext::displacementParameter(void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes) {
    return queryMessage(openrender::shading::MessageSource::Displacement, "displacement", openrender::shading::ShaderHandle{}, true, dest, name, var, globalIndex, expected, destBytes);
}

int CShadingContext::atmosphereParameter(void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes) {
    return queryMessage(openrender::shading::MessageSource::Atmosphere, "atmosphere", openrender::shading::ShaderHandle{}, true, dest, name, var, globalIndex, expected, destBytes);
}

// incident() and opposite() choose their source once per call from vertex 0 (spec 056, FR-013): x = dot(I, N) < 0 means the ray
// arrives from the exterior side, so incident() reads the Exterior volume and opposite() the Interior one; otherwise (a tie included)
// the swap. The same approximation shade() makes for the side of a hit; no state or no vertex answers not found, as before.
static bool rayArrivesFromExterior(const CShadingState *ss) {
    return ss != nullptr && ss->numVertices > 0 && dotvv(ss->varying[VARIABLE_I], ss->varying[VARIABLE_N]) < 0;
}

int CShadingContext::incidentParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes) {
    using openrender::shading::MessageSource;
    const MessageSource source = rayArrivesFromExterior(currentShadingState) ? MessageSource::Exterior : MessageSource::Interior;
    return queryMessage(source, "incident", openrender::shading::ShaderHandle{}, false, dest, name, nullptr, nullptr, expected, destBytes);
}

int CShadingContext::oppositeParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes) {
    using openrender::shading::MessageSource;
    const MessageSource source = rayArrivesFromExterior(currentShadingState) ? MessageSource::Interior : MessageSource::Exterior;
    return queryMessage(source, "opposite", openrender::shading::ShaderHandle{}, false, dest, name, nullptr, nullptr, expected, destBytes);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	lightParameter
// Description			:	lightsource() inside an illuminance loop (interpreter): a parameter of the light being iterated
// Return Value			:	TRUE when the parameter was found; FALSE with no light being iterated (F3, FR-028)
// Comments				:	The source is Light and wantVariable is true: the caller reads the light's saved state through
//							var and globalIndex. `expected` is the type of the call's destination: a parameter of another type is
//							refused (TypeMismatch, RISpec 3.2 section 15.8), like for the other sources (GitHub #115).
int CShadingContext::lightParameter(void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes) {
    if (currentShadingState->currentLight == NULL)
        return FALSE;
    return queryMessage(openrender::shading::MessageSource::Light, "lightsource", shaderHandle(currentShadingState->currentLight->instance), true, dest, name, var, globalIndex, expected, destBytes);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	queryServiceAttribute
// Description			:	attribute(), option() and rendererinfo(): ask the services (spec 026, FR-005, FR-026, FR-027)
// Return Value			:	TRUE when the destination was written
// Comments				:	One request per call. The name tables are the renderer's. Found copies `count` floats (or
//							char * slots) in the stored layout; NotFound and Unavailable leave the destination untouched;
//							TypeMismatch (the stored value cannot be copied safely into the expected type) is refused the same
//							way, with one warning per builtin kind per process. A missing or unavailable service warns once.
int CShadingContext::queryServiceAttribute(openrender::shading::AttributeScope scope, void *dest, const char *name, openrender::shading::QueryType expected, size_t destBytes) {
    using namespace openrender::shading;

    static const char *const kindNames[3] = {"attribute", "option", "rendererinfo"};
    static std::atomic<bool> s_warnedUnavailable[3] = {false, false, false};
    static std::atomic<bool> s_warnedMismatch[3] = {false, false, false};
    const int kind = (int)scope;

    CRendererServices *svc = currentShadingState->services;
    AttributeValue answer;
    if (svc != nullptr)
        svc->getAttribute(AttributeRequest{scope, objectHandle(), name, queryTypeForDestination(expected, destBytes)}, answer);

    switch (answer.status) {
        case EQueryStatus::Found:
        {
            // A stored value that is not the destination's size, larger (GitHub #121) or smaller (GitHub #504), is refused like a type
            // mismatch, before anything is written (RISpec 3.2 section 15.8: the destination is unchanged and the builtin returns 0).
            // destBytes 0 is unbounded.
            if (destBytes != 0 && (size_t)answer.count * (answer.type == TYPE_STRING ? sizeof(char *) : sizeof(float)) != destBytes) {
                if (!s_warnedMismatch[kind].exchange(true)) {
                    static const char *const typeNames[4] = {"a float", "a vector", "a matrix", "a string"};
                    warning(CODE_BADTOKEN, "%s(\"%s\"): the stored value (%s of %d) does not have the size of the destination (%d bytes, %s); the query is refused and the destination is left untouched\n",
                            kindNames[kind], name, answer.type == TYPE_STRING ? "a string" : "floats", answer.count, (int)destBytes, typeNames[(int)expected]);
                }
                return FALSE;
            }
            if (answer.type == TYPE_STRING) {
                char **d = (char **)dest;
                char *const *s = (char *const *)answer.data;
                for (int i = 0; i < answer.count; i++)
                    d[i] = s[i];
            }
            else {
                memcpy(dest, answer.data, sizeof(float) * answer.count);
            }
            return TRUE;
        }

        case EQueryStatus::TypeMismatch:
        {
            if (!s_warnedMismatch[kind].exchange(true)) {
                static const char *const typeNames[4] = {"a float", "a vector", "a matrix", "a string"};
                warning(CODE_BADTOKEN, "%s(\"%s\"): the stored value (%s of %d) cannot be copied into %s destination; the query is refused and the destination is left untouched\n",
                        kindNames[kind], name, answer.type == TYPE_STRING ? "a string" : "floats", answer.count, typeNames[(int)expected]);
            }
            return FALSE;
        }

        case EQueryStatus::Unavailable:
        default:
            if (svc == nullptr || answer.status == EQueryStatus::Unavailable) {
                if (!s_warnedUnavailable[kind].exchange(true))
                    warning(CODE_NOTSTARTED, "renderer services do not provide %s(): the lookup of \"%s\" returns not found\n", kindNames[kind], name);
            }
            return FALSE;
    }
}

int CShadingContext::options(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes) {
    return queryServiceAttribute(openrender::shading::AttributeScope::Option, dest, name, expected, destBytes);
}

int CShadingContext::attributes(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes) {
    return queryServiceAttribute(openrender::shading::AttributeScope::Attribute, dest, name, expected, destBytes);
}

int CShadingContext::rendererInfo(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes) {
    return queryServiceAttribute(openrender::shading::AttributeScope::RendererInfo, dest, name, expected, destBytes);
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::iterateLights — converged light-iteration entry point.
// Reached by the JIT batch call*/prepare*/setupIlluminance/jitIlluminanceBegin
// call sites below, and by the interpreter's runLights/runCategoryLights
// macro wrappers in execute.cpp (see specs/012-jit-parity-followups
// contracts/light-iteration.md). Semantics are the interpreter macro's,
// verbatim — not the pre-convergence method's (which used a looser
// cache-validity predicate and excluded NULL-category lights under
// invertCatMatch; see the contract's divergence table).
///////////////////////////////////////////////////////////////////////

namespace {

// The counts of a batch whose tags are all there is to go by: a point is active exactly when its tag is 0 (the JIT
// keeps its counters in a stack slot of its own and the helpers it calls are handed only the tags).
void countsFromTags(const int *tags, int n, int &active, int &passive) {
    active = 0;
    for (int i = 0; i < n; ++i)
        active += (tags[i] == 0);
    passive = n - active;
}

// True when a jit*Begin/End hook branch is inside an if/else that left no point active (GitHub #71). A light's
// entry count is the shading state's numActive for the whole run, so zero with a nonzero entry count means an
// enclosing if/else drove it there; a light entered with nothing active is not skipped (see jitIlluminateBegin).
inline bool hookSkippedByIf(const CShadingState *ss, int numActive) {
    return numActive == 0 && ss->numActive != 0;
}

} // namespace

// L, Cl and Ol of the shading state before a light runs, CShadingContext::clearLightGlobals() (GitHub #236, spec 059). A light's L is defined only inside illuminate/solar and its Cl
// defaults to black (RISpec 3.2, section 12.2 and table 12.2), but the buffers hold whatever the last light or point left in them: a
// light that reads L before its illuminate block (shadow("raytrace") does) or never sets Cl would see that. The light writes both
// before anything of its own reads them, so a run that does is unchanged.
void CShadingContext::clearLightGlobals(float *const *varying, int numVertices) {
    memset(varying[VARIABLE_L], 0, sizeof(float) * 3 * numVertices);
    memset(varying[VARIABLE_CL], 0, sizeof(float) * 3 * numVertices);
    // Ol is (1, 1, 1) before a light runs (spec 059, FR-007): a light that never writes it leaves it opaque (RISpec 3.2, section 12.2)
    float *Ol = varying[VARIABLE_OL];
    for (int i = 0; i < 3 * numVertices; ++i)
        Ol[i] = 1.0f;
}

void CShadingContext::iterateLights(const float *lP, const float *lN, const float *lT, int numVertices, int *tags, int &numActive, int &numPassive, int inShadow, float **varying, CShaderInstance *cInstance) {
    iterateLights(lP, lN, lT, numVertices, tags, numActive, numPassive, 0, inShadow, varying, cInstance);
}

// The prologue of a light run: the state's lighting fields for it (spec 041: the statements of iterateLights, moved unchanged and in the same order). The published counts are the
// scope's (constructed before this call). `sideN` is iterateLights' `inShadow == FALSE`.
void CShadingContext::beginLightRun(LightRunScope &scope, const float *lP, const float *lN, const float *lT, int numVertices, const int *tags, int saveCat, float **varying, bool sideN, bool forService,
                                    const float *runFraction) {
    CShadingState *ss = scope.ss;
    if (forService) {
        // the service's call is outside any shading statement: what it overwrites comes back byte for byte (restoreLightRun), and its run starts with no cached entry to recycle
        scope.forService = true;
        scope.save = std::make_unique<LightRunScope::ServiceSave>();
        LightRunScope::ServiceSave &sv = *scope.save;
        sv.costheta = ss->costheta;
        sv.lightsExecuted = ss->lightsExecuted;
        sv.lightCategory = ss->lightCategory;
        sv.lights = ss->lights;
        sv.freeLights = ss->freeLights;
        sv.lightSideN = ss->lightSideN;
        sv.currentShaderInstance = ss->currentShaderInstance;
        sv.currentLightInstance = ss->currentLightInstance;
        sv.lightLocals = ss->locals[ACCESSOR_LIGHTSOURCE];
        sv.shutterFraction = ss->shutterFraction;
        sv.tags = ss->tags;
        const size_t n3 = 3 * (size_t)numVertices, n1 = (size_t)numVertices;
        sv.Ps.assign(varying[VARIABLE_PS], varying[VARIABLE_PS] + n3);
        sv.Ns.assign(ss->Ns, ss->Ns + n3);
        sv.L.assign(varying[VARIABLE_L], varying[VARIABLE_L] + n3);
        sv.Cl.assign(varying[VARIABLE_CL], varying[VARIABLE_CL] + n3);
        sv.Ol.assign(varying[VARIABLE_OL], varying[VARIABLE_OL] + n3);
        sv.lightingTags.assign(ss->lightingTags, ss->lightingTags + n1);
        sv.zeroTags.assign(n1, 0);
        ss->tags = sv.zeroTags.data(); // a light runs with the state's tags (the interpreter's tagStart)
        if (runFraction != nullptr)
            ss->shutterFraction = runFraction; // the batch's own fractions for the run
    }
    ss->lightsExecuted = TRUE;
    ss->costheta = lT;
    ss->lightCategory = saveCat;
    memcpy(varying[VARIABLE_PS], lP, numVertices * 3 * sizeof(float));
    memcpy(ss->Ns, lN, numVertices * 3 * sizeof(float));
    memcpy(ss->lightingTags, tags, numVertices * sizeof(int));

    if (forService) {
        // `saveLighting` recycles the nodes of freeLights and overwrites their contents: the caller's cached entries must stay whole
        ss->freeLights = nullptr;
        ss->lights = nullptr;
    }
    else {
        ss->freeLights = ss->lights;
        ss->lights = NULL;
    }

    if (sideN) {
        // The side normal of a shadow() called from a light (spec 056, research R7): a snapshot of the surface's N taken before
        // any light runs, because a light may overwrite the global N (an area light writes its own normal into it)
        if (ss->lightSideNStore != nullptr) {
            memcpy(ss->lightSideNStore, varying[VARIABLE_N], numVertices * 3 * sizeof(float));
            ss->lightSideN = ss->lightSideNStore;
        }
        scope.sideNSet = true;
    }
}

// One classic light's run (the else branch of iterateLights' loop, moved unchanged)
void CShadingContext::runClassicLight(CShaderInstance *light, int numVertices, float **varying) {
    CShadingState *ss = currentShadingState;
    clearLightGlobals(varying, numVertices);
    memBegin(shaderStateMemory);
    ss->currentLightInstance = light;
    ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, varying, numVertices);
    light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], numVertices, ss->shutterFraction); // GitHub #285
    light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);
    memEnd(shaderStateMemory);
}

void CShadingContext::endLightRun(LightRunScope &scope, CShaderInstance *cInstance) {
    CShadingState *ss = scope.ss;
    if (scope.sideNSet)
        ss->lightSideN = nullptr;
    ss->currentShaderInstance = cInstance;
}

void CShadingContext::restoreLightRun(LightRunScope &scope, int numVertices, float **varying) {
    CShadingState *ss = scope.ss;
    if (!scope.forService || !scope.save)
        return;
    const LightRunScope::ServiceSave &sv = *scope.save;
    const size_t n3 = 3 * (size_t)numVertices;
    ss->tags = sv.tags;
    ss->lightsExecuted = sv.lightsExecuted;
    ss->costheta = sv.costheta;
    ss->lightCategory = sv.lightCategory;
    ss->lights = sv.lights;
    ss->freeLights = sv.freeLights;
    ss->lightSideN = sv.lightSideN;
    ss->currentShaderInstance = sv.currentShaderInstance;
    ss->currentLightInstance = sv.currentLightInstance;
    ss->locals[ACCESSOR_LIGHTSOURCE] = sv.lightLocals;
    ss->shutterFraction = sv.shutterFraction;
    memcpy(varying[VARIABLE_PS], sv.Ps.data(), n3 * sizeof(float));
    memcpy(ss->Ns, sv.Ns.data(), n3 * sizeof(float));
    memcpy(varying[VARIABLE_L], sv.L.data(), n3 * sizeof(float));
    memcpy(varying[VARIABLE_CL], sv.Cl.data(), n3 * sizeof(float));
    memcpy(varying[VARIABLE_OL], sv.Ol.data(), n3 * sizeof(float));
    memcpy(ss->lightingTags, sv.lightingTags.data(), (size_t)numVertices * sizeof(int));
}

void CShadingContext::ClassicLightRun::release() {
    if (owner != nullptr) {
        memRestore(mark, owner->threadMemory);
        owner = nullptr;
    }
    entries.clear();
    available = false;
}

// The classic adapter's run (spec 041, contracts/classic-adapter.md "serviceRunClassicLight"). The five steps are the contract's: (1) no state, or a batch that is not the state's, is
// not available; (2) beginLightRun with forService (both `lights` and `freeLights` nulled, a zeroed tag buffer, published counts (n, 0)); (3) runClassicLight, which refreshes the moving
// defaults itself (FR-014); (4) the entries pushed since step 2, reversed into execution order; (5) restoreLightRun: the state is the state before. The lighting gate is not consulted
// (FR-017): an integrator's call is outside the surface step. The entries are allocated from the thread arena by saveLighting: a mark taken before the run is given back when the
// ClassicLightRun dies, so a service that runs a light thousands of times in one shading call keeps the arena where it was.
CShadingContext::ClassicLightRun CShadingContext::serviceRunClassicLight(CShaderInstance *light, const OrLightRefBatch &ref) {
    ClassicLightRun out;
    CShadingState *ss = currentShadingState;
    if (ss == nullptr || ss->currentAttributes == nullptr || light == nullptr || ref.n != ss->numVertices || ref.n <= 0 || ref.P == nullptr)
        return out;
    const int n = ref.n;
    out.available = true;
    out.owner = this;
    memSave(out.mark, threadMemory);

    // a NULL Ns, cosAngle or time is a buffer of zeros (the hemisphere about Ns for the cone; shutter open): the fingerprint of a batch hashes the same values (light-service.md)
    const std::vector<float> zeros(3 * (size_t)n, 0.0f);
    const float *Ns = ref.Ns != nullptr ? ref.Ns : zeros.data();
    const float *cosAngle = ref.cosAngle != nullptr ? ref.cosAngle : zeros.data();
    const float *time = ref.time != nullptr ? ref.time : zeros.data();
    const std::vector<int> zeroTags((size_t)n, 0);
    float **varying = ss->varying;
    {
        LightRunScope scope(ss, n, 0); // every point active, as illuminance outside any conditional
        beginLightRun(scope, ref.P, Ns, cosAngle, n, zeroTags.data(), 0, varying, true, true, time);
        runClassicLight(light, n, varying);
        std::vector<const CShadedLight *> newestFirst;
        for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next)
            newestFirst.push_back(e);
        out.entries.assign(newestFirst.rbegin(), newestFirst.rend());
        endLightRun(scope, scope.save->currentShaderInstance);
        restoreLightRun(scope, n, varying);
    } // the published counts go back here
    return out;
}

// The bound classic light's direct sample (spec 041, contracts/classic-adapter.md "serviceSampleBoundLight"): what ONE iteration of iterateBoundAreaLight's loop does, with the caller's
// draws. The emitter points are drawn through the context's IAreaLightSampler at the batch's shutter fractions; the light shader runs once, 0-D, over a composite table of the receiver's
// globals with the nine light-surface globals replaced; the moving defaults are refreshed at the batch's fractions (FR-019; iterateBoundAreaLight refreshes them the same way since #294, and is
// not touched here). It applies no V / (n pdfA) and traces nothing: the Cl it returns is the shader's own, the SUM over the entries the light pushed that keep the point (a light with several
// illuminate constructs gives all of them, as iterateBoundAreaLight does), whose emitter cosine and 1 / r^2 are inside it (FR-020). The state is the state
// before (restoreLightRun), and what the run took from the thread arena is given back.
CShadingContext::BoundLightSample CShadingContext::serviceSampleBoundLight(CShaderInstance *light, const openrender::shading::AreaLightInfo &info, const OrLightRefBatch &ref, const float *u1,
                                                                           const float *u2, const OrLightPoint *given, const uint8_t *hit) {
    BoundLightSample out;
    CShadingState *ss = currentShadingState;
    if (ss == nullptr || ss->currentAttributes == nullptr || light == nullptr || areaLightSamplerObject == nullptr || ref.n != ss->numVertices || ref.n <= 0 || ref.P == nullptr)
        return out;
    const int n = ref.n;
    const size_t n1 = (size_t)n, n3 = 3 * n1;
    out.available = true;
    out.n = n;
    out.Cl.assign(n3, 0.0f);
    out.Ol.assign(n3, 1.0f);
    out.pdfA.assign(n1, 0.0f);
    out.tags.assign(n1, 1);
    out.P.assign(n3, 0.0f);
    out.N.assign(n3, 0.0f);
    out.Ng.assign(n3, 0.0f);
    out.dPdu.assign(n3, 0.0f);
    out.dPdv.assign(n3, 0.0f);
    out.uvst.assign(4 * n1, 0.0f);

    const std::vector<float> zeros(n3, 0.0f);
    const float *Ns = ref.Ns != nullptr ? ref.Ns : zeros.data();
    const float *cosAngle = ref.cosAngle != nullptr ? ref.cosAngle : zeros.data();
    const float *time = ref.time != nullptr ? ref.time : zeros.data();
    const std::vector<int> zeroTags(n1, 0);
    float **varying = ss->varying;

    memBegin(threadMemory); // what the run saves (the entries) goes back with this scope
    {
        LightRunScope scope(ss, n, 0);
        beginLightRun(scope, ref.P, Ns, cosAngle, n, zeroTags.data(), 0, varying, true, true, time);

        // One buffer per light-surface global (the nine that are replaced), the densities, and the composite table
        float *lightBuffer[VARIABLE_CONSTANTWIDTH + 1] = {nullptr};
        const unsigned int replaced[] = {VARIABLE_P, VARIABLE_N, VARIABLE_NG, VARIABLE_DPDU, VARIABLE_DPDV, VARIABLE_U, VARIABLE_V, VARIABLE_S, VARIABLE_T};
        memBegin(shaderStateMemory);
        for (unsigned int var : replaced) {
            const bool isVector = (var == VARIABLE_P || var == VARIABLE_N || var == VARIABLE_NG || var == VARIABLE_DPDU || var == VARIABLE_DPDV);
            lightBuffer[var] = (float *)ralloc(sizeof(float) * (isVector ? 3 : 1) * n, shaderStateMemory);
        }
        float *pdfA = (float *)ralloc(sizeof(float) * n, shaderStateMemory);
        float **composite = (float **)ralloc(sizeof(float *) * ss->numVaryings, shaderStateMemory);
        memcpy(composite, varying, sizeof(float *) * ss->numVaryings);
        for (unsigned int var : replaced)
            composite[var] = lightBuffer[var];

        if (given == nullptr)
            areaLightSamplerObject->sampleEmitters(*this, light, n, u1, u2, time, lightBuffer, pdfA);
        else {
            // the caller's points (evalDirect): the density is the sampler's own, 1 / totalArea, where the ray hit an emitter
            const float density = info.totalArea > 0.0 ? (float)(1.0 / info.totalArea) : 0.0f;
            for (int i = 0; i < n; ++i) {
                const bool found = hit != nullptr && hit[i] != 0;
                pdfA[i] = found ? density : 0.0f;
                for (int k = 0; k < 3; ++k) {
                    lightBuffer[VARIABLE_P][3 * i + k] = found ? given[i].P[k] : 0.0f;
                    lightBuffer[VARIABLE_N][3 * i + k] = found ? given[i].N[k] : 0.0f;
                    lightBuffer[VARIABLE_NG][3 * i + k] = found ? given[i].Ng[k] : 0.0f;
                    lightBuffer[VARIABLE_DPDU][3 * i + k] = found ? given[i].dPdu[k] : 0.0f;
                    lightBuffer[VARIABLE_DPDV][3 * i + k] = found ? given[i].dPdv[k] : 0.0f;
                }
                lightBuffer[VARIABLE_U][i] = found ? given[i].u : 0.0f;
                lightBuffer[VARIABLE_V][i] = found ? given[i].v : 0.0f;
                lightBuffer[VARIABLE_S][i] = found ? given[i].s : 0.0f;
                lightBuffer[VARIABLE_T][i] = found ? given[i].t : 0.0f;
            }
        }

        float **const savedVarying = ss->varying;
        const EShadingDim savedDim = ss->shadingDim;
        clearLightGlobals(composite, n);
        memBegin(shaderStateMemory);
        ss->varying = composite;
        ss->shadingDim = SHADING_0D;
        ss->currentLightInstance = light;
        ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, composite, n);
        light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], n, ss->shutterFraction); // FR-019: the batch's fractions, ss->shutterFraction is ref.time for this run
        light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);
        ss->varying = savedVarying;
        ss->shadingDim = savedDim;
        memEnd(shaderStateMemory);

        // Every entry the light pushed, as iterateBoundAreaLight keeps and sums every one: a point is a sample when ANY entry keeps it (tag 0), its Cl is the SUM of the Cl of those entries and
        // its Ol the one a surface sees after its illuminance loop: the loop walks the list newest first, so the last entry it processes is the FIRST EXECUTED construct that keeps the point;
        // a light that pushed no entry culls every point
        std::vector<const CShadedLight *> executed;
        for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next)
            executed.push_back(e);
        std::reverse(executed.begin(), executed.end());
        for (int i = 0; i < n; ++i) {
            out.pdfA[(size_t)i] = pdfA[i];
            for (int k = 0; k < 3; ++k) {
                out.P[3 * (size_t)i + (size_t)k] = lightBuffer[VARIABLE_P][3 * i + k];
                out.N[3 * (size_t)i + (size_t)k] = lightBuffer[VARIABLE_N][3 * i + k];
                out.Ng[3 * (size_t)i + (size_t)k] = lightBuffer[VARIABLE_NG][3 * i + k];
                out.dPdu[3 * (size_t)i + (size_t)k] = lightBuffer[VARIABLE_DPDU][3 * i + k];
                out.dPdv[3 * (size_t)i + (size_t)k] = lightBuffer[VARIABLE_DPDV][3 * i + k];
            }
            out.uvst[4 * (size_t)i + 0] = lightBuffer[VARIABLE_U][i];
            out.uvst[4 * (size_t)i + 1] = lightBuffer[VARIABLE_V][i];
            out.uvst[4 * (size_t)i + 2] = lightBuffer[VARIABLE_S][i];
            out.uvst[4 * (size_t)i + 3] = lightBuffer[VARIABLE_T][i];
            if (pdfA[i] > 0.0f) {
                for (const CShadedLight *e : executed) {
                    if (e->lightTags[i] != 0)
                        continue;
                    const bool firstKept = out.tags[(size_t)i] != 0;
                    out.tags[(size_t)i] = 0;
                    for (int k = 0; k < 3; ++k) {
                        out.Cl[3 * (size_t)i + (size_t)k] += e->savedState[1][3 * i + k];
                        if (firstKept)
                            out.Ol[3 * (size_t)i + (size_t)k] = e->savedOl[3 * i + k];
                    }
                }
            }
        }
        memEnd(shaderStateMemory);

        endLightRun(scope, scope.save->currentShaderInstance);
        restoreLightRun(scope, n, varying);
    } // the published counts go back here
    memEnd(threadMemory);
    return out;
}

// The guard of an emission run (spec 041, FR-019): takes a state off the free list (or newState()), makes it current and puts everything back on every exit, normal or not: the current state
// pointer, inShadow, the draw cursor and its dimension, and the state itself on the free list. The previous state's fields are never written.
struct CShadingContext::EmissionStateScope {
        explicit EmissionStateScope(CShadingContext &c) : ctx(c), saved(c.currentShadingState), savedInShadow(c.inShadow), savedCursor(c.drawCursor), savedCursorDim(c.drawCursorDim) {
            if (ctx.freeStates == nullptr)
                ctx.freeStates = ctx.newState();
            if (ctx.freeStates == nullptr)
                return;
            ss = ctx.freeStates;
            ctx.freeStates = ss->next;
            ctx.inShadow = FALSE;
            ctx.currentShadingState = ss;
        }
        ~EmissionStateScope() {
            if (ss != nullptr) {
                for (int a = 0; a < NUM_ACCESSORS; a++)
                    ss->locals[a] = NULL;
                ss->lights = NULL;
                ss->alights = NULL;
                ss->freeLights = NULL;
                ss->currentLight = NULL;
                ss->currentShaderInstance = NULL;
                ss->currentLightInstance = nullptr;
                ss->currentLocals = nullptr;
                ss->costheta = nullptr;
                ss->shutterFraction = nullptr;
                ss->pointKeysFromRays = FALSE;
                ss->next = ctx.freeStates;
                ctx.freeStates = ss;
            }
            ctx.currentShadingState = saved;
            ctx.drawCursor = savedCursor;
            ctx.drawCursorDim = savedCursorDim;
            ctx.inShadow = savedInShadow;
        }
        EmissionStateScope(const EmissionStateScope &) = delete;
        EmissionStateScope &operator=(const EmissionStateScope &) = delete;

        CShadingContext &ctx;
        CShadingState *saved;
        CShadingState *ss = nullptr; // the state of our own
        int savedInShadow;
        openrender::sampling::SubstreamKey savedCursor;
        uint32_t savedCursorDim;
};

// ---- The sample-point scope (spec 042, FR-051): see the declaration. The setup is shadeVolumeSegments()' list for a 0-D state of its own, with the globals the batch gives.
CShadingContext::SamplePointScope::SamplePointScope(CShadingContext &context, const openrender::shading::SamplePointBatch &batch)
    : context_(context), saved_(context.currentShadingState), savedInShadow_(context.inShadow), savedCursor_(context.drawCursor), savedCursorDim_(context.drawCursorDim), attributes_(batch.attributes) {
    if (batch.n < 1 || batch.keys == nullptr || batch.P == nullptr || batch.time == nullptr)
        return;
    if (context_.freeStates == nullptr)
        context_.freeStates = context_.newState();
    if (context_.freeStates == nullptr)
        return;
    CShadingState *const ss = context_.freeStates;
    CRendererServices *const svc = ss->services;
    if (svc == nullptr || batch.n > svc->maxGridSize())
        return; // nothing was taken: the state stays on the free list
    context_.freeStates = ss->next;
    ss_ = ss;
    n_ = batch.n;
    const int n = n_;

    // The guard rails: a probe traced from inside shades in a state of its own, the shadow flag is clear
    context_.inShadow = FALSE;
    context_.currentShadingState = ss;
    ss->volumeSegment = FALSE;
    ss->postShader = NULL;
    context_.setShadedObject(batch.object, batch.handle, batch.attributes);

    ss->numVertices = ss->numRealVertices = n;
    ss->numUvertices = ss->numVvertices = 0;
    ss->shadingDim = SHADING_0D;
    ss->numActive = n;
    ss->numPassive = 0;
    memset(ss->tags, 0, n * sizeof(int));
    ss->lights = NULL;
    ss->alights = NULL;
    ss->currentLight = NULL;
    ss->currentGather = NULL;
    ss->freeLights = NULL;
    ss->lightsExecuted = FALSE;
    ss->ambientLightsExecuted = FALSE;
    ss->lightCategory = 0;
    ss->lightSideN = nullptr;
    ss->lightingSuppressed = 0; // the gate is open: a classic light runs
    for (int a = 0; a < NUM_ACCESSORS; a++)
        ss->locals[a] = NULL;

    // Every global zero, then the batch's
    float **varying = ss->varying;
    for (int j = 0; j < ss->numVaryings; j++) {
        const CVariable *var = svc->globalVariable(j);
        if (var == NULL || var->container == CONTAINER_UNIFORM || var->container == CONTAINER_CONSTANT)
            continue;
        memset(varying[j], 0, (size_t)var->numFloats * n * (ss->isString[j] ? sizeof(char *) : sizeof(float)));
    }
    memcpy(varying[VARIABLE_P], batch.P, 3 * (size_t)n * sizeof(float));
    memcpy(varying[VARIABLE_N], batch.N != nullptr ? batch.N : batch.Ng, 3 * (size_t)n * sizeof(float));
    memcpy(varying[VARIABLE_NG], batch.Ng != nullptr ? batch.Ng : batch.N, 3 * (size_t)n * sizeof(float));
    if (batch.I != nullptr)
        memcpy(varying[VARIABLE_I], batch.I, 3 * (size_t)n * sizeof(float));
    memcpy(varying[VARIABLE_TIME], batch.time, (size_t)n * sizeof(float));
    ss->shutterFraction = varying[VARIABLE_TIME]; // a point's time is the 0..1 fraction (GitHub #278)
    memcpy(ss->Ns, varying[VARIABLE_N], 3 * (size_t)n * sizeof(float));

    // The points carry the batch's identities, so what a light draws for a point is the same whichever thread or chunk runs it
    for (int i = 0; i < n; i++)
        ss->pointKeys[i] = batch.keys[i];
    ss->pointKeysFromRays = TRUE;
    ss->batchKey = batch.batchKey;
    resetCallSiteOccurrences(ss->callSiteOccurrence);
    ss->irradianceBatch.reset();
    context_.drawCursor = openrender::sampling::SubstreamKey{0, 0};
    context_.drawCursorDim = 0;

    memSave(stateMemory_, context_.shaderStateMemory);
    memSave(threadMemory_, context_.threadMemory);
}

CShadingContext::SamplePointScope::~SamplePointScope() {
    if (ss_ == nullptr)
        return;
    memRestore(threadMemory_, context_.threadMemory);
    memRestore(stateMemory_, context_.shaderStateMemory);
    for (int a = 0; a < NUM_ACCESSORS; a++)
        ss_->locals[a] = NULL;
    ss_->lights = NULL;
    ss_->alights = NULL;
    ss_->freeLights = NULL;
    ss_->currentLight = NULL;
    ss_->currentShaderInstance = NULL;
    ss_->currentLightInstance = nullptr;
    ss_->currentLocals = nullptr;
    ss_->costheta = nullptr;
    ss_->shutterFraction = nullptr;
    ss_->pointKeysFromRays = FALSE;
    ss_->next = context_.freeStates;
    context_.freeStates = ss_;
    context_.currentShadingState = saved_;
    context_.drawCursor = savedCursor_;
    context_.drawCursorDim = savedCursorDim_;
    context_.inShadow = savedInShadow_;
}

void CShadingContext::SamplePointScope::runAtmosphere(float *Ci, float *Oi) {
    if (ss_ == nullptr || attributes_ == nullptr || Ci == nullptr || Oi == nullptr || context_.currentRayDepth != 0)
        return;
    CShaderInstance *atmosphere = shaderInstanceOf(attributes_->atmosphere());
    if (atmosphere == nullptr)
        return;
    CShadingState *const ss = ss_;
    float **varying = ss->varying;
    memcpy(varying[VARIABLE_CI], Ci, 3 * (size_t)n_ * sizeof(float));
    memcpy(varying[VARIABLE_OI], Oi, 3 * (size_t)n_ * sizeof(float));
    zeroLightGlobals(varying, n_); // an atmosphere starts with L, Cl and Ol at 0 (spec 059, FR-010)
    memBegin(context_.shaderStateMemory);
    memBegin(context_.threadMemory);
    ss->locals[ACCESSOR_ATMOSPHERE] = libshader::groupPrepare(atmosphere, context_.shaderStateMemory, varying, n_);
    ss->currentShaderInstance = atmosphere;
    libshader::groupExecute(context_, atmosphere, ss->locals[ACCESSOR_ATMOSPHERE]);
    memEnd(context_.threadMemory);
    memEnd(context_.shaderStateMemory);
    ss->locals[ACCESSOR_ATMOSPHERE] = NULL;
    ss->currentShaderInstance = NULL;
    memcpy(Ci, varying[VARIABLE_CI], 3 * (size_t)n_ * sizeof(float));
    memcpy(Oi, varying[VARIABLE_OI], 3 * (size_t)n_ * sizeof(float));
}

uint64_t CShadingContext::boundLightKey(CShaderInstance *light) { return openrender::sampling::detail::mix(shaderNameKey(light->getName()), light->instanceKey); }

// Cl of a bound classic light's emission (see the declaration). The setup is shadeVolumeSegments()' list for a 0-D state of its own, with what fillPointKeys() resets, per chunk of at most
// maxGridSize() samples; each chunk is wrapped in memBegin(shaderStateMemory) and memBegin(threadMemory), and Cl is copied out before the memEnds, so a chunk leaves nothing in the arenas.
bool CShadingContext::serviceEmitBoundLight(CShaderInstance *light, const openrender::shading::LightFrame &frame, int n, const OrLightPoint *points, const float *dir, const float *time,
                                            const uint64_t *keys, float *Cl, uint8_t *kept) {
    using namespace openrender::sampling;
    for (int i = 0; i < n; ++i) {
        Cl[3 * i] = Cl[3 * i + 1] = Cl[3 * i + 2] = 0.0f;
        if (kept != nullptr)
            kept[i] = 0;
    }
    CRendererServices *svc = getServices();
    if (light == nullptr || n < 0 || svc == nullptr || areaLightSamplerObject == nullptr || frame.worldAttributes == nullptr || svc->hasIlluminationHook())
        return false;
    if (n == 0)
        return true;
    EmissionStateScope scope(*this);
    if (scope.ss == nullptr)
        return false;
    CShadingState *const ss = scope.ss;
    const uint64_t shaderKey = boundLightKey(light);
    setShadedObject(nullptr, openrender::shading::ObjectHandle{}, frame.worldAttributes);
    const int mgs = svc->maxGridSize();
    const int numVaryings = ss->numVaryings;

    for (int first = 0; first < n; first += mgs) {
        const int m = (n - first) < mgs ? (n - first) : mgs;

        ss->numVertices = ss->numRealVertices = m;
        ss->numUvertices = ss->numVvertices = 0;
        ss->shadingDim = SHADING_0D;
        ss->numActive = m;
        ss->numPassive = 0;
        memset(ss->tags, 0, m * sizeof(int));
        ss->lights = NULL;
        ss->alights = NULL;
        ss->currentLight = NULL;
        ss->currentGather = NULL;
        ss->freeLights = NULL;
        ss->lightsExecuted = FALSE;
        ss->ambientLightsExecuted = FALSE;
        ss->lightCategory = 0;
        ss->lightSideN = nullptr;
        ss->lightingSuppressed = 0;
        ss->volumeSegment = FALSE;
        for (int a = 0; a < NUM_ACCESSORS; a++)
            ss->locals[a] = NULL;

        // every varying zero, then the nine light-surface globals from the points, Ps = P + direction, and the shutter fractions
        float **varying = ss->varying;
        for (int j = 0; j < numVaryings; j++) {
            const CVariable *var = svc->globalVariable(j);
            if (var == NULL || var->container == CONTAINER_UNIFORM || var->container == CONTAINER_CONSTANT)
                continue;
            memset(varying[j], 0, (size_t)var->numFloats * m * (ss->isString[j] ? sizeof(char *) : sizeof(float)));
        }
        for (int i = 0; i < m; i++) {
            const OrLightPoint &pt = points[first + i];
            const float *d = dir + 3 * (size_t)(first + i);
            for (int k = 0; k < 3; k++) {
                varying[VARIABLE_P][3 * i + k] = pt.P[k];
                varying[VARIABLE_N][3 * i + k] = pt.N[k];
                varying[VARIABLE_NG][3 * i + k] = pt.Ng[k];
                varying[VARIABLE_DPDU][3 * i + k] = pt.dPdu[k];
                varying[VARIABLE_DPDV][3 * i + k] = pt.dPdv[k];
                varying[VARIABLE_PS][3 * i + k] = pt.P[k] + d[k];
            }
            varying[VARIABLE_U][i] = pt.u;
            varying[VARIABLE_V][i] = pt.v;
            varying[VARIABLE_S][i] = pt.s;
            varying[VARIABLE_T][i] = pt.t;
            varying[VARIABLE_TIME][i] = time != nullptr ? time[first + i] : 0.0f;
        }
        ss->shutterFraction = varying[VARIABLE_TIME];
        clearLightGlobals(varying, m);
        memset(ss->Ns, 0, 3 * (size_t)m * sizeof(float)); // Ns 0 and costheta -1: no construct culls the sample

        // the points carry the caller's keys alone: the answer of a sample is the same whichever chunk, thread or position it falls in
        for (int i = 0; i < m; i++) {
            SampleKey k;
            k.full = k.path = keys[first + i];
            k.pixelSampleIndex = -1;
            k.kind = static_cast<uint8_t>(SampleKind::Cell);
            ss->pointKeys[i] = k;
        }
        ss->pointKeysFromRays = TRUE;
        ss->batchKey = openrender::sampling::detail::mix(shaderKey, 0xE0155103ull); // the light's alone: a uniform draw never depends on the chunk or on the samples around it
        resetCallSiteOccurrences(ss->callSiteOccurrence);
        ss->irradianceBatch.reset();
        drawCursor = SubstreamKey{0, 0};
        drawCursorDim = 0;

        memBegin(shaderStateMemory);
        memBegin(threadMemory);
        float *ct = (float *)ralloc(sizeof(float) * m, shaderStateMemory);
        for (int i = 0; i < m; i++)
            ct[i] = -1.0f;
        ss->costheta = ct;
        ss->currentLightInstance = light;
        ss->currentShaderInstance = light;
        ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, varying, m);
        light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], m, ss->shutterFraction);
        light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);

        // the sum of the Cl of the entries that keep the point, copied out before the arenas go back
        for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next) {
            for (int i = 0; i < m; i++) {
                if (e->lightTags[i] != 0)
                    continue;
                for (int k = 0; k < 3; k++)
                    Cl[3 * (size_t)(first + i) + (size_t)k] += e->savedState[1][3 * i + k];
                if (kept != nullptr)
                    kept[first + i] = 1;
            }
        }
        ss->lights = NULL;
        ss->freeLights = NULL;
        for (int a = 0; a < NUM_ACCESSORS; a++)
            ss->locals[a] = NULL;
        memEnd(threadMemory);
        memEnd(shaderStateMemory);
        ss->pointKeysFromRays = FALSE;
        ss->currentShaderInstance = NULL;
    }
    return true;
}

void CShadingContext::iterateLights(const float *lP, const float *lN, const float *lT, int numVertices, int *tags, int &numActive, int &numPassive, int saveCat, int inShadow, float **varying, CShaderInstance *cInstance) {
    // The lighting gate (spec 035, FR-019): a `closures` surface runs no light, classic or bound. Return before touching `lights`,
    // `lightsExecuted` or the lighting cache.
    if (lightingGateClosed())
        return;

    CShadingState *ss = currentShadingState;
    int curLightingValid = ss->lightsExecuted;

    if (curLightingValid) {
        curLightingValid = (ss->lightCategory == saveCat);
        curLightingValid = curLightingValid && !memcmp(lN, ss->Ns, sizeof(float) * 3 * numVertices);
        curLightingValid = curLightingValid && !memcmp(lP, varying[VARIABLE_PS], sizeof(float) * 3 * numVertices);
        curLightingValid = curLightingValid && !memcmp(lT, ss->costheta, sizeof(float) * numVertices);
        for (int i = 0; curLightingValid && i < numVertices; ++i)
            curLightingValid = curLightingValid && (!tags[i] && !ss->lightingTags[i]);
    }

    if (!curLightingValid) {
        const CAttributes *currentAttributes = ss->currentAttributes;
        // Built in place: the published counts it owns are put back once, by its destructor at the end of this block, after endLightRun (spec 041)
        LightRunScope scope(ss, numActive, numPassive);
        beginLightRun(scope, lP, lN, lT, numVertices, tags, saveCat, varying, inShadow == FALSE, false);

        if (inShadow == FALSE) {
            // With no object (the imager, GitHub #146) there is no attribute set and no light source
            for (CActiveLight *cLight = (currentAttributes != nullptr ? currentAttributes->lightSources : nullptr); cLight != NULL; cLight = cLight->next) {
                CShaderInstance *light = lightInstanceOf(*cLight);

                int validLight = libshader::lightMatchesCategory(light, saveCat);

                if (validLight && (light->flags & SHADERFLAGS_NONAMBIENT)) {
                    // A light created by AreaLightSource runs once per sample on points of its emitters (spec 057); a context with
                    // no sampler (no bound light in the frame, the imager's, a double) runs every light as below
                    openrender::shading::AreaLightInfo areaInfo;
                    if (areaLightSamplerObject != nullptr)
                        areaInfo = areaLightSamplerObject->areaLight(*this, light);

                    if (areaInfo.bound) {
                        iterateBoundAreaLight(light, areaInfo, numVertices, varying);
                    }
                    else {
                        runClassicLight(light, numVertices, varying);
                    }
                }
            }
        }
        endLightRun(scope, cInstance);
    }
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::iterateBoundAreaLight (spec 057, contracts/shading-light-surface.md)
// The bound-light branch of iterateLights: the light shader runs n times, each time 0-D over points drawn on the light's emitters,
// with the nine light-surface globals (P, N, Ng, dPdu, dPdv, u, v, s, t) taken from those points and every other global (the
// receiver's Ps, time, I, E, ...) the receiver's; the entries it pushes are then scaled by exactly V / (n pdfA), V being the binary
// visibility of the emitter point from the receiver. The renderer adds nothing else: no emitter cosine, no 1 / r^2 (Decision A).
// The receiver's own P, N and varyings are never written: the swap is of the varying table, which both the interpreter and the JIT read.
///////////////////////////////////////////////////////////////////////

void CShadingContext::iterateBoundAreaLight(CShaderInstance *light, const openrender::shading::AreaLightInfo &info, int numVertices, float **varying) {
    using namespace openrender::sampling;
    CShadingState *ss = currentShadingState;
    const CAttributes *receiver = ss->currentAttributes;

    // The receiver is the light's own emitter: it receives nothing from it (FR-011, FR-017)
    if (receiver->areaLight == light)
        return;

    // The controls of the three levels (FR-018): skip when the light is off, has no emitting geometry or no sample count
    const openrender::shading::AreaLightControls controls = openrender::shading::resolveAreaLightControls(
        receiver->areaLightSamples, static_cast<openrender::shading::AreaLightMode>(static_cast<uint8_t>(receiver->areaLightMode)), info);
    if (controls.mode == openrender::shading::AreaLightMode::Off || !(info.totalArea > 0.0) || controls.samples <= 0)
        return;
    const int n = controls.samples;
    const int numReal = ss->numRealVertices;

    const uint64_t shaderKey = openrender::sampling::detail::mix(shaderNameKey(light->getName()), light->instanceKey);
    const uint32_t lightKey32 = static_cast<uint32_t>(shaderKey ^ (shaderKey >> 32));

    memBegin(shaderStateMemory);
    // One buffer per light-surface global, one entry per vertex (the nine that are replaced), and the draws and densities
    float *lightBuffer[VARIABLE_CONSTANTWIDTH + 1] = {nullptr};
    const unsigned int replaced[] = {VARIABLE_P, VARIABLE_N, VARIABLE_NG, VARIABLE_DPDU, VARIABLE_DPDV, VARIABLE_U, VARIABLE_V, VARIABLE_S, VARIABLE_T};
    for (unsigned int var : replaced) {
        const bool isVector = (var == VARIABLE_P || var == VARIABLE_N || var == VARIABLE_NG || var == VARIABLE_DPDU || var == VARIABLE_DPDV);
        lightBuffer[var] = (float *)ralloc(sizeof(float) * (isVector ? 3 : 1) * numVertices, shaderStateMemory);
    }
    float *u1 = (float *)ralloc(sizeof(float) * numVertices, shaderStateMemory);
    float *u2 = (float *)ralloc(sizeof(float) * numVertices, shaderStateMemory);
    float *pdfA = (float *)ralloc(sizeof(float) * numVertices, shaderStateMemory);
    float *visible = (float *)ralloc(sizeof(float) * numVertices, shaderStateMemory);

    // The composite table: the receiver's globals with the nine replaced, built once and swapped in around each run
    float **composite = (float **)ralloc(sizeof(float *) * ss->numVaryings, shaderStateMemory);
    memcpy(composite, varying, sizeof(float *) * ss->numVaryings);
    for (unsigned int var : replaced)
        composite[var] = lightBuffer[var];

    float **const savedVarying = ss->varying;
    const EShadingDim savedDim = ss->shadingDim;
    const float *Ps = varying[VARIABLE_PS];
    const float *time = varying[VARIABLE_TIME];
    const float bias = receiver->bias;

    for (int k = 0; k < n; k++) {
        // The draws: a pure function of (point, light, sample), never a counter consumed per call (a rerun of the lights at the same point
        // sees the same emitter points). A derivative-offset tail vertex carries its real vertex's key, hence its point
        for (int i = 0; i < numVertices; i++) {
            const SubstreamKey sub = substream(ss->pointKeys[i], shaderKey, kAreaLightSampleSite, 0, static_cast<uint16_t>(currentRayDepth), static_cast<uint32_t>(n));
            const Sample2D d = drawAt2D(sampling.backend, sub, 0, static_cast<uint32_t>(k));
            u1[i] = d.u;
            u2[i] = d.v;
        }
        areaLightSamplerObject->sampleEmitters(*this, light, numVertices, u1, u2, time, lightBuffer, pdfA);

        // Run the light shader 0-D over the sampled points; the receiver's table and dimension come back at once
        CShadedLight *head = ss->lights;
        clearLightGlobals(composite, numVertices); // the receiver's L and Cl: only the nine light-surface globals are replaced
        memBegin(shaderStateMemory);
        ss->varying = composite;
        ss->shadingDim = SHADING_0D;
        ss->currentLightInstance = light;
        ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, composite, numVertices);
        light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], numVertices, ss->shutterFraction); // GitHub #294: each receiver point's own fraction
        light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);
        ss->varying = savedVarying;
        ss->shadingDim = savedDim;
        memEnd(shaderStateMemory);

        // Weight what the light pushed by V / (n pdfA): V is one probe from the receiver to the emitter point per real vertex, asked
        // for the entry only if it matters (an active vertex, a point, a non-zero Cl); a vertex with no point (pdfA == 0) gets Cl = 0
        for (CShadedLight *e = ss->lights; e != head && e != nullptr; e = e->next) {
            float *Cl = e->savedState[1];
            for (int i = 0; i < numVertices; i++)
                visible[i] = -1.0f; // not asked yet
            for (int i = 0; i < numVertices; i++) {
                float *c = Cl + 3 * i;
                const int real = i < numReal ? i : (i - numReal) / 2; // a tail vertex takes its real vertex's probe and density
                if (!(pdfA[real] > 0.0f)) {
                    c[0] = c[1] = c[2] = 0.0f;
                    continue;
                }
                if (e->lightTags[i] != 0 || (c[0] == 0.0f && c[1] == 0.0f && c[2] == 0.0f))
                    continue;
                if (visible[real] < 0.0f) {
                    // The shadow ray: from the receiver's point to the emitter's, transmission visibility, keyed by (point, light, sample)
                    CRay ray;
                    for (int c3 = 0; c3 < 3; c3++) {
                        ray.from[c3] = Ps[3 * real + c3];
                        ray.dir[c3] = lightBuffer[VARIABLE_P][3 * real + c3] - Ps[3 * real + c3];
                    }
                    const float dist = lengthv(ray.dir);
                    if (dist > bias && dist > C_EPSILON) {
                        mulvf(ray.dir, 1.0f / dist);
                        ray.time = time[real];
                        ray.flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;
                        ray.t = dist - bias;
                        ray.tmin = bias;
                        ray.da = ray.db = 0;
                        ray.depth = static_cast<uint16_t>(currentRayDepth + 1);
                        ray.key = childKey(ss->pointKeys[real], ray.depth, kAreaLightShadowSite, lightKey32, static_cast<uint32_t>(k));
                        ray.cameraImportance = false;
                        ray.object = nullptr;
                        ray.child = nullptr;
                        const bool blocked = libshader::occluded(*this, &ray, light);
                        visible[real] = blocked ? 0.0f : 1.0f;
                    }
                    else
                        visible[real] = 1.0f; // the points touch: nothing between them
                }
                const float scale = visible[real] / (static_cast<float>(n) * pdfA[real]);
                c[0] *= scale;
                c[1] *= scale;
                c[2] *= scale;
            }
        }
    }
    memEnd(shaderStateMemory);
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::callAmbient / callDiffuse / callSpecular
// Called from the JIT batch rslOps wrappers (op_ambient_batch etc.)
// Semantics match the interpreter's AMBIENTEXPR / DIFFUSEEXPR / SPECULAREXPR.
///////////////////////////////////////////////////////////////////////

void CShadingContext::callAmbient(float *result) {
    CShadingState *ss = currentShadingState;
    const int n = ss->numVertices;
    const int *tags = ss->tags;
    float **varying = ss->varying;
    CShaderInstance *cInst = ss->currentShaderInstance;
    const CAttributes *attr = ss->currentAttributes;

    if (!ss->ambientLightsExecuted) {
        if (!lightingGateClosed()) // GitHub #490: a closed gate leaves the ambient lights unrun for a later call that can run them
            ss->ambientLightsExecuted = TRUE;
        if (ss->alights == NULL) {
            ss->alights = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);
            ss->alights->savedState = (float **)ralloc(2 * sizeof(float *), threadMemory);
            ss->alights->savedState[1] = (float *)ralloc(3 * sizeof(float) * n, threadMemory);
            ss->alights->savedState[0] = NULL;
            ss->alights->savedOl = NULL; // an ambient entry is never copied in (spec 059); ralloc does not zero
            ss->alights->distant = false; // never a currentLight (spec 060); ralloc does not zero
            ss->alights->cone = false;    // spec 041: not a solar block
            ss->alights->lightTags = NULL;
            ss->alights->instance = NULL;
            ss->alights->next = NULL;
            float *Cl = ss->alights->savedState[1];
            for (int i = 0; i < n; ++i, Cl += 3) {
                Cl[0] = Cl[1] = Cl[2] = 0.0f;
            }
        }
        if (!inShadow && !lightingGateClosed()) { // spec 035: the shared ambient gate check
            // The ambient lights run under this call's tags, like the others (GitHub #100)
            int numActive, numPassive;
            countsFromTags(tags, n, numActive, numPassive);
            const SPublishedCounts published(ss, numActive, numPassive);
            // With no object (the imager, GitHub #146) there is no attribute set and no light source: the ambient term stays black
            for (CActiveLight *cLight = (attr != nullptr ? attr->lightSources : nullptr); cLight; cLight = cLight->next) {
                CShaderInstance *light = lightInstanceOf(*cLight);
                if (!(light->flags & SHADERFLAGS_NONAMBIENT)) {
                    clearLightGlobals(varying, n);
                    memBegin(shaderStateMemory);
                    ss->currentLightInstance = light;
                    ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, varying, n);
                    light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], n, ss->shutterFraction); // GitHub #294
                    light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);
                    memEnd(shaderStateMemory);
                    // execute()'s execEnd already accumulates Cl into
                    // alights->savedState[1]; do NOT accumulate here again.
                }
            }
        }
        ss->currentShaderInstance = cInst;
    }
    const float *Clsave = ss->alights ? ss->alights->savedState[1] : nullptr;
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0 && Clsave) {
            result[3 * i] = Clsave[3 * i];
            result[3 * i + 1] = Clsave[3 * i + 1];
            result[3 * i + 2] = Clsave[3 * i + 2];
        }
        else {
            result[3 * i] = result[3 * i + 1] = result[3 * i + 2] = 0.0f;
        }
    }
}

// A varying array of 3 floats per point from an operand with the stride `step` in floats (0 for a uniform operand, which has one value)
static const float *broadcastVector3(const float *v, int step, int n, CMemPage *&memory) {
    if (step != 0)
        return v;
    float *b = (float *)ralloc(n * 3 * sizeof(float), memory);
    for (int i = 0; i < n; ++i) {
        b[3 * i] = v[0];
        b[3 * i + 1] = v[1];
        b[3 * i + 2] = v[2];
    }
    return b;
}

// nfStep is the normal's stride in floats: 0 for a uniform normal, which is read once and not past its end (GitHub #245)
void CShadingContext::callDiffuse(float *result, const float *NfIn, int nfStep) {
    CShadingState *ss = currentShadingState;
    const int n = ss->numVertices;
    const float *Nf = broadcastVector3(NfIn, nfStep, n, threadMemory);
    const int *tags = ss->tags;
    float **varying = ss->varying;
    CShaderInstance *cInst = ss->currentShaderInstance;

    float *costheta = (float *)ralloc(n * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i)
        costheta[i] = 0.0f;
    int numActive, numPassive;
    countsFromTags(tags, n, numActive, numPassive);
    iterateLights(varying[VARIABLE_P], Nf, costheta, n, const_cast<int *>(tags),
                  numActive, numPassive, inShadow, varying, cInst);
    log_debug("[JIT-DBG] callDiffuse: lights={} n={}", (void *)ss->lights, n);

    // Zero ALL vertices unconditionally (original behavior)
    for (int i = 0; i < n; ++i) {
        result[3 * i] = result[3 * i + 1] = result[3 * i + 2] = 0.0f;
    }
    for (CShadedLight *light = ss->lights; light; light = light->next) {
        const int *ltags = light->lightTags;
        const float *L = light->savedState[0];
        const float *Cl = light->savedState[1];
        // __nondiffuse scales the light by (1 - nd) per point, as DIFFUSEEXPR does (GitHub #197)
        const float *nd = nullptr;
        int ndStep = 0;
        const CShaderInstance *inst = light->instance;
        if (inst && (inst->flags & SHADERFLAGS_NONDIFFUSE)) {
            const CLightShaderData *lightData = (const CLightShaderData *)inst->data;
            nd = light->savedState[2 + lightData->nonDiffuseIndex];
            ndStep = lightData->nonDiffuseStep;
        }
        for (int i = 0; i < n; ++i) {
            if (tags[i] != 0)
                continue;
            // Mirror interpreter's enterFastLightingConditional: skip vertices
            // not illuminated by this light (savedState[0] is uninitialized for them).
            if (ltags != nullptr && ltags[i] != 0)
                continue;
            float lx = L[3 * i], ly = L[3 * i + 1], lz = L[3 * i + 2];
            float lm = sqrtf(lx * lx + ly * ly + lz * lz);
            if (lm < 1e-8f)
                continue;
            lx /= lm;
            ly /= lm;
            lz /= lm;
            float coeff = (1.0f - (nd ? nd[ndStep * i] : 0.0f)) * (Nf[3 * i] * lx + Nf[3 * i + 1] * ly + Nf[3 * i + 2] * lz);
            if (coeff > 0.0f) {
                result[3 * i] += coeff * Cl[3 * i];
                result[3 * i + 1] += coeff * Cl[3 * i + 1];
                result[3 * i + 2] += coeff * Cl[3 * i + 2];
            }
        }
    }
}

// diffuse(P, N, angle) (GitHub #245): the lights run for the operand P, N and cos(angle) of each point (the cache of iterateLights reruns them when
// any of the three differs from the last run), and the per-point term is the interpreter's (diffuseTerm.h). The steps are the operands' strides in floats.
void CShadingContext::callDiffuseCone(float *result, const float *PIn, int pStep, const float *NIn, int nStep, const float *angle, int angleStep) {
    CShadingState *ss = currentShadingState;
    const int n = ss->numVertices;
    const int *tags = ss->tags;
    float **varying = ss->varying;
    CShaderInstance *cInst = ss->currentShaderInstance;
    const float *P = broadcastVector3(PIn, pStep, n, threadMemory);
    const float *N = broadcastVector3(NIn, nStep, n, threadMemory);

    float *costheta = (float *)ralloc(n * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i)
        costheta[i] = libshader::diffuseConeCosine(angle[angleStep * i]);
    int numActive, numPassive;
    countsFromTags(tags, n, numActive, numPassive);
    iterateLights(P, N, costheta, n, const_cast<int *>(tags), numActive, numPassive, inShadow, varying, cInst);

    // Like the interpreter, only the active points are initialised
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0)
            result[3 * i] = result[3 * i + 1] = result[3 * i + 2] = 0.0f;
    }
    for (CShadedLight *light = ss->lights; light; light = light->next) {
        const int *ltags = light->lightTags;
        const float *L = light->savedState[0];
        const float *Cl = light->savedState[1];
        const float *nd = nullptr;
        int ndStep = 0;
        const CShaderInstance *inst = light->instance;
        if (inst && (inst->flags & SHADERFLAGS_NONDIFFUSE)) {
            const CLightShaderData *lightData = (const CLightShaderData *)inst->data;
            nd = light->savedState[2 + lightData->nonDiffuseIndex];
            ndStep = lightData->nonDiffuseStep;
        }
        for (int i = 0; i < n; ++i) {
            if (tags[i] != 0)
                continue;
            if (ltags != nullptr && ltags[i] != 0)
                continue;
            libshader::diffuseConeAccumulate(result + 3 * i, N + 3 * i, L + 3 * i, Cl + 3 * i, nd ? nd[ndStep * i] : 0.0f, costheta[i]);
        }
    }
}

// GitHub #111: the per-point term is libshader::specularAccumulate, the same
// function the interpreter's SPECULAREXPR calls, so the two backends agree bit
// for bit. Like the interpreter, only active points are zeroed, the exponent is
// computed per point from that point's roughness, and each light's
// __nonspecular scales its highlight. The steps are the operands' strides in
// floats (0 for a uniform operand).
void CShadingContext::callSpecular(float *result, const float *Nf, int nfStep, const float *V, int vStep, const float *roughness, int roughnessStep) {
    CShadingState *ss = currentShadingState;
    const int n = ss->numVertices;
    const int *tags = ss->tags;
    float **varying = ss->varying;
    CShaderInstance *cInst = ss->currentShaderInstance;

    float *costheta = (float *)ralloc(n * sizeof(float), threadMemory);
    float *powers = (float *)ralloc(n * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i)
        costheta[i] = 0.0f;
    int numActive, numPassive;
    countsFromTags(tags, n, numActive, numPassive);
    iterateLights(varying[VARIABLE_P], Nf, costheta, n, const_cast<int *>(tags),
                  numActive, numPassive, inShadow, varying, cInst);

    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0) {
            initv(result + 3 * i, 0, 0, 0);
            powers[i] = libshader::specularPower(roughness[roughnessStep * i]);
        }
    }
    for (CShadedLight *light = ss->lights; light; light = light->next) {
        const int *ltags = light->lightTags;
        const float *L = light->savedState[0];
        const float *Cl = light->savedState[1];
        const CShaderInstance *inst = light->instance;
        const float *ns = nullptr;
        int nsStep = 0;
        if (inst && (inst->flags & SHADERFLAGS_NONSPECULAR)) {
            const CLightShaderData *lightData = (const CLightShaderData *)inst->data;
            ns = light->savedState[2 + lightData->nonSpecularIndex];
            nsStep = lightData->nonSpecularStep;
        }
        for (int i = 0; i < n; ++i) {
            if (tags[i] != 0)
                continue;
            if (ltags != nullptr && ltags[i] != 0)
                continue;
            libshader::specularAccumulate(result + 3 * i, Nf + nfStep * i, V + vStep * i, L + 3 * i, Cl + 3 * i,
                                          ns ? ns[nsStep * i] : 0.0f, powers[i]);
        }
    }
}

// phong() (spec 017-jit-builtin-function-coverage, US5; GitHub #113) -- follows
// callSpecular's shape immediately above (light iteration via iterateLights(),
// then walking ss->lights directly). The per-point terms are
// libshader::phongReflect and phongAccumulate, the same functions the
// interpreter's PHONGEXPR_PRE/PHONGEXPR call, so the two backends agree bit for
// bit. The reflection vector is computed ONCE per point before the light loop
// (PHONGEXPR_PRE); a light flagged SHADERFLAGS_NONSPECULAR scales its
// contribution by `(1 - ns)`, read from its own savedState slot. The steps are
// the operands' strides in floats (0 for a uniform operand), so a varying
// `size` is read per point.
void CShadingContext::callPhong(float *result, const float *Nf, int nfStep, const float *V, int vStep, const float *size, int sizeStep) {
    CShadingState *ss = currentShadingState;
    const int n = ss->numVertices;
    const int *tags = ss->tags;
    float **varying = ss->varying;
    CShaderInstance *cInst = ss->currentShaderInstance;

    float *costheta = (float *)ralloc(n * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i)
        costheta[i] = 0.0f;
    int numActive, numPassive;
    countsFromTags(tags, n, numActive, numPassive);
    iterateLights(varying[VARIABLE_P], Nf, costheta, n, const_cast<int *>(tags),
                  numActive, numPassive, inShadow, varying, cInst);

    float *refDir = (float *)ralloc(n * 3 * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i) {
        result[3 * i] = result[3 * i + 1] = result[3 * i + 2] = 0.0f;
        if (tags[i] != 0)
            continue;
        libshader::phongReflect(refDir + 3 * i, Nf + nfStep * i, V + vStep * i);
    }

    for (CShadedLight *light = ss->lights; light; light = light->next) {
        const int *ltags = light->lightTags;
        const float *L = light->savedState[0];
        const float *Cl = light->savedState[1];
        const CShaderInstance *inst = light->instance;
        const float *ns = nullptr;
        int nsStep = 0;
        if (inst && (inst->flags & SHADERFLAGS_NONSPECULAR)) {
            const CLightShaderData *lightData = (const CLightShaderData *)inst->data;
            ns = light->savedState[2 + lightData->nonSpecularIndex];
            nsStep = lightData->nonSpecularStep;
        }
        for (int i = 0; i < n; ++i) {
            if (tags[i] != 0)
                continue;
            if (ltags != nullptr && ltags[i] != 0)
                continue;
            libshader::phongAccumulate(result + 3 * i, refDir + 3 * i, L + 3 * i, Cl + 3 * i,
                                       ns ? ns[nsStep * i] : 0.0f, size[sizeStep * i]);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// JIT per-vertex prepare helpers — called from rslBuiltins C wrappers
///////////////////////////////////////////////////////////////////////

void CShadingContext::prepareAmbient() {
    CShadingState *ss = currentShadingState;
    if (!ss->ambientLightsExecuted) {
        if (!lightingGateClosed()) // GitHub #490: a closed gate leaves the ambient lights unrun for a later call that can run them
            ss->ambientLightsExecuted = TRUE;
        const CAttributes *attr = ss->currentAttributes;
        if (ss->alights == NULL) {
            ss->alights = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);
            ss->alights->savedState = (float **)ralloc(2 * sizeof(float *), threadMemory);
            ss->alights->savedState[1] = (float *)ralloc(3 * sizeof(float) * ss->numVertices, threadMemory);
            ss->alights->savedState[0] = NULL;
            ss->alights->savedOl = NULL; // an ambient entry is never copied in (spec 059); ralloc does not zero
            ss->alights->distant = false; // never a currentLight (spec 060); ralloc does not zero
            ss->alights->cone = false;    // spec 041: not a solar block
            ss->alights->lightTags = NULL;
            ss->alights->instance = NULL;
            ss->alights->next = NULL;
            float *Cl = ss->alights->savedState[1];
            for (int i = 0; i < ss->numVertices; ++i, Cl += 3) {
                Cl[0] = Cl[1] = Cl[2] = 0.0f;
            }
        }
        if (!inShadow && !lightingGateClosed()) { // spec 035: the shared ambient gate check
            CShaderInstance *cInst = ss->currentShaderInstance;
            // With no object (the imager, GitHub #146) there is no attribute set and no light source
            for (CActiveLight *cLight = (attr != nullptr ? attr->lightSources : nullptr); cLight; cLight = cLight->next) {
                CShaderInstance *light = lightInstanceOf(*cLight);
                if (!(light->flags & SHADERFLAGS_NONAMBIENT)) {
                    clearLightGlobals(ss->varying, ss->numVertices);
                    memBegin(shaderStateMemory);
                    ss->currentLightInstance = light;
                    ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(shaderStateMemory, ss->varying, ss->numVertices);
                    light->refreshMovingDefaults(ss->locals[ACCESSOR_LIGHTSOURCE], ss->numVertices, ss->shutterFraction); // GitHub #294
                    light->illuminate(this, ss->locals[ACCESSOR_LIGHTSOURCE]);
                    memEnd(shaderStateMemory);
                    // execute()'s execEnd already accumulates Cl into
                    // alights->savedState[1]; do NOT accumulate here again.
                }
            }
            ss->currentShaderInstance = cInst;
        }
    }
}

void CShadingContext::prepareDiffuse() {
    CShadingState *ss = currentShadingState;
    if (!ss->diffuseReady) {
        ss->diffuseReady = TRUE;
        float *costheta = (float *)ralloc(ss->numVertices * sizeof(float), threadMemory);
        memset(costheta, 0, ss->numVertices * sizeof(float));
        int numActive, numPassive;
        countsFromTags(ss->tags, ss->numVertices, numActive, numPassive);
        iterateLights(ss->varying[VARIABLE_P], ss->varying[VARIABLE_N],
                      costheta, ss->numVertices, ss->tags,
                      numActive, numPassive, inShadow,
                      ss->varying, ss->currentShaderInstance);
    }
}

void CShadingContext::setupIlluminance(float *P, float *N, float angle, int numVertices, int *tags) {
    CShadingState *ss = currentShadingState;
    float *costheta = (float *)ralloc(numVertices * sizeof(float), threadMemory);
    const float cosAngle = cosf(angle);
    for (int i = 0; i < numVertices; ++i)
        costheta[i] = cosAngle;
    int numActive, numPassive;
    countsFromTags(tags, numVertices, numActive, numPassive);
    iterateLights(P, N, costheta, numVertices, tags,
                  numActive, numPassive, inShadow,
                  ss->varying, ss->currentShaderInstance);
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitIlluminateBegin
// Mirrors ILLUMINATE1EXPR_PRE for the JIT light-shader path.
// Computes L = Ps - from for each active vertex, increments tag for vertices
// outside the illumination cone (gating them passive for the body).
// With the illumination hook active the hider does all of it: only the hook is
// called, and Ns, costheta, the tags, the counts and L are left alone.
//
// The hook branches of the six jit*Begin/End functions skip the hider only when
// an enclosing if/else drove the JIT's active count to zero (GitHub #71): the
// interpreter never reaches a construct inside a block that an if/else left with
// no active point, because it jumps over the block; the emitter branches over
// such a block too, so this is a second line of defence for the same rule. A
// light entered with every point already passive, outside any if, still calls the
// hook under the interpreter, whose hook path makes no check of its own: the "inactive"
// rows of ShadingParity_IlluminationHook{,Operands}. Since the JIT starts a light
// from the shading state's counts (GitHub #100, op_entry_counts) a zero count alone
// no longer says which of the two happened, so hookSkippedByIf() compares it with
// the count the light was entered with, which iterateLights() keeps in the shading
// state for the whole run of the light. The hook path changes no tags or counts, so
// the begin and the end of one construct see the same count.
void CShadingContext::jitIlluminateBegin(const float *from, int sf, int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->illuminateBegin(hookOperand(from, sf, tags, n), nullptr, nullptr);
        return;
    }

    float *L = ss->varying[VARIABLE_L];
    const float *Ps = ss->varying[VARIABLE_PS];
    const float *Ns = ss->Ns;
    const float *ct = ss->costheta;

    for (int i = 0; i < n; ++i, ++tags, L += 3, Ps += 3, Ns += 3, ++ct) {
        if (*tags) {
            (*tags)++;
        }
        else {
            // from_i is the light position for this vertex (stride 0 = uniform)
            const float *fri = from + sf * i;
            L[0] = Ps[0] - fri[0];
            L[1] = Ps[1] - fri[1];
            L[2] = Ps[2] - fri[2];
            // dot(Ns, L) > -costheta * |L| means outside the cone
            const float lLen = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            const float dot = Ns[0] * L[0] + Ns[1] * L[1] + Ns[2] * L[2];
            if (dot > -(*ct) * lLen) {
                (*tags)++;
                --(*numActive);
                ++(*numPassive);
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitIlluminate3Begin
// Mirrors ILLUMINATE3EXPR_PRE for the JIT spotlight/cone light-shader path.
// Computes L = Ps - from; gates vertex if outside cone (dot(axis,L) < cos(angle)*|L|)
// or if back-facing (dot(Ns,L) > -costheta*|L|).
void CShadingContext::jitIlluminate3Begin(
    const float *from, int sf, const float *axis, int sa, const float *angle, int st, int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->illuminateBegin(hookOperand(from, sf, tags, n), hookOperand(axis, sa, tags, n), hookOperand(angle, st, tags, n));
        return;
    }
    log_debug("[JIT-DBG] jitIlluminate3Begin: n={} numActive={} numPassive={}", n, *numActive, *numPassive);

    float *L = ss->varying[VARIABLE_L];
    const float *Ps = ss->varying[VARIABLE_PS];
    const float *Ns = ss->Ns;
    const float *ct = ss->costheta;

    for (int i = 0; i < n; ++i, L += 3, Ps += 3, Ns += 3, ++ct, ++tags) {
        if (*tags) {
            (*tags)++;
        }
        else {
            const float *fri = from + sf * i;
            const float *axsi = axis + sa * i;
            const float angi = (angle + st * i)[0];

            L[0] = Ps[0] - fri[0];
            L[1] = Ps[1] - fri[1];
            L[2] = Ps[2] - fri[2];
            const float lLen = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            const float dotNfL = axsi[0] * L[0] + axsi[1] * L[1] + axsi[2] * L[2];
            const float cosAngle = cosf(angi);
            const float dotNsL = Ns[0] * L[0] + Ns[1] * L[1] + Ns[2] * L[2];
            // Gate: outside spotlight cone OR surface facing away from light
            if (dotNfL < cosAngle * lLen || dotNsL > -(*ct) * lLen) {
                (*tags)++;
                --(*numActive);
                ++(*numPassive);
            }
        }
    }
}

// Saves a light's output variables (the mutable parameters, such as __nondiffuse and __nonspecular) for the receivers' diffuse() and
// specular() the way the interpreter's saveLighting does: one slot per mutable parameter, in the instance's parameter order, from the
// executing .slo light's locals (GitHub #197). Called by jitIlluminateEnd and jitSolarEnd after the light's own slots are filled.
static void jitSaveLightOutputs(CShadedLight *cLight, const CProgrammableShaderInstance *cInst, const CShadingState *ss, CMemPage *&memory) {
    if (!cInst || !ss->currentLocals)
        return;
    int globNum = 0;
    for (const CVariable *cVariable = cInst->parameters; cVariable != nullptr; cVariable = cVariable->next) {
        // The interpreter's saveLighting saves a parameter that is a declared global too (GitHub #261): its slot is the global's buffer
        if (cVariable->storage != STORAGE_MUTABLEPARAMETER && cVariable->storage != STORAGE_GLOBAL)
            continue;
        const size_t itemSize = (cVariable->type == TYPE_STRING) ? sizeof(char *) : sizeof(float);
        const bool uniform = (cVariable->container == CONTAINER_UNIFORM) || (cVariable->container == CONTAINER_CONSTANT);
        const size_t bytes = itemSize * cVariable->numFloats * (uniform ? 1 : ss->numVertices);
        cLight->savedState[2 + globNum] = (float *)ralloc((int)bytes, memory);
        memcpy(cLight->savedState[2 + globNum], ss->currentLocals[cVariable->slot], bytes);
        globNum++;
    }
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitIlluminateEnd
// Mirrors ILLUMINATEEND_PRE for the JIT light-shader path.
// Allocates/recycles a CShadedLight, saves L negated into savedState[0],
// saves Cl into savedState[1], restores tags decremented.
void CShadingContext::jitIlluminateEnd(int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->illuminateEnd();
        return;
    }
    log_debug("[JIT-DBG] jitIlluminateEnd: n={} numActive={} numPassive={}", n, *numActive, *numPassive);

    CProgrammableShaderInstance *cInst =
        static_cast<CProgrammableShaderInstance *>(ss->currentShaderInstance);
    const int numVertices = ss->numVertices;

    // saveLighting: save (L, Cl) into a new/recycled CShadedLight entry
    if (*numActive != 0) {
        CShadedLight *cLight = nullptr;
        const int numGlobals = cInst ? rslPayloadOf(*cInst->parent)->numGlobals : 0;

        if (ss->freeLights) {
            cLight = ss->freeLights;
            ss->freeLights = ss->freeLights->next;
            float **savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);
            savedState[0] = cLight->savedState[0];
            savedState[1] = cLight->savedState[1];
            cLight->savedState = savedState;
        }
        else {
            cLight = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);
            cLight->lightTags = (int *)ralloc(sizeof(int) * numVertices, threadMemory);
            cLight->savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);
            cLight->savedState[0] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);
            cLight->savedState[1] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);
            cLight->savedOl = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory); // spec 059: a recycled entry keeps it (only the savedState array is rebuilt)
        }
        cLight->instance = cInst; // GitHub #326: a recycled entry names the light it now holds, not the one it was made for
        cLight->next = ss->lights;
        ss->lights = cLight;
        memcpy(cLight->lightTags, ss->tags, sizeof(int) * numVertices);
        memcpy(cLight->savedState[1], ss->varying[VARIABLE_CL], sizeof(float) * 3 * numVertices);
        memcpy(cLight->savedOl, ss->varying[VARIABLE_OL], sizeof(float) * 3 * numVertices); // spec 059, FR-008
        cLight->distant = false; // spec 060: the end of illuminate; fresh and recycled entries alike
        cLight->cone = false;    // spec 041: an illuminate is never a cone
        jitSaveLightOutputs(cLight, cInst, ss, threadMemory);
        // Copy -L into savedState[0] (mirrors interpreter: mulvf(Lsave, L, -1))
        const float *L = ss->varying[VARIABLE_L];
        float *Ls = cLight->savedState[0];
        for (int i = 0; i < numVertices; ++i, L += 3, Ls += 3) {
            Ls[0] = -L[0];
            Ls[1] = -L[1];
            Ls[2] = -L[2];
        }
    }

    // Restore tags: mirror the endilluminate tag-decrement loop
    {
        int *t = tags;
        for (int i = 0; i < n; ++i, ++t) {
            if (*t) {
                (*t)--;
                if (*t == 0) {
                    ++(*numActive);
                    --(*numPassive);
                }
            }
        }
    }
}

// -----------------------------------------------------------------------
// CShadingContext::jitSolarBegin
// Mirrors SOLAR2EXPR_PRE for the JIT directional-light path.
// Sets L for each active vertex (libshader::solarVector, spec 060: the length rule for angle 0, the cone otherwise), then gates vertices
// where Ns·L > -costheta*|L| (back-facing relative to the light direction).
void CShadingContext::jitSolarBegin(const float *Nf, int sf, const float *thetaf, int st, int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->solarBegin(hookOperand(Nf, sf, tags, n), hookOperand(thetaf, st, tags, n));
        return;
    }

    // spec 060: L by the length rule and the cone precedence of solarCone.h (the angle is read per point), the same helper as the interpreter's
    const libshader::SolarWorld world = libshader::solarWorld(rendererWorldBmin(), rendererWorldBmax());

    float *L = ss->varying[VARIABLE_L];
    const float *Ns = ss->Ns;
    const float *costheta = ss->costheta;
    bool cone = false; // spec 041: a cone when any active point's solar is one (libshader::solarIsCone)

    for (int i = 0; i < n; ++i, ++tags, L += 3, Ns += 3, ++costheta) {
        if (*tags) {
            (*tags)++;
        }
        else {
            cone = cone || libshader::solarIsCone(Nf + sf * i, *(thetaf + st * i));
            libshader::solarVector(Nf + sf * i, *(thetaf + st * i), Ns, *costheta, world, L);
            const float lLen = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            const float dot = Ns[0] * L[0] + Ns[1] * L[1] + Ns[2] * L[2];
            if (dot > -(*costheta) * lLen) {
                (*tags)++;
                --(*numActive);
                ++(*numPassive);
            }
        }
    }
    ss->solarCone = cone; // spec 041
}

// -----------------------------------------------------------------------
// CShadingContext::jitSolar0Begin
// Mirrors SOLAR1EXPR_PRE for the JIT: solar() with no arguments.
// With the illumination hook active only solarBegin(NULL, NULL) is called.
// Otherwise a tagged vertex gets its tag incremented and an active one gets
// L = Ps; there is no culling and the counts do not change.
void CShadingContext::jitSolar0Begin(int *tags, int n, int *numActive, int * /*numPassive*/) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->solarBegin(nullptr, nullptr);
        return;
    }

    ss->solarCone = true; // spec 041: a bare solar() is a cone

    // spec 060: L is a cone of PI about the receiver's head-on direction, D_w long (solarCone.h); no culling, as before
    const libshader::SolarWorld world = libshader::solarWorld(rendererWorldBmin(), rendererWorldBmax());
    const float noNs[3] = {0.f, 0.f, 0.f};
    const float *Ns = ss->Ns;
    const float *costheta = ss->costheta;
    float *L = ss->varying[VARIABLE_L];

    for (int i = 0; i < n; ++i, ++tags, L += 3, Ns += 3) {
        if (*tags) {
            (*tags)++;
        }
        else {
            libshader::solarVector(nullptr, 0.f, costheta ? Ns : noNs, costheta ? costheta[i] : 0.f, world, L);
        }
    }
}

// -----------------------------------------------------------------------
// CShadingContext::jitSolarEnd
// Mirrors SOLAREND_PRE for the JIT directional-light path.
// Allocates/recycles a CShadedLight, saves -normalize(L) and Cl, restores tags.
void CShadingContext::jitSolarEnd(int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return;

    if (rendererIlluminationHook()) {
        if (!hookSkippedByIf(ss, *numActive))
            if (openrender::shading::IIlluminationHook *hook = illuminationHook())
                hook->solarEnd();
        return;
    }

    CProgrammableShaderInstance *cInst =
        static_cast<CProgrammableShaderInstance *>(ss->currentShaderInstance);
    const int numVertices = ss->numVertices;

    if (*numActive != 0) {
        CShadedLight *cLight = nullptr;
        const int numGlobals = cInst ? rslPayloadOf(*cInst->parent)->numGlobals : 0;

        if (ss->freeLights) {
            cLight = ss->freeLights;
            ss->freeLights = ss->freeLights->next;
            float **savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);
            savedState[0] = cLight->savedState[0];
            savedState[1] = cLight->savedState[1];
            cLight->savedState = savedState;
        }
        else {
            cLight = (CShadedLight *)ralloc(sizeof(CShadedLight), threadMemory);
            cLight->lightTags = (int *)ralloc(sizeof(int) * numVertices, threadMemory);
            cLight->savedState = (float **)ralloc((2 + numGlobals) * sizeof(float *), threadMemory);
            cLight->savedState[0] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);
            cLight->savedState[1] = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory);
            cLight->savedOl = (float *)ralloc(3 * sizeof(float) * numVertices, threadMemory); // spec 059: a recycled entry keeps it (only the savedState array is rebuilt)
        }
        cLight->instance = cInst; // GitHub #326: a recycled entry names the light it now holds, not the one it was made for
        cLight->next = ss->lights;
        ss->lights = cLight;
        memcpy(cLight->lightTags, ss->tags, sizeof(int) * numVertices);
        memcpy(cLight->savedState[1], ss->varying[VARIABLE_CL], sizeof(float) * 3 * numVertices);
        memcpy(cLight->savedOl, ss->varying[VARIABLE_OL], sizeof(float) * 3 * numVertices); // spec 059, FR-008
        cLight->distant = true; // spec 060: the end of solar; fresh and recycled entries alike
        cLight->cone = ss->solarCone; // spec 041: set by this block's begin; a recycled entry is written too
        jitSaveLightOutputs(cLight, cInst, ss, threadMemory);

        // Save -normalize(L) into savedState[0] for active vertices (mirrors SOLAREND_PRE)
        const float *L = ss->varying[VARIABLE_L];
        float *Ls = cLight->savedState[0];
        const int *lt = cLight->lightTags;
        for (int i = 0; i < numVertices; ++i, L += 3, Ls += 3, ++lt) {
            if (*lt == 0)
                libshader::solarSaveJit(L, Ls);
        }
    }

    // Restore tags
    {
        int *t = tags;
        for (int i = 0; i < n; ++i, ++t) {
            if (*t) {
                (*t)--;
                if (*t == 0) {
                    ++(*numActive);
                    --(*numPassive);
                }
            }
        }
    }
}

// -----------------------------------------------------------------------
// Internal helpers: apply / remove one light's per-vertex lightTags and
// copy L/Cl from savedState and Ol from savedOl into varying[VARIABLE_L/CL/OL].
// -----------------------------------------------------------------------
static void enterLight(CShadedLight *cLight,
                       int *tags,
                       int n,
                       int *numActive,
                       int *numPassive,
                       float **varying) {
    const int *lt = cLight->lightTags;
    for (int i = 0; i < n; ++i) {
        const int wasActive = (tags[i] == 0);
        tags[i] += lt[i];
        if (wasActive && tags[i]) {
            --(*numActive);
            ++(*numPassive);
        }
    }
    // Copy L and Cl only for newly-active vertices (tags[i] == 0 after update)
    float *L = varying[VARIABLE_L];
    float *Cl = varying[VARIABLE_CL];
    float *Ol = varying[VARIABLE_OL]; // spec 059 (FR-008): the light's Ol is copied in with its L and Cl
    const float *Ls = cLight->savedState[0];
    const float *Cls = cLight->savedState[1];
    const float *Ols = cLight->savedOl;
    for (int i = 0; i < n; ++i, L += 3, Cl += 3, Ol += 3, Ls += 3, Cls += 3, Ols += 3) {
        if (tags[i] == 0) {
            L[0] = Ls[0];
            L[1] = Ls[1];
            L[2] = Ls[2];
            Cl[0] = Cls[0];
            Cl[1] = Cls[1];
            Cl[2] = Cls[2];
            Ol[0] = Ols[0];
            Ol[1] = Ols[1];
            Ol[2] = Ols[2];
        }
    }
}

static void exitLight(CShadedLight *cLight,
                      int *tags,
                      int n,
                      int *numActive,
                      int *numPassive) {
    const int *lt = cLight->lightTags;
    for (int i = 0; i < n; ++i) {
        const int wasPassive = (tags[i] != 0);
        tags[i] -= lt[i];
        if (wasPassive && tags[i] == 0) {
            ++(*numActive);
            --(*numPassive);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitIlluminanceBegin
// Mirrors ILLUMINATION2EXPR_PRE for the JIT surface-shader path.
// Runs all lights, enters the first active light's conditional.
// Returns 1 if the body should execute, 0 if no lights to iterate.
int CShadingContext::jitIlluminanceBegin(
    const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, const char *const *category) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return 0;

    // The signed category id, built as CATEGORYLIGHT_PRE does (execute.cpp): a leading '-' inverts the match
    int saveCat = 0;
    if (category != nullptr && *category != nullptr && **category != '\0') {
        if (**category == '-')
            saveCat = -rendererGetGlobalID(*category + 1);
        else
            saveCat = rendererGetGlobalID(*category);
    }

    // Build costheta[i] = cos(angle[i]).  angle may be uniform (sa=0) or varying (sa=1).
    float *costheta = (float *)ralloc(n * sizeof(float), threadMemory);
    for (int i = 0; i < n; ++i)
        costheta[i] = cosf(*(angle + sa * i));

    // runLights expects stride-3 P and N arrays; broadcast if uniform.
    const float *lP = P, *lN = N;
    if (sp == 0) {
        float *bP = (float *)ralloc(n * 3 * sizeof(float), threadMemory);
        for (int i = 0; i < n; ++i) {
            bP[3 * i] = P[0];
            bP[3 * i + 1] = P[1];
            bP[3 * i + 2] = P[2];
        }
        lP = bP;
    }
    if (sn == 0) {
        float *bN = (float *)ralloc(n * 3 * sizeof(float), threadMemory);
        for (int i = 0; i < n; ++i) {
            bN[3 * i] = N[0];
            bN[3 * i + 1] = N[1];
            bN[3 * i + 2] = N[2];
        }
        lN = bN;
    }

    iterateLights(lP, lN, costheta, n, tags, *numActive, *numPassive, saveCat,
                  inShadow, ss->varying, ss->currentShaderInstance);

    // Advance through lights until one has active vertices.
    ss->currentLight = ss->lights;
    while (ss->currentLight) {
        enterLight(ss->currentLight, tags, n, numActive, numPassive, ss->varying);
        if (*numActive > 0)
            return 1;
        exitLight(ss->currentLight, tags, n, numActive, numPassive);
        ss->currentLight = ss->currentLight->next;
    }
    return 0;
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitIlluminanceNext
// Called at endilluminance. Exits the current light's conditional, advances
// to the next light and enters it. Returns 1 if the body should iterate
// again, 0 when all lights have been visited.
int CShadingContext::jitIlluminanceNext(
    int *tags, int n, int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss || !ss->currentLight)
        return 0;

    // Exit the current light's conditional.
    exitLight(ss->currentLight, tags, n, numActive, numPassive);
    ss->currentLight = ss->currentLight->next;

    // Advance until we find a light with active vertices (skipping empty ones).
    while (ss->currentLight) {
        enterLight(ss->currentLight, tags, n, numActive, numPassive, ss->varying);
        if (*numActive > 0)
            return 1;
        exitLight(ss->currentLight, tags, n, numActive, numPassive);
        ss->currentLight = ss->currentLight->next;
    }
    return 0;
}

///////////////////////////////////////////////////////////////////////
// CShadingContext::jitGatherBegin / jitGatherElse / jitGatherEnd
// JIT surface-shader wrappers for gather()/gatherElse/gatherEnd, delegating
// to the shared gatherSample/gatherElseFlip/gatherEndAdvance (defined below,
// shared verbatim with the .rslo interpreter's giOpcodes.h handling).
// tags/N/time are read from currentShadingState rather than threaded through
// the JIT call ABI, since gatherSample only ever needs the base pointer
// (currentShadingState->tags) and gatherElseFlip/gatherEndAdvance's internal
// tags++ walk starts fresh from that same base on every call.
//
// currentShadingState->currentGather must already be populated by
// op_gatherHeader (the GATHEREXPR allocation/PL-binding counterpart, not yet
// implemented) before jitGatherBegin fires; until then this returns 0.
int CShadingContext::jitGatherBegin(int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss || !ss->currentGather)
        return 0;

    return gatherSample(ss->currentGather, ss->tags, *numActive, *numPassive,
                        ss->varying[VARIABLE_N], ss->varying[VARIABLE_TIME])
               ? 1
               : 0;
}

int CShadingContext::jitGatherElse(int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss)
        return 0;

    int *tags = ss->tags;
    return gatherElseFlip(tags, *numActive, *numPassive) ? 1 : 0;
}

int CShadingContext::jitGatherEnd(int *numActive, int *numPassive) {
    CShadingState *ss = currentShadingState;
    if (!ss || !ss->currentGather)
        return 0;

    int *tags = ss->tags;
    return gatherEndAdvance(ss->currentGather, tags, *numActive, *numPassive) ? 1 : 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	shaderName
// Description			:	Get the name of the shader
// Return Value			:	-
// Comments				:
const char *CShadingContext::shaderName() {
    assert(currentShadingState->currentShaderInstance != NULL);

    return currentShadingState->currentShaderInstance->getName();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	shaderName
// Description			:	Get the name of a particular shader
// Return Value			:	-
// Comments				:
const char *CShadingContext::shaderName(const char *type) {
    using namespace openrender::shading;

    // The source a type names; any other type has no shader bound
    MessageSource source;
    ShaderHandle light;
    if (strcmp(type, "surface") == 0)
        source = MessageSource::Surface;
    else if (strcmp(type, "displacement") == 0)
        source = MessageSource::Displacement;
    else if (strcmp(type, "atmosphere") == 0)
        source = MessageSource::Atmosphere;
    else if (strcmp(type, "interior") == 0)
        source = MessageSource::Interior;
    else if (strcmp(type, "exterior") == 0)
        source = MessageSource::Exterior;
    else if (strcmp(type, "lightsource") == 0) {
        // The light being iterated; none outside a light loop
        if (currentShadingState->currentLight == NULL)
            return "";
        source = MessageSource::Light;
        light = shaderHandle(currentShadingState->currentLight->instance);
    }
    else
        return "";

    // Asked through the services (spec 033, FR-013). No object (the imager) or no shader in the slot: not found, "" (F2, FR-027).
    // Services that do not answer (none installed, or a double without getShaderName): "" with one warning (P-Q4)
    CRendererServices *svc = currentShadingState->services;
    ShaderNameAnswer answer;
    if (svc != nullptr)
        answer = svc->getShaderName(ShaderNameRequest{source, objectHandle(), light});

    if (answer.status == EQueryStatus::Found && answer.name != nullptr)
        return answer.name;

    if (answer.status == EQueryStatus::Unavailable) {
        static std::atomic<bool> s_warnedUnavailable{false};
        if (!s_warnedUnavailable.exchange(true))
            warning(CODE_NOTSTARTED, "renderer services do not provide shadername(): shadername(\"%s\") returns \"\"\n", type);
    }
    return "";
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	findCoordinateSystem
// Description			:	Locate a coordinate system
// Return Value			:	-
// Comments				:	Sometimes we just don't care about what system it is
void CShadingContext::findCoordinateSystem(const char *name, const float *&from, const float *&to) {
    ECoordinateSystem dummy;

    findCoordinateSystem(name, from, to, dummy);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	findCoordinateSystem
// Description			:	Locate a coordinate system
// Return Value			:	-
// Comments				:
void CShadingContext::findCoordinateSystem(const char *name, const float *&from, const float *&to, ECoordinateSystem &cSystem) {
    findCoordinateSystem(name, from, to, cSystem, nullptr);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Method				:	findCoordinateSystem
// Description			:	Locate a coordinate system and, with a cursor, how it moves over the shutter (GitHub #278)
// Return Value			:	-
// Comments				:	from and to are the shutter-open key, as always. When the renderer answers a second key and the points have
//							times, cursor->moving is set and cursor->from(i) and cursor->to(i) are the matrices at vertex i's time
void CShadingContext::findCoordinateSystem(const char *name, const float *&from, const float *&to, ECoordinateSystem &cSystem, CSpaceCursor *cursor) {
    using namespace openrender::shading;

    if (cursor != nullptr)
        cursor->moving = false;

    // One "service unavailable" warning per process for this kind of lookup (the pattern of serviceLookup.cpp);
    // the per-lookup "Unknown coordinate system" warning below stays
    static std::atomic<bool> s_warnedUnavailable{false};

    CRendererServices *svc = currentShadingState->services;
    MatrixAnswer answer;
    if (svc != nullptr) {
        const MatrixRequest request{name,
                                    objectHandle(),
                                    shaderHandle(currentShadingState->currentShaderInstance),
                                    shaderHandle(currentShadingState->currentLightInstance),
                                    0.0f,
                                    EMatrixPhase::Shade,
                                    cursor != nullptr ? cursor->keyScratch : nullptr};
        answer = svc->getMatrix(request);
    }

    if ((svc == nullptr || answer.status == EQueryStatus::Unavailable) && !s_warnedUnavailable.exchange(true))
        warning(CODE_NOTSTARTED, "renderer services do not provide coordinate systems: getMatrix() lookup of \"%s\" returns not found\n", name);

    switch (answer.status) {
        case EQueryStatus::Found:
            cSystem = answer.kind;
            switch (cSystem) {
                case COORDINATE_OBJECT:
                case COORDINATE_CAMERA:
                case COORDINATE_WORLD:
                case COORDINATE_SHADER:
                case COORDINATE_LIGHT:
                case COORDINATE_NDC:
                case COORDINATE_RASTER:
                case COORDINATE_SCREEN:
                case COORDINATE_CURRENT:
                case COLOR_RGB:
                case COLOR_HSL:
                case COLOR_HSV:
                case COLOR_XYZ:
                case COLOR_CIE:
                case COLOR_YIQ:
                case COLOR_XYY:
                case COORDINATE_CUSTOM:
                    // The matrices are the renderer's (from/to for the colour names are as it returned them)
                    from = answer.from;
                    to = answer.to;
                    if (cursor != nullptr) {
                        cursor->from0 = answer.from;
                        cursor->to0 = answer.to;
                        cursor->from1 = answer.from1;
                        cursor->to1 = answer.to1;
                        cursor->fraction = currentShadingState->shutterFraction;
                        cursor->moving = answer.from1 != nullptr && answer.to1 != nullptr && cursor->fraction != nullptr;
                    }
                    return;
                default:
                    break;
            }
            warning(CODE_BUG, "Unknown coordinate system: %s\n", name);
            from = identityMatrix;
            to = identityMatrix;
            return;
        case EQueryStatus::NoObject:
            cSystem = COORDINATE_OBJECT;
            error(CODE_SYSTEM, "Object system reference without an object\n");
            from = identityMatrix;
            to = identityMatrix;
            return;
        default: // NotFound, Unavailable, and no services
            // An unknown name is the identity for a point and rgb for a colour: the caller's cSystem must never be left unset (GitHub #562)
            cSystem = COLOR_RGB;
            warning(CODE_BUG, "Unknown coordinate system: %s\n", name);
            from = identityMatrix;
            to = identityMatrix;
            return;
    }
}

// =========================================================================
// Layer G — JIT wrappers for derivative / geometric / texture built-ins
// =========================================================================

// Local stride-indexed access — mirrors the IDX macro in rslOps.cpp.
#define JIT_IDX(base, str, i) ((base) + (str) * (i))

void CShadingContext::jitDuFloat(float *dst, const float *src, int /*n*/) {
    noteExplicitDerivative();
    duFloat(dst, src);
}

void CShadingContext::jitDvFloat(float *dst, const float *src, int /*n*/) {
    noteExplicitDerivative();
    dvFloat(dst, src);
}

void CShadingContext::jitDuVector(float *dst, const float *src, int /*n*/) {
    noteExplicitDerivative();
    duVector(dst, src);
}

void CShadingContext::jitDvVector(float *dst, const float *src, int /*n*/) {
    noteExplicitDerivative();
    dvVector(dst, src);
}

void CShadingContext::jitArea(float *dst, int sd, const float *P, int n, const int *tags) {
    float *dPdu_buf = (float *)ralloc(n * 6 * sizeof(float), threadMemory);
    float *dPdv_buf = dPdu_buf + n * 3;
    duVector(dPdu_buf, P);
    dvVector(dPdv_buf, P);

    const float *du = (const float *)currentShadingState->varying[VARIABLE_DU];
    const float *dv = (const float *)currentShadingState->varying[VARIABLE_DV];
    for (int i = 0; i < n; ++i) {
        if (!tags || !tags[i]) {
            float dpdu[3], dpdv[3];
            mulvf(dpdu, dPdu_buf + 3 * i, du[i]);
            mulvf(dpdv, dPdv_buf + 3 * i, dv[i]);
            float tmp[3];
            crossvv(tmp, dpdu, dpdv);
            float len = lengthv(tmp);
            JIT_IDX(dst, sd, i)
            [0] = (len < C_EPSILON) ? C_EPSILON : len;
        }
    }
}

void CShadingContext::jitCalculateNormal(float *dst, int sd, const float *P, int n, const int *tags) {
    float *dPdu_buf = (float *)ralloc(n * 6 * sizeof(float), threadMemory);
    float *dPdv_buf = dPdu_buf + n * 3;
    duVector(dPdu_buf, P);
    dvVector(dPdv_buf, P);

    const float mult = (currentShadingState && currentShadingState->currentAttributes &&
                        (currentShadingState->currentAttributes->flags & ATTRIBUTES_FLAGS_INSIDE))
                           ? -1.f
                           : 1.f;
    for (int i = 0; i < n; ++i) {
        if (!tags || !tags[i]) {
            float *r = JIT_IDX(dst, sd, i);
            crossvv(r, dPdu_buf + 3 * i, dPdv_buf + 3 * i);
            mulvf(r, mult);
        }
    }
}

void CShadingContext::jitDepth(float *dst, int sd, const float *P, int sp, int n, const int *tags) {
    const float cmin = rendererClipMin();
    const float cmax = rendererClipMax();
    const float range = (cmax > cmin) ? (cmax - cmin) : 1.f;
    for (int i = 0; i < n; ++i) {
        if (!tags || !tags[i]) {
            JIT_IDX(dst, sd, i)
            [0] = (JIT_IDX(P, sp, i)[2] - cmin) / range;
        }
    }
}

void CShadingContext::jitFindCoordinateSystem(const char *name, const float *&from, const float *&to, ECoordinateSystem &type, CSpaceCursor *cursor) {
    from = nullptr;
    to = nullptr;
    findCoordinateSystem(name, from, to, type, cursor);
}

// =========================================================================
// Optional parameter lists under the JIT (GitHub #55): plBegin()/plReady()
// (execute.cpp) with the bytecode operand fetch replaced by the call site's
// TJitParamList. The pair index stands in for the operand index: bind() stores
// it in the binding (or in a channel's channelIndex[]), and it indexes
// pl.values[] here.
// =========================================================================
template <class T>
T *CShadingContext::jitParameterList(const TJitParamList &pl, uint32_t callSite) {
    CShaderInstance *instance = currentShadingState->currentShaderInstance;
    // A JIT call site has no TCode: the key is the call-site ordinal, offset
    // so that it is never null, and the lookup's own type (two lookups of
    // different builtins never share a call site, but the type check keeps a
    // cast from ever going wrong)
    const void *code = (const void *)((uintptr_t)callSite + 1);
    const uintptr_t hashKey = ((uintptr_t)instance / sizeof(void *) + callSite) & (PL_HASH_SIZE - 1);

    T *lookup = nullptr;
    CPLLookup *prev = nullptr;
    for (CPLLookup *current = jitPlHash[hashKey]; current != nullptr; prev = current, current = current->next) {
        if (current->instance == instance && current->code == code && typeid(*current) == typeid(T)) {
            lookup = static_cast<T *>(current);
            if (prev != nullptr) {
                prev->next = current->next;
                current->next = jitPlHash[hashKey];
                jitPlHash[hashKey] = current;
            }
            break;
        }
    }

    if (lookup == nullptr) {
        const int num = pl.numPairs > 0 ? pl.numPairs : 1;
        CPLLookup::TParamBinding *uniforms = (CPLLookup::TParamBinding *)ralloc(num * 2 * sizeof(CPLLookup::TParamBinding), threadMemory);
        CPLLookup::TParamBinding *varyings = uniforms + num;

        lookup = new T;
        lookup->instance = instance;
        lookup->code = code;
        lookup->uniforms = uniforms;
        lookup->varyings = varyings;
        lookup->next = jitPlHash[hashKey];
        jitPlHash[hashKey] = lookup;

        // Ask the lookup to find each variable. As in plBegin(), data is the
        // value of a uniform parameter and NULL for a varying one.
        for (int i = 0; i < pl.numPairs; ++i) {
            int opIndex = i;
            void *data = pl.isVarying[i] ? NULL : pl.values[i];
            lookup->bind(pl.names[i], opIndex, pl.steps[i], data, instance);
        }

        // The final memory for the bound variables
        lookup->uniforms = new CPLLookup::TParamBinding[lookup->numUniforms + lookup->numVaryings];
        lookup->varyings = lookup->uniforms + lookup->numUniforms;
        memcpy(lookup->uniforms, uniforms, lookup->numUniforms * sizeof(CPLLookup::TParamBinding));
        memcpy(lookup->varyings, varyings, lookup->numVaryings * sizeof(CPLLookup::TParamBinding));
    }

    CShadingScratch *scratch = &(currentShadingState->scratch);
    // With no object (FR-027) the lookups take the attribute defaults: a null attribute set is valid for init()
    lookup->init(scratch, objectAttributes());

    const CPLLookup::TParamBinding *cBinding = lookup->uniforms;
    for (int var = 0; var < lookup->numUniforms; ++var, ++cBinding)
        memcpy((char *)scratch + cBinding->dest, pl.values[cBinding->opIndex], cBinding->step);

    lookup->postBind(scratch);
    return lookup;
}

void CShadingContext::jitParameterListReady(const CPLLookup *lookup, const TJitParamList &pl, int vertex) {
    CShadingScratch *scratch = &(currentShadingState->scratch);
    const CPLLookup::TParamBinding *cBinding = lookup->varyings;
    for (int var = 0; var < lookup->numVaryings; ++var, ++cBinding)
        memcpy((char *)scratch + cBinding->dest, (const char *)pl.values[cBinding->opIndex] + (size_t)vertex * cBinding->step, cBinding->step);
}

// =========================================================================
// texture(), environment() and shadow() under the JIT (spec 027, FR-010, FR-022):
// the interpreter's own sequence (TEXTURE*EXPR, ENVIRONMENTEXPR, SHADOWEXPR in
// shaderFunctions.h) over the call site's TJitParamList -- the list bound once per
// (instance, call site) by jitParameterList(), the varying values copied per vertex by
// jitParameterListReady(), the footprint from the helpers the interpreter's macros call
// (textureCalls.h), then the textureCalls sequence (options from the scratch, the
// texture system's lookup, the draw cursor written back).
// =========================================================================
void CShadingContext::jitTexture(float *dst, int sd, const char *name, bool color, int channel, int numCoords, const float *const *coords,
                                 const int *strides, int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    if (!name)
        return;
    CTextureLookup *lookup = jitParameterList<CTextureLookup>(pl, callSite);
    CShadingScratch *scratch = &(currentShadingState->scratch);

    // The texture, fetched once per call site as the interpreter does
    TextureHandle *tex = lookup->map;
    if (tex == nullptr)
        lookup->map = tex = libshader::textureHandle(this, name, ETextureKind::Texture, "texture");
    CTextureSystem *texSys = libshader::textureSystemOf(this);
    TexturePerthread *texPt = texSys ? texSys->perthread(thread) : nullptr;

    const int numVertices = currentShadingState->numVertices;
    const float *const *varying = currentShadingState->varying;
    const float *du = varying[VARIABLE_DU];
    const float *dv = varying[VARIABLE_DV];
    const float swidth = (scratch->textureParams.width == 0 ? scratch->textureParams.swidth : scratch->textureParams.width);
    const float twidth = (scratch->textureParams.width == 0 ? scratch->textureParams.twidth : scratch->textureParams.width);
    scratch->textureParams.filter = lookup->filter;

    // The grid derivatives of the two coordinates (the eight-coordinate form carries its own corners)
    float *dsdu = nullptr, *dsdv = nullptr, *dtdu = nullptr, *dtdv = nullptr;
    if (numCoords == 2) {
        dsdu = (float *)ralloc(numVertices * 4 * sizeof(float), threadMemory);
        dsdv = dsdu + numVertices;
        dtdu = dsdv + numVertices;
        dtdv = dtdu + numVertices;
        // A uniform coordinate has no spatial derivative (and no array to differentiate)
        if (strides[0] != 0) {
            duFloat(dsdu, coords[0]);
            dvFloat(dsdv, coords[0]);
        }
        else {
            memset(dsdu, 0, 2 * numVertices * sizeof(float));
        }
        if (strides[1] != 0) {
            duFloat(dtdu, coords[1]);
            dvFloat(dtdv, coords[1]);
        }
        else {
            memset(dtdu, 0, 2 * numVertices * sizeof(float));
        }
    }

    uint32_t *drawCounts = drawCounters(callSite);
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        jitParameterListReady(lookup, pl, i);

        float cs[4], ct[4];
        if (numCoords == 2) {
            libshader::textureCorners(cs, ct, JIT_IDX(coords[0], strides[0], i)[0], JIT_IDX(coords[1], strides[1], i)[0], dsdu[i], dsdv[i], dtdu[i],
                                      dtdv[i], du[i], dv[i], swidth, twidth);
        }
        else {
            for (int k = 0; k < 4; ++k) {
                cs[k] = JIT_IDX(coords[2 * k], strides[2 * k], i)[0];
                ct[k] = JIT_IDX(coords[2 * k + 1], strides[2 * k + 1], i)[0];
            }
        }

        bindDraws(i, drawCounts, callSite, 1);
        TextureOpt opt = textureOptions();
        vector tmp;
        if (tex)
            texSys->texture(tex, opt, texPt, cs, ct, tmp);
        else
            initv(tmp, opt.fill);
        commitTextureDraws(opt);

        float *res = JIT_IDX(dst, sd, i);
        if (color)
            movvv(res, tmp);
        else // the two-coordinate float form takes the channel operand, the eight-coordinate one channel 0
            res[0] = tmp[numCoords == 2 ? (channel & 3) : 0];
    }
}

void CShadingContext::jitEnvironment(float *dst, int sd, const char *name, bool color, bool shadow, const float *D, int sD, int n, const int *tags,
                                     const TJitParamList &pl, uint32_t callSite) {
    if (!name)
        return;
    // shadow() has its own list (spec 060): "sblur", "tblur", and a "bias" that is the map's depth bias and never a traced ray's
    CEnvironmentLookup *lookup = shadow ? static_cast<CEnvironmentLookup *>(jitParameterList<CShadowLookup>(pl, callSite)) : jitParameterList<CEnvironmentLookup>(pl, callSite);
    CShadingScratch *scratch = &(currentShadingState->scratch);

    // Traced when it names "raytrace" or this shader's own kind, decided by the name alone as the interpreter does
    const bool traced = (strcmp(name, "raytrace") == 0) || (strcmp(name, shadow ? "shadow" : "reflection") == 0);
    if (traced && shadow && strcmp(name, "shadow") == 0)
        libshader::warnDeprecatedShadowName(currentShadingState); // the old name still traces (spec 060, FR-019)
    TextureHandle *tex = nullptr;
    CTextureSystem *texSys = nullptr;
    TexturePerthread *texPt = nullptr;
    if (!traced) {
        tex = lookup->map;
        if (tex == nullptr)
            lookup->map = tex = libshader::textureHandle(this, name, ETextureKind::Environment, shadow ? "shadow" : "environment");
        texSys = libshader::textureSystemOf(this);
        texPt = texSys ? texSys->perthread(thread) : nullptr;
    }

    const int numVertices = currentShadingState->numVertices;
    const int numRealVertices = currentShadingState->numRealVertices;
    const float *const *varying = currentShadingState->varying;
    const float *P = varying[VARIABLE_P];
    const float *N = varying[VARIABLE_N];
    const float *dPdu = varying[VARIABLE_DPDU];
    const float *dPdv = varying[VARIABLE_DPDV];
    const float *du = varying[VARIABLE_DU];
    const float *dv = varying[VARIABLE_DV];
    const float *time = varying[VARIABLE_TIME];
    const float swidth = (scratch->textureParams.width == 0 ? scratch->textureParams.swidth : scratch->textureParams.width);
    const float twidth = (scratch->textureParams.width == 0 ? scratch->textureParams.twidth : scratch->textureParams.width);
    scratch->textureParams.filter = lookup->filter;

    // The grid derivatives of the direction (or point). A uniform one has none.
    float *dDdu = (float *)ralloc(numVertices * 6 * sizeof(float), threadMemory);
    float *dDdv = dDdu + numVertices * 3;
    if (sD != 0) {
        duVector(dDdu, D);
        dvVector(dDdv, D);
    }
    else {
        memset(dDdu, 0, numVertices * 6 * sizeof(float));
    }

    // A traced shadow() takes its far end from the light it is called under (spec 060, libshader::shadowEndpoints): the light's own position seen from a
    // light (Ps - L) and from a surface's or volume's illuminance pass (Ps + L, Ps + L * D_w for a distant light), the grid derivatives of that far end for
    // the footprint. With no light to trace toward it answers 0 and builds no ray, reads no L (GitHub #236)
    CTraceLocation *raysBase = nullptr;
    CTraceLocation *rays = nullptr;
    int numRays = 0;
    float *shadowFar = nullptr, *shadowDPdu = nullptr, *shadowDPdv = nullptr;
    if (traced && shadow) {
        float *tmp = (float *)ralloc(numVertices * sizeof(float) * 9, threadMemory);
        shadowFar = tmp;
        shadowDPdu = tmp + numVertices * 3;
        shadowDPdv = shadowDPdu + numVertices * 3;
        const libshader::GridDerivative gridDu{[](void *context, float *dest, const float *src) { static_cast<CShadingContext *>(context)->duVector(dest, src); }, this};
        const libshader::GridDerivative gridDv{[](void *context, float *dest, const float *src) { static_cast<CShadingContext *>(context)->dvVector(dest, src); }, this};
        if (libshader::shadowEndpoints(currentShadingState, libshader::worldDiagonal(rendererWorldBmin(), rendererWorldBmax()), shadowFar, shadowDPdu, shadowDPdv, gridDu, gridDv) ==
            libshader::ShadowSide::None) {
            for (int v = 0; v < numRealVertices; ++v) {
                if (tags && tags[v])
                    continue;
                float *res = JIT_IDX(dst, sd, v);
                res[0] = 0.0f;
                if (color)
                    res[1] = res[2] = 0.0f;
            }
            return;
        }
    }
    if (traced)
        raysBase = rays = (CTraceLocation *)ralloc(numVertices * sizeof(CTraceLocation), threadMemory);

    uint32_t *drawCounts = drawCounters(callSite);
    for (int v = 0; v < numRealVertices; ++v) {
        if (tags && tags[v])
            continue;
        jitParameterListReady(lookup, pl, v);
        const float *d = JIT_IDX(D, sD, v);
        float *res = JIT_IDX(dst, sd, v);

        if (traced) {
            rays->res = res;
            if (shadow) {
                movvv(rays->P, d);
                initv(rays->N, 0, 0, 0); // Ps need not lie on the shaded surface: no origin guard
                // The side normal: the snapshot taken before the lights ran inside a light loop, else the surface's N (research R7)
                movvv(rays->sideN, (currentShadingState->lightSideN != nullptr ? currentShadingState->lightSideN : varying[VARIABLE_N]) + v * 3);
                mulvf(rays->dPdu, dDdu + v * 3, du[v] * swidth);
                mulvf(rays->dPdv, dDdv + v * 3, dv[v] * twidth);
                movvv(rays->D, shadowFar + v * 3);
                mulvf(rays->dDdu, shadowDPdu + v * 3, du[v] * swidth);
                mulvf(rays->dDdv, shadowDPdv + v * 3, dv[v] * twidth);
            }
            else {
                movvv(rays->D, d);
                mulvf(rays->dDdu, dDdu + v * 3, du[v] * swidth);
                mulvf(rays->dDdv, dDdv + v * 3, dv[v] * twidth);
                movvv(rays->P, P + v * 3);
                movvv(rays->N, N + v * 3);
                movvv(rays->sideN, N + v * 3);
                mulvf(rays->dPdu, dPdu + v * 3, du[v] * swidth);
                mulvf(rays->dPdv, dPdv + v * 3, dv[v] * twidth);
            }
            rays->coneAngle = (scratch->textureParams.blur > scratch->traceParams.coneAngle) ? scratch->textureParams.blur : scratch->traceParams.coneAngle;
            rays->numSamples = (int)scratch->traceParams.samples;
            rays->bias = scratch->traceParams.bias;
            rays->sampleBase = scratch->traceParams.sampleBase;
            rays->maxDist = scratch->traceParams.maxDist;
            rays->time = time[v];
            bindLocationDraws(rays, v, drawCounts, callSite);
            ++rays;
            ++numRays;
        }
        else {
            vector D0, D1, D2, D3;
            libshader::environmentCorners(D0, D1, D2, D3, d, dDdu + v * 3, dDdv + v * 3, du[v], dv[v], swidth, twidth);
            bindDraws(v, drawCounts, callSite, 1);
            TextureOpt opt = textureOptions();
            vector color3;
            if (tex)
                texSys->environment(tex, opt, texPt, D0, D1, D2, D3, color3);
            else
                initv(color3, opt.fill);
            commitTextureDraws(opt);
            if (color)
                movvv(res, color3);
            else
                res[0] = shadow ? (color3[0] + color3[1] + color3[2]) / 3.0f : color3[0];
        }
    }

    if (traced && numRays > 0) {
        rays = raysBase;
        if (shadow)
            traceTransmission(numRays, rays, FALSE);
        else
            traceReflection(numRays, rays, FALSE);
        for (int i = 0; i < numRays; ++i, ++rays) {
            if (shadow) {
                if (color) {
                    rays->res[0] = 1 - rays->C[0];
                    rays->res[1] = 1 - rays->C[1];
                    rays->res[2] = 1 - rays->C[2];
                }
                else {
                    *(rays->res) = 1 - (rays->C[0] + rays->C[1] + rays->C[2]) / 3.0f;
                }
            }
            else if (color) {
                movvv(rays->res, rays->C);
            }
            else {
                *(rays->res) = (rays->C[0] + rays->C[1] + rays->C[2]) / 3.0f;
            }
        }
    }

    // The derivative-offset tail repeats each real vertex's result, as for the trace builtins
    if (n > numRealVertices) {
        const int comps = color ? 3 : 1;
        for (int i = 0; i < numRealVertices; ++i) {
            const float *src = JIT_IDX(dst, sd, i);
            float *tailDu = JIT_IDX(dst, sd, numRealVertices + i);
            float *tailDv = JIT_IDX(dst, sd, 2 * numRealVertices + i);
            for (int k = 0; k < comps; ++k) {
                tailDu[k] = src[k];
                tailDv[k] = src[k];
            }
        }
    }
}

// shadow() with four points under the JIT (spec 060, FR-017, decision 4): the interpreter's SHADOWEXPR4 (shaderFunctions.h) over the call site's TJitParamList. A
// map takes the four points as the lookup's corners; a traced call starts at their centroid, with the extent of the points as its origin footprint, and takes its
// far end, the far end's footprint and the side from the same libshader::shadowEndpoints as the one-point form, so a call outside every light answers 0 here too.
void CShadingContext::jitShadow4(float *dst, int sd, const char *name, bool color, const float *const *P4, const int *sP4, int n, const int *tags, const TJitParamList &pl,
                                 uint32_t callSite) {
    if (!name)
        return;
    CShadowLookup *lookup = jitParameterList<CShadowLookup>(pl, callSite);
    CShadingScratch *scratch = &(currentShadingState->scratch);

    const bool traced = (strcmp(name, "raytrace") == 0) || (strcmp(name, "shadow") == 0);
    if (traced && strcmp(name, "shadow") == 0)
        libshader::warnDeprecatedShadowName(currentShadingState);
    TextureHandle *tex = nullptr;
    CTextureSystem *texSys = nullptr;
    TexturePerthread *texPt = nullptr;
    if (!traced) {
        tex = lookup->map;
        if (tex == nullptr)
            lookup->map = tex = libshader::textureHandle(this, name, ETextureKind::Environment, "shadow");
        texSys = libshader::textureSystemOf(this);
        texPt = texSys ? texSys->perthread(thread) : nullptr;
    }

    const int numVertices = currentShadingState->numVertices;
    const int numRealVertices = currentShadingState->numRealVertices;
    const float *const *varying = currentShadingState->varying;
    const float *du = varying[VARIABLE_DU];
    const float *dv = varying[VARIABLE_DV];
    const float *time = varying[VARIABLE_TIME];
    const float swidth = (scratch->textureParams.width == 0 ? scratch->textureParams.swidth : scratch->textureParams.width);
    const float twidth = (scratch->textureParams.width == 0 ? scratch->textureParams.twidth : scratch->textureParams.width);
    scratch->textureParams.filter = lookup->filter;

    CTraceLocation *raysBase = nullptr;
    CTraceLocation *rays = nullptr;
    int numRays = 0;
    float *shadowFar = nullptr, *shadowDPdu = nullptr, *shadowDPdv = nullptr;
    if (traced) {
        float *tmp = (float *)ralloc(numVertices * sizeof(float) * 9, threadMemory);
        shadowFar = tmp;
        shadowDPdu = tmp + numVertices * 3;
        shadowDPdv = shadowDPdu + numVertices * 3;
        const libshader::GridDerivative gridDu{[](void *context, float *dest, const float *src) { static_cast<CShadingContext *>(context)->duVector(dest, src); }, this};
        const libshader::GridDerivative gridDv{[](void *context, float *dest, const float *src) { static_cast<CShadingContext *>(context)->dvVector(dest, src); }, this};
        if (libshader::shadowEndpoints(currentShadingState, libshader::worldDiagonal(rendererWorldBmin(), rendererWorldBmax()), shadowFar, shadowDPdu, shadowDPdv, gridDu, gridDv) ==
            libshader::ShadowSide::None) {
            for (int v = 0; v < numRealVertices; ++v) {
                if (tags && tags[v])
                    continue;
                float *res = JIT_IDX(dst, sd, v);
                res[0] = 0.0f;
                if (color)
                    res[1] = res[2] = 0.0f;
            }
            return;
        }
        raysBase = rays = (CTraceLocation *)ralloc(numVertices * sizeof(CTraceLocation), threadMemory);
    }

    uint32_t *drawCounts = drawCounters(callSite);
    for (int v = 0; v < numRealVertices; ++v) {
        if (tags && tags[v])
            continue;
        jitParameterListReady(lookup, pl, v);
        const float *p0 = JIT_IDX(P4[0], sP4[0], v);
        const float *p1 = JIT_IDX(P4[1], sP4[1], v);
        const float *p2 = JIT_IDX(P4[2], sP4[2], v);
        const float *p3 = JIT_IDX(P4[3], sP4[3], v);
        float *res = JIT_IDX(dst, sd, v);

        if (traced) {
            vector ex1, ex2;
            rays->res = res;
            // The origin is the centroid of the four points, and the origin footprint is their extent (the points carry it: no du or dv)
            addvv(rays->P, p0, p1);
            addvv(rays->P, p2);
            addvv(rays->P, p3);
            mulvf(rays->P, 0.25f);
            initv(rays->N, 0, 0, 0); // Ps need not lie on the shaded surface: no origin guard
            movvv(rays->sideN, (currentShadingState->lightSideN != nullptr ? currentShadingState->lightSideN : varying[VARIABLE_N]) + v * 3);
            subvv(ex1, p1, p0);
            subvv(ex2, p3, p2);
            addvv(ex1, ex2);
            mulvf(rays->dPdu, ex1, 0.5f * swidth);
            subvv(ex1, p2, p0);
            subvv(ex2, p3, p1);
            addvv(ex1, ex2);
            mulvf(rays->dPdv, ex1, 0.5f * twidth);
            movvv(rays->D, shadowFar + v * 3);
            mulvf(rays->dDdu, shadowDPdu + v * 3, du[v] * swidth);
            mulvf(rays->dDdv, shadowDPdv + v * 3, dv[v] * twidth);
            rays->coneAngle = (scratch->textureParams.blur > scratch->traceParams.coneAngle) ? scratch->textureParams.blur : scratch->traceParams.coneAngle;
            rays->numSamples = (int)scratch->traceParams.samples;
            rays->bias = scratch->traceParams.bias;
            rays->sampleBase = scratch->traceParams.sampleBase;
            rays->maxDist = scratch->traceParams.maxDist;
            rays->time = time[v];
            bindLocationDraws(rays, v, drawCounts, callSite);
            ++rays;
            ++numRays;
        }
        else {
            bindDraws(v, drawCounts, callSite, 1);
            TextureOpt opt = textureOptions();
            vector color3;
            if (tex)
                texSys->environment(tex, opt, texPt, p0, p1, p2, p3, color3);
            else
                initv(color3, opt.fill);
            commitTextureDraws(opt);
            if (color)
                movvv(res, color3);
            else
                res[0] = (color3[0] + color3[1] + color3[2]) / 3.0f;
        }
    }

    if (traced && numRays > 0) {
        rays = raysBase;
        traceTransmission(numRays, rays, FALSE);
        for (int i = 0; i < numRays; ++i, ++rays) {
            if (color) {
                rays->res[0] = 1 - rays->C[0];
                rays->res[1] = 1 - rays->C[1];
                rays->res[2] = 1 - rays->C[2];
            }
            else {
                *(rays->res) = 1 - (rays->C[0] + rays->C[1] + rays->C[2]) / 3.0f;
            }
        }
    }

    // The derivative-offset tail repeats each real vertex's result, as for the other lookups
    if (n > numRealVertices) {
        const int comps = color ? 3 : 1;
        for (int i = 0; i < numRealVertices; ++i) {
            const float *src = JIT_IDX(dst, sd, i);
            float *tailDu = JIT_IDX(dst, sd, numRealVertices + i);
            float *tailDv = JIT_IDX(dst, sd, 2 * numRealVertices + i);
            for (int k = 0; k < comps; ++k) {
                tailDu[k] = src[k];
                tailDv[k] = src[k];
            }
        }
    }
}

// =========================================================================
// visibility()/transmission()/trace() (spec 017-jit-builtin-function-coverage,
// US1) -- byte-faithful transcription of TRANSMISSIONEXPR_PRE/TRANSMISSIONEXPR/
// TRANSMISSIONEXPR_UPDATE (giFunctions.h), the first JIT code to construct and
// consume a real CTraceLocation ray batch. Shared by all four entry points
// below via jitTraceBatch(); only the *_POST unpacking (VISIBILITYEXPR_POST/
// TRANSMISSIONEXPR_POST/TRACE2EXPR_POST/TRACEEXPR_POST) differs per call form.
//
// The optional parameter list goes through CTraceLookup exactly as
// TRANSMISSIONEXPR_PRE's plBegin() takes it (jitParameterList(), GitHub #55):
// "samples", "samplecone", "bias", "sampleBase" (CTraceLookup's spelling),
// "maxdist" and "label", over CTraceLookup::init()'s defaults. Before #55 the
// JIT ignored the list and hardcoded one coneless sample, and left the
// scratch's ray label as the previous lookup had set it.
//
// Loop bound is currentShadingState->numRealVertices, not n: these are
// stochastic (RNG-jittered sampleBase, BVH traversal) operations, so the
// interpreter traces once per real shading point only, then replicates that
// single result into the two derivative-offset destination positions for
// that same point (never re-traces at the perturbed positions) -- see D1.
void CShadingContext::jitTraceBatch(float *dst, int sd, const float *P, int sP,
                                    const float *D, int sD, const float *du, const float *dv,
                                    const float *Nrm, const float *time, int n, const int *tags,
                                    const TJitParamList &pl, int probeOnly, bool isReflection, uint32_t callSite) {
    const int numRealVertices = currentShadingState->numRealVertices;
    if (numRealVertices <= 0)
        return;

    // TRANSMISSIONEXPR_PRE's plBegin(CTraceLookup, 3): the defaults, the
    // parameter list over them, and the ray label traceTransmission()/
    // traceReflection() read from the scratch (GitHub #55)
    const CTraceLookup *lookup = jitParameterList<CTraceLookup>(pl, callSite);
    const CShadingScratch *scratch = &(currentShadingState->scratch);

    // duVector/dvVector operate over the full currentShadingState->numVertices
    // (== n here), matching TRANSMISSIONEXPR_PRE's own ralloc(numVertices*12*...)
    // sizing -- the derivative-offset tail of these scratch buffers is simply
    // never read by the loop below, which stops at numRealVertices.
    //
    // Guard: duVector/dvVector assume src is a real n-vertex varying array
    // (they index src[+-3] relative to the current grid position). When the
    // JIT's uniform-collapse optimization hands us P/D with stride 0 (a
    // single broadcast 3-float value, not a per-vertex array -- see
    // op-uniform-collapse.md), calling duVector/dvVector on it reads out of
    // bounds. A uniform field's spatial derivative is exactly zero anyway,
    // so skip straight to that instead.
    float *dFdu = (float *)ralloc(n * 12 * sizeof(float), threadMemory);
    float *dFdv = dFdu + n * 3;
    float *dTdu = dFdv + n * 3;
    float *dTdv = dTdu + n * 3;
    if (sP == 3) {
        duVector(dFdu, P);
        dvVector(dFdv, P);
    }
    else {
        memset(dFdu, 0, n * 3 * sizeof(float));
        memset(dFdv, 0, n * 3 * sizeof(float));
    }
    if (sD == 3) {
        duVector(dTdu, D);
        dvVector(dTdv, D);
    }
    else {
        memset(dTdu, 0, n * 3 * sizeof(float));
        memset(dTdv, 0, n * 3 * sizeof(float));
    }

    CTraceLocation *raysBase = (CTraceLocation *)ralloc(numRealVertices * sizeof(CTraceLocation), threadMemory);
    CTraceLocation *rays = raysBase;
    int numRays = 0;
    uint32_t *drawCounts = drawCounters(callSite);

    for (int i = 0; i < numRealVertices; ++i) {
        if (tags && tags[i])
            continue;
        jitParameterListReady(lookup, pl, i);
        rays->res = JIT_IDX(dst, sd, i);
        movvv(rays->P, JIT_IDX(P, sP, i));
        mulvf(rays->dPdu, dFdu + i * 3, du[i]);
        mulvf(rays->dPdv, dFdv + i * 3, dv[i]);
        movvv(rays->D, JIT_IDX(D, sD, i));
        mulvf(rays->dDdu, dTdu + i * 3, du[i]);
        mulvf(rays->dDdv, dTdv + i * 3, dv[i]);
        movvv(rays->N, JIT_IDX(Nrm, 3, i));
        movvv(rays->sideN, JIT_IDX(Nrm, 3, i));
        rays->coneAngle = scratch->traceParams.coneAngle;
        rays->numSamples = (int)scratch->traceParams.samples;
        rays->bias = scratch->traceParams.bias;
        rays->sampleBase = scratch->traceParams.sampleBase;
        rays->maxDist = scratch->traceParams.maxDist;
        rays->time = time[i];
        bindLocationDraws(rays, i, drawCounts, callSite);
        rays++;
        numRays++;
    }

    if (numRays > 0) {
        rays = raysBase;
        if (isReflection)
            traceReflection(numRays, rays, probeOnly);
        else
            traceTransmission(numRays, rays, probeOnly);
        for (int i = 0; i < numRays; i++, rays++) {
            if (sd == 1)
                *rays->res = rays->t; // visibility(): the fraction unoccluded (traceTransmission's probe); trace(): the hit distance
            else
                movvv(rays->res, rays->C);
        }
    }

    // Derivative-offset tail: replicate each real vertex's own already-computed
    // result into its two extra shading points (never re-trace for them) --
    // this is what makes Du()/Dv() of these builtins always exactly zero.
    //
    // Layout is NOT interleaved per-vertex pairs -- hand-traced against
    // execute.cpp's expandVector/expandFloat macros with concrete indices
    // (numRealVertices=2: final layout [R0,R1,R0,R1,R0,R1], not
    // [R0,R1,R0,R0,R1,R1]) confirms numVertices==3*numRealVertices is laid
    // out as three CONTIGUOUS blocks: [real(numRealVertices),
    // +du(numRealVertices), +dv(numRealVertices)] -- a structure-of-arrays
    // layout, not array-of-structures. expandVector/expandFloat's own
    // unconditional copy (no tag check -- expr_update always advances the
    // dest pointer even for a tagged-off DEFSHORTOPCODE vertex, per
    // execute.cpp:578-584) is mirrored here by omitting the tags guard too.
    if (n > numRealVertices) {
        for (int i = 0; i < numRealVertices; ++i) {
            const float *src = JIT_IDX(dst, sd, i);
            float *tailDu = JIT_IDX(dst, sd, numRealVertices + i);
            float *tailDv = JIT_IDX(dst, sd, 2 * numRealVertices + i);
            for (int k = 0; k < sd; ++k) {
                tailDu[k] = src[k];
                tailDv[k] = src[k];
            }
        }
    }
}

void CShadingContext::jitVisibility(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                                    const float *du, const float *dv, const float *Nrm, const float *time,
                                    int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitTraceBatch(dst, sd, P, sP, D, sD, du, dv, Nrm, time, n, tags, pl, /*probeOnly=*/TRUE, /*isReflection=*/false, callSite);
}

void CShadingContext::jitTransmission(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                                      const float *du, const float *dv, const float *Nrm, const float *time,
                                      int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitTraceBatch(dst, sd, P, sP, D, sD, du, dv, Nrm, time, n, tags, pl, /*probeOnly=*/FALSE, /*isReflection=*/false, callSite);
}

void CShadingContext::jitTraceF(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                                const float *du, const float *dv, const float *Nrm, const float *time,
                                int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitTraceBatch(dst, sd, P, sP, D, sD, du, dv, Nrm, time, n, tags, pl, /*probeOnly=*/TRUE, /*isReflection=*/true, callSite);
}

void CShadingContext::jitTraceC(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                                const float *du, const float *dv, const float *Nrm, const float *time,
                                int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitTraceBatch(dst, sd, P, sP, D, sD, du, dv, Nrm, time, n, tags, pl, /*probeOnly=*/FALSE, /*isReflection=*/true, callSite);
}

// =========================================================================
// occlusion()/indirectdiffuse() (spec 017-jit-builtin-function-coverage,
// US1) -- byte-faithful transcription of IDEXPR_PRE/IDEXPR/_UPDATE/_POST
// (giFunctions.h). Unlike visibility/transmission/trace, this is a
// point-cloud/irradiance-cache lookup (CTexture3d::lookup), not a
// CTraceLocation ray batch. The optional parameter list goes through
// COcclusionLookup exactly as IDEXPR_PRE's plBegin() takes it
// (jitParameterList(), GitHub #55): the named parameters over
// COcclusionLookup::init()'s defaults, then postBind() (coordsys "world"
// when none is given), and any other varying name as an output channel of
// the cache, resolved once and unpacked per point with texture3Dunpack().
// As in IDEXPR_PRE, the cache, the environment map and the point hierarchy
// are resolved on the lookup's first use, and the parameter list's samples
// override is restored at the end. Before #55 the JIT applied init()'s
// defaults by hand and ignored the list.
//
// Loop bound is currentShadingState->numRealVertices, not n (D1): this is
// a stochastic, RNG-jittered hemisphere lookup exactly like the
// raytracing tier, so the interpreter samples once per real shading point
// only, then replicates that single result into the derivative-offset
// tail (see jitTraceBatch's tail-replication comment for the confirmed
// block-contiguous [real, +du, +dv] layout, verified by direct numeric
// simulation of expandVector/expandFloat). As in IDEXPR_POST, only the
// result is replicated, never a bound channel.
void CShadingContext::jitOcclusionBatch(float *dst, int sd, const float *P, int sP,
                                        const float *N, int sN, const float *samples, int sSamples,
                                        const float *du, const float *dv, int n, const int *tags,
                                        const TJitParamList &pl, bool wantOcclusion, uint32_t callSite) {
    const int numRealVertices = currentShadingState->numRealVertices;
    if (numRealVertices <= 0)
        return;

    COcclusionLookup *lookup = jitParameterList<COcclusionLookup>(pl, callSite);
    CShadingScratch *scratch = &(currentShadingState->scratch);

    CTexture3d *cache;
    if ((cache = lookup->map) == NULL) {
        const float *from, *to;
        findCoordinateSystem(scratch->texture3dParams.coordsys, from, to);
        const char *mode = scratch->occlusionParams.cacheMode;
        if (scratch->occlusionParams.pointHierarchyName != NULL)
            mode = ""; // prevent writes
        cache = this->rendererGetCache(scratch->occlusionParams.cacheHandle, mode, from, to);
        // No cache (a name registered as another kind of 3D file, or no services): every point still gets irradianceLookup's
        // "no joy" value, as the interpreter's IDEXPR does (GitHub #158)
        lookup->map = cache;
        if (scratch->occlusionParams.environmentMapName != NULL &&
            scratch->occlusionParams.environmentMapName[0] != 0)
            lookup->environment = libshader::textureHandle(this, scratch->occlusionParams.environmentMapName, ETextureKind::Environment, "environment");
        if (scratch->occlusionParams.pointHierarchyName != NULL &&
            scratch->occlusionParams.pointHierarchyName[0] != 0)
            lookup->pointHierarchy = this->rendererGetTexture3d(scratch->occlusionParams.pointHierarchyName, FALSE, "_area", from, to, TRUE);
        this->rendererTexture3dResolve(cache, lookup->numChannels, lookup->channelName, lookup->channelEntry, lookup->channelSize);
        if (cache == NULL)
            lookup->sizeChannelsWithoutMap();
    }
    assert(cache == NULL || cache->dataSize == 7);

    scratch->occlusionParams.environment = lookup->environment;
    scratch->occlusionParams.pointHierarchy = lookup->pointHierarchy;

    // The bound channels: their base pointers, and the current point's
    float **channelBase = (float **)ralloc(2 * (lookup->numChannels + 1) * sizeof(float *), threadMemory);
    float **channelValues = channelBase + lookup->numChannels + 1;
    for (int channel = 0; channel < lookup->numChannels; ++channel)
        channelBase[channel] = (float *)pl.values[lookup->channelIndex[channel]];

    const float savedSamples = scratch->traceParams.samples;
    scratch->occlusionParams.occlusion = wantOcclusion;

    // duVector/dvVector operate over the full currentShadingState->numVertices
    // (== n here) -- same uniform-stride guard as jitTraceBatch (a uniform P
    // has no spatial derivative to compute, and reading past its single
    // broadcast value would be out of bounds).
    float *dPdu = (float *)ralloc(n * 6 * sizeof(float), threadMemory);
    float *dPdv = dPdu + n * 3;
    if (sP == 3) {
        duVector(dPdu, P);
        dvVector(dPdv, P);
    }
    else {
        memset(dPdu, 0, n * 3 * sizeof(float));
        memset(dPdv, 0, n * 3 * sizeof(float));
    }

    uint32_t *drawCounts = drawCounters(callSite);
    for (int i = 0; i < numRealVertices; ++i) {
        if (tags && tags[i])
            continue;
        jitParameterListReady(lookup, pl, i);
        vector PduScaled, PdvScaled;
        mulvf(PduScaled, JIT_IDX(dPdu, 3, i), du[i]);
        mulvf(PdvScaled, JIT_IDX(dPdv, 3, i), dv[i]);
        scratch->traceParams.samples = JIT_IDX(samples, sSamples, i)[0];
        bindDraws(i, drawCounts, callSite, (uint32_t)scratch->traceParams.samples);

        float C[7];
        libshader::irradianceLookup(*this, cache, C, JIT_IDX(P, sP, i), PduScaled, PdvScaled, JIT_IDX(N, sN, i));
        for (int channel = 0; channel < lookup->numChannels; ++channel)
            channelValues[channel] = channelBase[channel] + (size_t)i * lookup->channelSize[channel];
        if (cache != NULL)
            texture3Dunpack(C, lookup->numChannels, channelValues, lookup->channelEntry, lookup->channelSize);
        else
            texture3Dzero(lookup->numChannels, channelValues, lookup->channelSize);

        float *out = JIT_IDX(dst, sd, i);
        if (sd == 1)
            out[0] = C[3];
        else
            movvv(out, C);
    }

    // Derivative-offset tail: block-contiguous [real, +du, +dv] (D1/jitTraceBatch).
    if (n > numRealVertices) {
        for (int i = 0; i < numRealVertices; ++i) {
            const float *src = JIT_IDX(dst, sd, i);
            float *tailDu = JIT_IDX(dst, sd, numRealVertices + i);
            float *tailDv = JIT_IDX(dst, sd, 2 * numRealVertices + i);
            for (int k = 0; k < sd; ++k) {
                tailDu[k] = src[k];
                tailDv[k] = src[k];
            }
        }
    }

    scratch->traceParams.samples = savedSamples;
}

void CShadingContext::jitOcclusion(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                                   const float *samples, int sSamples, const float *du, const float *dv,
                                   int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitOcclusionBatch(dst, sd, P, sP, N, sN, samples, sSamples, du, dv, n, tags, pl, /*wantOcclusion=*/true, callSite);
}

void CShadingContext::jitIndirectDiffuse(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                                         const float *samples, int sSamples, const float *du, const float *dv,
                                         int n, const int *tags, const TJitParamList &pl, uint32_t callSite) {
    jitOcclusionBatch(dst, sd, P, sP, N, sN, samples, sSamples, du, dv, n, tags, pl, /*wantOcclusion=*/false, callSite);
}

// texture3d()/bake3d() (spec 017-jit-builtin-function-coverage, US5).
// Reuses jitOcclusionBatch's point-cloud-lookup shape above, not a ray
// batch. Only the base positional arguments are supported -- see the
// shading.h declaration comment for the full scoping rationale
// (CTexture3dLookup::init()'s defaults used directly: coordsys="world",
// interpolate=0 [so bake3d's doInterp is always FALSE], radius=0,
// radiusScale=1; the "!"-suffixed extra-channel-binding extension is
// unsupported, matching occlusion/indirectdiffuse's own precedent).
void CShadingContext::jitTexture3d(float *dst, int sd, const char *const *name,
                                   const float *P, int sP, const float *N, int sN,
                                   const float *du, const float *dv, int n, const int *tags) {
    if (n <= 0 || !name || !name[0])
        return;

    const float *from, *to;
    findCoordinateSystem("world", from, to);
    if (!libshader::texture3dAvailable(this, "texture3d"))
        return;
    CTexture3d *tex = this->rendererGetTexture3d(name[0], FALSE, nullptr, from, to);
    if (!tex)
        return;
    this->rendererTexture3dResolve(tex, 0, nullptr, nullptr, nullptr);

    float *dest = (float *)ralloc(tex->dataSize * sizeof(float), threadMemory);
    float *dPdu = (float *)ralloc(n * 6 * sizeof(float), threadMemory);
    float *dPdv = dPdu + n * 3;
    if (sP == 3) {
        duVector(dPdu, P);
        dvVector(dPdv, P);
    }
    else {
        memset(dPdu, 0, n * 3 * sizeof(float));
        memset(dPdv, 0, n * 3 * sizeof(float));
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        vector PduScaled, PdvScaled;
        mulvf(PduScaled, JIT_IDX(dPdu, 3, i), du[i]);
        mulvf(PdvScaled, JIT_IDX(dPdv, 3, i), dv[i]);
        const float radius = (lengthv(PduScaled) + lengthv(PdvScaled)) * 0.5f;
        this->rendererTexture3dLookup(tex, dest, JIT_IDX(P, sP, i), JIT_IDX(N, sN, i), radius);
        JIT_IDX(dst, sd, i)[0] = 1.0f;
    }
}

void CShadingContext::jitBake3d(float *dst, int sd, const char *const *name, const char *const *channels,
                                const float *P, int sP, const float *N, int sN,
                                const float *du, const float *dv, int n, const int *tags) {
    const int numRealVertices = currentShadingState->numRealVertices;
    if (numRealVertices <= 0 || !name || !name[0])
        return;

    const float *from, *to;
    findCoordinateSystem("world", from, to);
    if (!libshader::texture3dAvailable(this, "bake3d"))
        return;
    CTexture3d *tex = this->rendererGetTexture3d(name[0], TRUE, channels ? channels[0] : nullptr, from, to);
    if (!tex)
        return;
    this->rendererTexture3dResolve(tex, 0, nullptr, nullptr, nullptr);

    float *dest = (float *)ralloc(tex->dataSize * sizeof(float), threadMemory);
    float *dPdu = (float *)ralloc(n * 6 * sizeof(float), threadMemory);
    float *dPdv = dPdu + n * 3;
    if (sP == 3) {
        duVector(dPdu, P);
        dvVector(dPdv, P);
    }
    else {
        memset(dPdu, 0, n * 3 * sizeof(float));
        memset(dPdv, 0, n * 3 * sizeof(float));
    }

    for (int i = 0; i < numRealVertices; ++i) {
        if (tags && tags[i])
            continue;
        vector PduScaled, PdvScaled;
        mulvf(PduScaled, JIT_IDX(dPdu, 3, i), du[i]);
        mulvf(PdvScaled, JIT_IDX(dPdv, 3, i), dv[i]);
        const float radius = (lengthv(PduScaled) + lengthv(PdvScaled)) * 0.5f;
        this->rendererTexture3dStore(tex, dest, JIT_IDX(P, sP, i), JIT_IDX(N, sN, i), radius);
        JIT_IDX(dst, sd, i)[0] = 1.0f;
    }

    // Derivative-offset tail: block-contiguous [real, +du, +dv] (D1/jitTraceBatch).
    if (n > numRealVertices) {
        for (int i = 0; i < numRealVertices; ++i) {
            const float found = JIT_IDX(dst, sd, i)[0];
            JIT_IDX(dst, sd, numRealVertices + i)[0] = found;
            JIT_IDX(dst, sd, 2 * numRealVertices + i)[0] = found;
        }
    }
}

// =========================================================================
// surface()/displacement()/atmosphere()/incident()/opposite()/attribute()/
// option()/rendererinfo() (spec 017-jit-builtin-function-coverage, US5) --
// byte-faithful transcription of PARAMETEREXPR_PRE/F/V/S/M/_UPDATE
// (shaderFunctions.h:1182-1289). Deterministic named-parameter query, no
// raytracing/RNG -- the accessor call (surfaceParameter/etc.) resolves
// `found`/`cVar` ONCE (name is effectively uniform, only *name[0] is ever
// consulted, matching the interpreter's own `*op1` dereference), then
// jitParameterFinish broadcast-copies the resolved value per vertex.
//
// jitParameterFinish transcribes PARAMETEREXPR_PRE exactly: as soon as the value is found, the source is point 0 of `dest` (the
// accessor call wrote the resolved value there, once) and its step is 0, so that value reaches every active point of a varying
// destination (GitHub #203). If, besides, cVar is non-null, the source is redirected to either
// currentShadingState->locals[accessor][cVar->entry] (a STORAGE_PARAMETER/
// STORAGE_MUTABLEPARAMETER -- a real declared shader parameter) or
// varying[cVar->entry] (any other storage), with stride forced to 0 for a
// CONTAINER_UNIFORM/CONTAINER_CONSTANT source (broadcast) or the whole
// lookup nulled out if our own destination is uniform but the resolved
// source is genuinely varying (PARAMETEREXPR_PRE's own varying-to-uniform
// guard). cVar is null for incident()/opposite() (they always pass NULL for
// var/globalIndex -- "skip mutable parameters"), for attribute()/option()/
// rendererinfo(), and for a backend or service that answers with a value and no
// variable; not found leaves `dest` untouched (the self-copy default below).
void CShadingContext::jitParameterFinish(float *dst, int sd, void *dest, int sDest, int n, const int *tags,
                                         int numFloatsPerItem, int destBytes, float found, CVariable *cVar, int accessor) {
    if (n <= 0)
        return;

    const bool isString = (numFloatsPerItem < 0);
    // The whole destination is copied, an array's every element too (GitHub #505): found only for a stored value of its own size
    const int copyCount = isString ? destBytes / (int)sizeof(char *) : destBytes / (int)sizeof(float);
    const float *srcF = (const float *)dest;
    const char *const *srcS = (const char *const *)dest;
    int srcStep = sDest;

    if (found != 0.0f)
        srcStep = 0;

    if (found != 0.0f && cVar != nullptr) {
        if (cVar->storage == STORAGE_PARAMETER || cVar->storage == STORAGE_MUTABLEPARAMETER) {
            if (isString)
                srcS = (const char *const *)currentShadingState->locals[accessor][cVar->entry];
            else
                srcF = currentShadingState->locals[accessor][cVar->entry];
        }
        else {
            if (isString)
                srcS = (const char *const *)currentShadingState->varying[cVar->entry];
            else
                srcF = currentShadingState->varying[cVar->entry];
        }
        srcStep = cVar->numFloats;
        if (cVar->container == CONTAINER_UNIFORM || cVar->container == CONTAINER_CONSTANT) {
            srcStep = 0;
        }
        else if (sDest == 0) {
            // Guard against varying->uniform assignment: nullify the copy,
            // matching PARAMETEREXPR_PRE's own comment exactly.
            srcStep = 0;
            srcF = (const float *)dest;
            srcS = (const char *const *)dest;
            found = 0.0f;
        }
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)[0] = found;
        if (isString) {
            char **destOut = (char **)JIT_IDX((float *)dest, sDest, i);
            const char *const *srcIn = (const char *const *)JIT_IDX((const float *)srcS, srcStep, i);
            for (int k = 0; k < copyCount; ++k)
                destOut[k] = (char *)srcIn[k];
        }
        else {
            float *destOut = JIT_IDX((float *)dest, sDest, i);
            const float *srcIn = JIT_IDX(srcF, srcStep, i);
            for (int k = 0; k < copyCount; ++k)
                destOut[k] = srcIn[k];
        }
    }
}

// The QueryType a JIT call site expects, from its resultKind: 1 float, 3 triple, 16 matrix, -1 string
// (the interpreter has it in the DEFFUNC overload). Shared by the attribute family and the messages.
static openrender::shading::QueryType queryTypeOfResultKind(int resultKind) {
    switch (resultKind) {
        case 3:
            return openrender::shading::QueryType::Triple;
        case 16:
            return openrender::shading::QueryType::Matrix;
        case -1:
            return openrender::shading::QueryType::String;
        default:
            return openrender::shading::QueryType::Float;
    }
}

// The bytes of a destination of the kind: 1 float, 3 triple, 16 matrix, -1 string (one char *)
static int bytesOfResultKind(int resultKind) {
    switch (resultKind) {
        case 3:
            return 3 * (int)sizeof(float);
        case 16:
            return 16 * (int)sizeof(float);
        case -1:
            return (int)sizeof(char *);
        default:
            return (int)sizeof(float);
    }
}

void CShadingContext::jitSurfaceParameter(float *dst, int sd, const char *const *name,
                                          void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->surfaceParameter(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, ACCESSOR_SURFACE);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitSurfaceParameter(float *dst, int sd, const char *const *name,
                                          void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitSurfaceParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitDisplacementParameter(float *dst, int sd, const char *const *name,
                                               void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->displacementParameter(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, ACCESSOR_DISPLACEMENT);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitDisplacementParameter(float *dst, int sd, const char *const *name,
                                               void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitDisplacementParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitAtmosphereParameter(float *dst, int sd, const char *const *name,
                                             void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->atmosphereParameter(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, ACCESSOR_ATMOSPHERE);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitAtmosphereParameter(float *dst, int sd, const char *const *name,
                                             void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitAtmosphereParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitIncidentParameter(float *dst, int sd, const char *const *name,
                                           void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    // incidentParameter() always passes NULL for var/globalIndex ("skip
    // mutable parameters") -- cVar stays null, so jitParameterFinish always
    // takes the self-copy path (matching the interpreter exactly).
    float found = (float)this->incidentParameter(dest, name[0], nullptr, nullptr, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, nullptr, ACCESSOR_INTERIOR);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitIncidentParameter(float *dst, int sd, const char *const *name,
                                           void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitIncidentParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitOppositeParameter(float *dst, int sd, const char *const *name,
                                           void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    float found = (float)this->oppositeParameter(dest, name[0], nullptr, nullptr, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, nullptr, ACCESSOR_EXTERIOR);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitOppositeParameter(float *dst, int sd, const char *const *name,
                                           void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitOppositeParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitAttributeParameter(float *dst, int sd, const char *const *name,
                                            void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->attributes(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, 0);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitAttributeParameter(float *dst, int sd, const char *const *name,
                                            void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitAttributeParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitOptionParameter(float *dst, int sd, const char *const *name,
                                         void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->options(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, 0);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitOptionParameter(float *dst, int sd, const char *const *name,
                                         void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitOptionParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

void CShadingContext::jitRendererInfoParameter(float *dst, int sd, const char *const *name,
                                               void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = (float)this->rendererInfo(dest, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), (size_t)destBytes);
    jitParameterFinish(dst, sd, dest, sDest, n, tags, resultKind, (int)destBytes, found, cVar, 0);
}

// The destination's size is the one its kind gives: a scalar destination, or a .slo compiled before GitHub #121
void CShadingContext::jitRendererInfoParameter(float *dst, int sd, const char *const *name,
                                               void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitRendererInfoParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

// lightsource() (GitHub #115): a per-point transcription of LIGHTPARAMETEREXPR_PRE and PARAMETEREXPRF/V/S/M. The light is the one the
// illuminance loop is on (currentLight; outside a loop there is none and nothing is read). The query goes into a scratch, so that
// a parameter that is not found or is refused (another type, RISpec 3.2 section 15.8) leaves `dest` untouched, in every lane. A
// mutable parameter is read from the light's saved state, with the interpreter's step (numFloats, 0 for a uniform or constant
// parameter); a varying parameter into a uniform destination is refused. The result is the found flag of every active lane.
void CShadingContext::jitLightsourceParameter(float *dst, int sd, const char *const *name,
                                              void *dest, int sDest, int n, const int *tags, int resultKind) {
    jitLightsourceParameter(dst, sd, name, dest, sDest, n, tags, resultKind, bytesOfResultKind(resultKind));
}

// An array destination (GitHub #505) states its size in bytes: the services apply the array rule (same class and total size) and the whole
// destination is copied. A destination of one item of the kind is the scalar call above.
void CShadingContext::jitLightsourceParameter(float *dst, int sd, const char *const *name,
                                              void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    if (n <= 0)
        return;
    const bool isString = (resultKind < 0);
    const int items = isString ? destBytes / (int)sizeof(char *) : destBytes / (int)sizeof(float);
    const bool isArray = destBytes > bytesOfResultKind(resultKind);
    CShadedLight *light = currentShadingState->currentLight;

    // the largest value the services answer for a type the call accepts: 16 floats or one char *, or the array destination's size
    std::vector<float> scratchStore((size_t)(isArray ? (destBytes + 3) / 4 : 16), 0.0f);
    float *scratch = scratchStore.data();
    CVariable *cVar = nullptr;
    int globalIndex = -1;
    float found = 0.0f;
    if (light != nullptr)
        found = (float)lightParameter(scratch, name[0], &cVar, &globalIndex, queryTypeOfResultKind(resultKind), isArray ? (size_t)destBytes : 0);

    const float *src = scratch;
    int srcStep = 0;
    if (found != 0.0f && cVar != nullptr) {
        const float *saved = (globalIndex >= 0) ? light->savedState[2 + globalIndex] : nullptr;
        if (saved == nullptr) {
            found = 0.0f;
        }
        else if (cVar->container == CONTAINER_UNIFORM || cVar->container == CONTAINER_CONSTANT) {
            src = saved;
        }
        else if (sDest == 0) {
            // A varying parameter into a uniform destination: refused, as in LIGHTPARAMETEREXPR_PRE
            found = 0.0f;
        }
        else {
            src = saved;
            srcStep = isString ? cVar->numFloats * (int)(sizeof(char *) / sizeof(float)) : cVar->numFloats;
        }
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)[0] = found;
        if (found == 0.0f)
            continue;
        const float *srcIn = JIT_IDX(src, srcStep, i);
        if (isString) {
            char **destOut = (char **)JIT_IDX((float *)dest, sDest, i);
            for (int k = 0; k < items; ++k)
                destOut[k] = (char *)((const char *const *)srcIn)[k];
        }
        else {
            float *destOut = JIT_IDX((float *)dest, sDest, i);
            for (int k = 0; k < items; ++k)
                destOut[k] = srcIn[k];
        }
    }
}

// textureinfo() -- byte-faithful transcription of TEXTUREINFO_PRE/F/V/S/M
// (shaderFunctions.h). See shading.h for the full design rationale.
void CShadingContext::jitTextureInfo(float *dst, int sd, const char *const *name,
                                     const char *const *query, void *dest, int sDest,
                                     int n, const int *tags, int resultKind) {
    if (n <= 0)
        return;

    TextureHandle *textureInfo = libshader::textureHandle(this, name[0], ETextureKind::Info, "textureinfo");
    TextureInfo info;
    if (textureInfo)
        libshader::textureSystemOf(this)->describe(textureInfo, info);

    float found = 0.0f;
    float out[16];
    for (int i = 0; i < 16; ++i)
        out[i] = 0.0f;
    const char *outS = "";
    bool isString = false;
    bool writeDest = true;

    if (textureInfo == nullptr) {
        writeDest = false;
    }
    else {
        found = 1.0f;
        const char *q = query[0];
        if (strcmp(q, "resolution") == 0) {
            out[0] = info.resolution[0];
            out[1] = info.resolution[1];
        }
        else if (strcmp(q, "type") == 0) {
            outS = info.type;
            isString = true;
        }
        else if (strcmp(q, "channels") == 0) {
            out[0] = (float)info.numChannels;
        }
        else if (strcmp(q, "viewingmatrix") == 0) {
            memcpy(out, info.viewMatrix, sizeof(info.viewMatrix));
            found = (float)info.hasViewMatrix;
        }
        else if (strcmp(q, "projectionmatrix") == 0) {
            memcpy(out, info.projectionMatrix, sizeof(info.projectionMatrix));
            found = (float)info.hasProjectionMatrix;
        }
        else if (strcmp(q, "exists") == 0) {
            writeDest = false;
        }
        else {
            found = 0.0f;
            writeDest = false;
        }
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)[0] = found;
        if (!writeDest)
            continue;
        if (resultKind < 0) {
            char **destOut = (char **)JIT_IDX((float *)dest, sDest, i);
            destOut[0] = (char *)(isString ? outS : "");
        }
        else {
            float *destOut = JIT_IDX((float *)dest, sDest, i);
            for (int k = 0; k < sDest; ++k)
                destOut[k] = out[k];
        }
    }
}

// Deriv() -- byte-faithful transcription of DERIVFEXPR/DERIVVEXPR
// (shaderFunctions.h). See shading.h for the uniform-stride guard
// rationale.
void CShadingContext::jitDerivF(float *dst, int sd, const float *num, int sNum,
                                const float *denom, int sDenom, int n, const int *tags) {
    noteExplicitDerivative();
    if (n <= 0)
        return;

    float *duNum = (float *)ralloc(n * sizeof(float), threadMemory);
    float *dvNum = (float *)ralloc(n * sizeof(float), threadMemory);
    float *duDenom = (float *)ralloc(n * sizeof(float), threadMemory);
    float *dvDenom = (float *)ralloc(n * sizeof(float), threadMemory);

    if (sNum == 1) {
        duFloat(duNum, num);
        dvFloat(dvNum, num);
    }
    else {
        memset(duNum, 0, n * sizeof(float));
        memset(dvNum, 0, n * sizeof(float));
    }
    if (sDenom == 1) {
        duFloat(duDenom, denom);
        dvFloat(dvDenom, denom);
    }
    else {
        memset(duDenom, 0, n * sizeof(float));
        memset(dvDenom, 0, n * sizeof(float));
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        float result = 0.0f;
        if (duDenom[i] != 0.0f)
            result = duNum[i] / duDenom[i];
        if (dvDenom[i] != 0.0f)
            result += dvNum[i] / dvDenom[i];
        JIT_IDX(dst, sd, i)[0] = result;
    }
}

void CShadingContext::jitDerivV(float *dst, int sd, const float *num, int sNum,
                                const float *denom, int sDenom, int n, const int *tags) {
    noteExplicitDerivative();
    if (n <= 0)
        return;

    float *duNum = (float *)ralloc(n * 3 * sizeof(float), threadMemory);
    float *dvNum = (float *)ralloc(n * 3 * sizeof(float), threadMemory);
    float *duDenom = (float *)ralloc(n * sizeof(float), threadMemory);
    float *dvDenom = (float *)ralloc(n * sizeof(float), threadMemory);

    if (sNum == 3) {
        duVector(duNum, num);
        dvVector(dvNum, num);
    }
    else {
        memset(duNum, 0, n * 3 * sizeof(float));
        memset(dvNum, 0, n * 3 * sizeof(float));
    }
    if (sDenom == 1) {
        duFloat(duDenom, denom);
        dvFloat(dvDenom, denom);
    }
    else {
        memset(duDenom, 0, n * sizeof(float));
        memset(dvDenom, 0, n * sizeof(float));
    }

    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        float rx = 0.0f, ry = 0.0f, rz = 0.0f;
        if (duDenom[i] != 0.0f) {
            rx = (float)((double)duNum[3 * i] / (double)duDenom[i]);
            ry = (float)((double)duNum[3 * i + 1] / (double)duDenom[i]);
            rz = (float)((double)duNum[3 * i + 2] / (double)duDenom[i]);
        }
        if (dvDenom[i] != 0.0f) {
            rx += (float)((double)dvNum[3 * i] / (double)dvDenom[i]);
            ry += (float)((double)dvNum[3 * i + 1] / (double)dvDenom[i]);
            rz += (float)((double)dvNum[3 * i + 2] / (double)dvDenom[i]);
        }
        float *out = JIT_IDX(dst, sd, i);
        out[0] = rx;
        out[1] = ry;
        out[2] = rz;
    }
}

// rayinfo()/raylabel()/raydepth() -- see shading.h for the loop-bound and
// isStringDest rationale. Byte-faithful transcription of
// RAYINFOEXPR/RAYLABELEXPR/RAYDEPTHEXPR (giFunctions.h).
void CShadingContext::jitRayInfo(float *dst, int sd, const char *const *query, int sQuery,
                                 void *dest, int sDest, int n, const int *tags, bool isStringDest) {
    const int realN = currentShadingState->numRealVertices;
    const int loopN = (realN < n) ? realN : n;
    const float *P = currentShadingState->varying[VARIABLE_P];
    const float *I = currentShadingState->varying[VARIABLE_I];

    for (int i = 0; i < loopN; ++i) {
        if (tags && tags[i])
            continue;
        const char *q = JIT_IDX(query, sQuery, i)[0];
        const float *pi = JIT_IDX(P, 3, i);
        const float *ii = JIT_IDX(I, 3, i);
        float found = 0.0f;

        if (strcmp(q, "label") == 0) {
            found = 1.0f;
            if (isStringDest) {
                char **out = (char **)JIT_IDX((float *)dest, sDest, i);
                out[0] = (char *)currentRayLabel;
            }
        }
        else if (strcmp(q, "depth") == 0) {
            found = 1.0f;
            if (!isStringDest) {
                float *out = JIT_IDX((float *)dest, sDest, i);
                out[0] = (float)currentRayDepth;
            }
        }
        else if (strcmp(q, "origin") == 0) {
            found = 1.0f;
            if (!isStringDest) {
                float *out = JIT_IDX((float *)dest, sDest, i);
                out[0] = pi[0] - ii[0];
                out[1] = pi[1] - ii[1];
                out[2] = pi[2] - ii[2];
            }
        }
        else if (strcmp(q, "direction") == 0) {
            found = 1.0f;
            if (!isStringDest) {
                const float len2 = ii[0] * ii[0] + ii[1] * ii[1] + ii[2] * ii[2];
                const float inv = (len2 > 1e-16f) ? 1.0f / sqrtf(len2) : 0.0f;
                float *out = JIT_IDX((float *)dest, sDest, i);
                out[0] = ii[0] * inv;
                out[1] = ii[1] * inv;
                out[2] = ii[2] * inv;
            }
        }
        else if (strcmp(q, "length") == 0) {
            found = 1.0f;
            if (!isStringDest) {
                float *out = JIT_IDX((float *)dest, sDest, i);
                out[0] = sqrtf(ii[0] * ii[0] + ii[1] * ii[1] + ii[2] * ii[2]);
            }
        }
        else {
            found = 0.0f;
        }

        JIT_IDX(dst, sd, i)
        [0] = found;
    }
}

void CShadingContext::jitRayLabel(char **dst, int sd, int n, const int *tags) {
    const int realN = currentShadingState->numRealVertices;
    const int loopN = (realN < n) ? realN : n;
    for (int i = 0; i < loopN; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)
        [0] = (char *)currentRayLabel;
    }
}

void CShadingContext::jitRayDepth(float *dst, int sd, int n, const int *tags) {
    const int realN = currentShadingState->numRealVertices;
    const int loopN = (realN < n) ? realN : n;
    for (int i = 0; i < loopN; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)
        [0] = (float)currentRayDepth;
    }
}

// photonmap() -- see shading.h for the estimator/N-argument scoping
// notes. Byte-faithful transcription of PHOTONMAPEXPR/PHOTONMAP2EXPR
// (giFunctions.h), reusing D1's numRealVertices-bound-then-replicate
// discipline (same shape as jitOcclusionBatch above).
void CShadingContext::jitPhotonMap(float *dst, int sd, const char *const *name,
                                   const float *P, int sP, int n, const int *tags) {
    const int numRealVertices = currentShadingState->numRealVertices;
    if (numRealVertices <= 0 || !name || !name[0])
        return;

    openrender::shading::IPhotonLookup *map = this->rendererGetPhotonMap(name[0]);
    if (!map)
        return;

    const CAttributes *cAttributes = currentShadingState->currentAttributes;
    const int estimator = cAttributes ? cAttributes->photonEstimator : kDefaultPhotonEstimator; // no object: the attribute default (GitHub #146)

    for (int i = 0; i < numRealVertices; ++i) {
        if (tags && tags[i])
            continue;
        float *out = JIT_IDX(dst, sd, i);
        map->lookup(out, JIT_IDX(P, sP, i), estimator);
    }

    // Derivative-offset tail: block-contiguous [real, +du, +dv] (D1/jitOcclusionBatch).
    if (n > numRealVertices) {
        for (int i = 0; i < numRealVertices; ++i) {
            const float *src = JIT_IDX(dst, sd, i);
            float *tailDu = JIT_IDX(dst, sd, numRealVertices + i);
            float *tailDv = JIT_IDX(dst, sd, 2 * numRealVertices + i);
            for (int k = 0; k < 3; ++k) {
                tailDu[k] = src[k];
                tailDv[k] = src[k];
            }
        }
    }
}

// shadername() -- both overloads (SHADERNAMEEXPR/SHADERNAMESEXPR,
// shaderFunctions.h) delegate directly to the already-existing
// CShadingContext::shaderName()/shaderName(type) members, so there's no
// macro family to transcribe here -- just a per-vertex broadcast of that
// single (effectively uniform) result string, following the "tags[i]!=0
// means skip" convention shared by jitParameterFinish above.
void CShadingContext::jitShaderName(char **dst, int sd, int n, const int *tags) {
    if (n <= 0)
        return;
    const char *name = this->shaderName();
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        JIT_IDX(dst, sd, i)[0] = (char *)name;
    }
}

void CShadingContext::jitShaderNameS(char **dst, int sd, const char *const *type, int sType,
                                     int n, const int *tags) {
    if (n <= 0)
        return;
    // One request per call, as the interpreter's single uniform evaluation makes: the type is a uniform string, so the points of
    // a batch share it, and a type that differs from the previous point's asks again (spec 033: both backends make the same requests)
    const char *lastType = nullptr;
    const char *lastName = "";
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        const char *type_i = JIT_IDX(type, sType, i)[0];
        if (lastType == nullptr || strcmp(type_i, lastType) != 0) {
            lastName = this->shaderName(type_i);
            lastType = type_i;
        }
        JIT_IDX(dst, sd, i)[0] = (char *)lastName;
    }
}

// concat() -- transcribes CONCATEXPR (scriptFunctions.h) exactly: strcpy
// the first operand into a scratch buffer, strcat every remaining
// operand, then persist the result the same way the interpreter's
// savestring() macro does (execute.cpp) -- ralloc from threadMemory so
// the returned pointer's lifetime matches every other shader-produced
// string. Uses strncat with an explicit bound (not present in the
// interpreter's own macro) purely as basic memory safety for this new
// code, not a behavior "fix" -- the interpreter's own MAX_SCRIPT_STRING_
// SIZE-sized buffer has the same unchecked-overflow risk for pathological
// inputs, mirrored here defensively rather than left unguarded twice.
// Stores a copy of `str` in the thread's arena, as savestring() does (the `state` is the address of threadMemory)
static const char *keepInThreadMemory(void *state, const char *str) {
    CMemPage *&memory = *static_cast<CMemPage **>(state);
    const int strLen = (int)strlen(str) + 1;
    const int strSize = (strLen & ~3) + 4;
    char *strmem = (char *)ralloc(strSize, memory);
    strcpy(strmem, str);
    return strmem;
}

void libshader::concatStrings(char **dst, int sd, const char *const *const *operands,
                              const int *strides, int numOperands, int n, const int *tags,
                              TKeepString keep, void *state) {
    if (n <= 0 || numOperands <= 0)
        return;
    char tmp[MAX_SCRIPT_STRING_SIZE];
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        tmp[0] = '\0';
        for (int k = 0; k < numOperands; ++k) {
            const char *s = JIT_IDX(operands[k], strides[k], i)[0];
            strncat(tmp, s, sizeof(tmp) - strlen(tmp) - 1);
        }
        JIT_IDX(dst, sd, i)[0] = (char *)keep(state, tmp);
    }
}

void CShadingContext::jitConcat(char **dst, int sd, const char *const *const *operands,
                                const int *strides, int numOperands, int n, const int *tags) {
    libshader::concatStrings(dst, sd, operands, strides, numOperands, n, tags, keepInThreadMemory, &threadMemory);
}

// format() -- byte-faithful transcription of PRINTEXPR (scriptFunctions.h,
// shared with printf()'s own FORMATEXPR), persisted via ralloc/threadMemory
// the same way jitConcat's result is (savestring's equivalent).
void libshader::formatStrings(char **dst, int sd, const char *const *fmt, int sf,
                              void *const *operands, const int *strides,
                              int n, const int *tags, TKeepString keep, void *state) {
    if (n <= 0)
        return;
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        const char *str = JIT_IDX(fmt, sf, i)[0];
        char output[MAX_SCRIPT_STRING_SIZE];
        char *tmp = output;
        int cp = -1;
        while (*str != '\0') {
            if (*str == '%') {
                str++;
                if (*str == '\0')
                    break;
                if (*str == 'f') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%f", fv[0]);
                }
                else if (*str == 'd') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%d", (int)fv[0]);
                }
                else if (*str == 'c' || *str == 'n' || *str == 'p') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "(%f,%f,%f)",
                            fv[0], fv[1], fv[2]);
                }
                else if (*str == 's') {
                    cp++;
                    const char *sv = JIT_IDX((const char *const *)operands[cp], strides[cp], i)[0];
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%s", sv);
                }
                else if (*str == 'm') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output),
                            "((%f,%f,%f,%f),(%f,%f,%f,%f),(%f,%f,%f,%f),(%f,%f,%f,%f))",
                            fv[0], fv[1], fv[2], fv[3], fv[4], fv[5], fv[6], fv[7],
                            fv[8], fv[9], fv[10], fv[11], fv[12], fv[13], fv[14], fv[15]);
                }
                else {
                    *tmp = *str;
                    tmp++;
                }
                str++;
                tmp = strchr(tmp, '\0');
            }
            else {
                *tmp = *str;
                tmp++;
                str++;
            }
        }
        *tmp = '\0';

        JIT_IDX(dst, sd, i)[0] = (char *)keep(state, output);
    }
}

// The number of operands is unused: the format string's own %-specifier count determines how many operands are
// consumed, matching the interpreter's own unchecked PRINTEXPR behavior -- kept in the signature for symmetry
// with op_format's dispatch-side array-sizing use.
void CShadingContext::jitFormat(char **dst, int sd, const char *const *fmt, int sf,
                                void *const *operands, const int *strides, int numOperands,
                                int n, const int *tags) {
    (void)numOperands;
    libshader::formatStrings(dst, sd, fmt, sf, operands, strides, n, tags, keepInThreadMemory, &threadMemory);
}

// printf() (GitHub #11) -- byte-faithful transcription of PRINTFEXPR
// (scriptFunctions.h): same %f/%d/%c/%n/%p/%s/%m token scanning as
// jitFormat above, but printf()'s the built string per real vertex
// instead of persisting it as a result (no dst -- "o=s.*" has none).
// Gated by numRealVertices exactly like PRINTFEXPR's own `vertexN <
// numRealVertices` check, so a derivative-expanded point (raytrace
// tier: real + du-ghost + dv-ghost) prints once, matching the
// interpreter, not three times.
void CShadingContext::jitPrintf(const char *const *fmt, int sf, void *const *operands,
                                const int *strides, int numOperands, int n, const int *tags) {
    (void)numOperands;
    const int numRealVertices = currentShadingState->numRealVertices;
    const int limit = n < numRealVertices ? n : numRealVertices;
    for (int i = 0; i < limit; ++i) {
        if (tags && tags[i])
            continue;
        const char *str = JIT_IDX(fmt, sf, i)[0];
        char output[MAX_SCRIPT_STRING_SIZE];
        char *tmp = output;
        int cp = -1;
        while (*str != '\0') {
            if (*str == '%') {
                str++;
                if (*str == '\0')
                    break;
                if (*str == 'f') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%f", fv[0]);
                }
                else if (*str == 'd') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%d", (int)fv[0]);
                }
                else if (*str == 'c' || *str == 'n' || *str == 'p') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "(%f,%f,%f)",
                            fv[0], fv[1], fv[2]);
                }
                else if (*str == 's') {
                    cp++;
                    const char *sv = JIT_IDX((const char *const *)operands[cp], strides[cp], i)[0];
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output), "%s", sv);
                }
                else if (*str == 'm') {
                    cp++;
                    const float *fv = JIT_IDX((const float *)operands[cp], strides[cp], i);
                    snprintf(tmp, MAX_SCRIPT_STRING_SIZE - (size_t)(tmp - output),
                            "((%f,%f,%f,%f),(%f,%f,%f,%f),(%f,%f,%f,%f),(%f,%f,%f,%f))",
                            fv[0], fv[1], fv[2], fv[3], fv[4], fv[5], fv[6], fv[7],
                            fv[8], fv[9], fv[10], fv[11], fv[12], fv[13], fv[14], fv[15]);
                }
                else {
                    *tmp = *str;
                    tmp++;
                }
                str++;
                tmp = strchr(tmp, '\0');
            }
            else {
                *tmp = *str;
                tmp++;
                str++;
            }
        }
        *tmp = '\0';

        engineText(ENGINE_TEXT_PRINTF, output, strlen(output), stdout);
    }
}

// clearlighting() -- byte-faithful transcription of execute.cpp's
// clearLighting() macro: mark lighting not-yet-executed for this grid and
// reset the shaded-light list, reusing its nodes as the new free list
// (the macro reassigns the freeLights pointer rather than walking/
// appending -- transcribed exactly, not "fixed").
void CShadingContext::jitClearLighting() {
    currentShadingState->lightsExecuted = FALSE;
    currentShadingState->freeLights = currentShadingState->lights;
    currentShadingState->lights = nullptr;
}

// debug() -- both overloads (float/vector) are a true no-op on shading
// state, matching debugFunction()'s own body exactly (shader.cpp: writes
// "Debug\n" to stderr, never touches its argument). Transcribed with the
// same per-active-vertex loop shape as any other DEFFUNC so the stderr
// side effect fires the same number of times as the interpreter's.
void CShadingContext::jitDebug(int n, const int *tags) {
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        engineText(ENGINE_TEXT_DEBUG, "Debug\n", 6, stderr);
    }
}

// gather()/gatherElse/gatherEnd shared computation. Byte-faithful transcriptions of
// GATHEREXPR_PRE/GATHERELSEEXPR_PRE/GATHERENDEXPR_PRE (giOpcodes.h) with the bytecode
// jmp(argument(0)) call itself left in the caller's macro -- these return the jump
// condition instead of jumping directly, so both the .rslo interpreter and the JIT
// wrappers share the exact same computation while each keeps its own control flow.
bool CShadingContext::gatherSample(CGatherBundle *lastGather, int *tags, int &numActive, int &numPassive, const float *normalN, const float *time) {
    const int numRealVertices = currentShadingState->numRealVertices;

    // The lighting gate (spec 035, FR-019), the other half of gatherHeaderBegin's: a sample count of 0 still runs the first iteration (the
    // loop control is at the end of the body: gatherEndAdvance), so with the gate closed every active point takes the miss path with no
    // ray traced: the body runs for no point and the else for all of them, which is gather() with every ray missed.
    if (lightingGateClosed()) {
        int numMisses = 0;
        for (int i = 0; i < numRealVertices; ++i) {
            if (tags[i] == 0)
                ++numMisses;
            ++tags[i];
        }
        numActive -= numMisses;
        numPassive += numMisses;
        lastGather->numMisses = numMisses;
        return numActive == 0;
    }
    // A count of 0 or less is no pass (GitHub #257): every point leaves the construct untouched, the hit block and the else block run for
    // none, and no ray is traced. The tags go up by 2 here (an inactive point's tag goes up by 1 and the else flip leaves a tag of 2 or more
    // alone) and gatherEndAdvance takes the 2 back.
    if (lastGather->numSamples <= 0) {
        lastGather->skipped = true;
        for (int i = 0; i < numRealVertices; ++i) {
            if (tags[i] == 0) {
                --numActive;
                ++numPassive;
            }
            tags[i] += 2;
        }
        return numActive == 0;
    }
    CGatherRay *raysBase = lastGather->raysBase;
    CGatherRay **rays = (CGatherRay **)lastGather->raysStorage;
    const float temp = 1 / (float)(lastGather->numSamples);
    int numIntRays = 0;
    int numExtRays = 0;
    int numPattern = 0;
    const CAttributes *cAttributes = currentShadingState->currentAttributes;
    // (no object: no motion sampling and no volume shader, FR-027, GitHub #146)
    const int sampleMotion = cAttributes != nullptr ? (cAttributes->flags & ATTRIBUTES_FLAGS_SAMPLEMOTION) : 0;
    // GitHub #279: a point whose rays are suppressed (a cell's vertex that no camera hit needs) takes the miss path with no ray traced, as the lighting gate does
    const unsigned char *suppressed = lastGather->patternOnly ? nullptr : currentShadingState->traceSuppressed;
    int numSuppressed = 0;
    for (int i = 0; i < numRealVertices; ++i) {
        if (tags[i]) {
            ++tags[i];
        }
        else if (suppressed != nullptr && suppressed[i]) {
            ++tags[i];
            ++numSuppressed;
        }
        else {
            vector tmp0, tmp1;
            const openrender::sampling::SubstreamKey *sub = raysBase->keyed ? &raysBase->sub : nullptr;
            const int sample = lastGather->numSamples - lastGather->remainingSamples;
            float jitter4[4];
            drawJitter4(sub, sample, jitter4);
            mulvf(tmp0, raysBase->dPdu, raysBase->sampleBase * (jitter4[0] - 0.5f));
            mulvf(tmp1, raysBase->dPdv, raysBase->sampleBase * (jitter4[1] - 0.5f));
            addvv(raysBase->from, tmp0, tmp1);

            drawCone(sub, sample, raysBase->dir, raysBase->gatherDir, raysBase->sampleCone, !lastGather->uniformDist);
            keepOriginAbove(raysBase->from, normalN, raysBase->dir);
            addvv(raysBase->from, raysBase->gatherP);
            raysBase->cameraImportance = false; // the rays come from raw memory
            if (raysBase->keyed) {
                const uint16_t childDepth = (uint16_t)(currentRayDepth + 1);
                raysBase->key = openrender::sampling::childKey(raysBase->parentKey, childDepth, (uint16_t)raysBase->callSite, raysBase->occurrence, (uint32_t)sample);
                raysBase->depth = childDepth;
            }
            else {
                raysBase->depth = 0;
                raysBase->key = openrender::sampling::SampleKey{};
            }
            raysBase->index = i;
            raysBase->tmin = raysBase->bias;
            raysBase->t = raysBase->maxDist;
            raysBase->segmentStart = 0;                // A gather ray's segment starts at its origin and misses end at maxdist (spec 056)
            raysBase->segmentLimit = raysBase->maxDist;
            if (sampleMotion)
                raysBase->time = (drawTime(sub, sample) + lastGather->remainingSamples - 1) * temp;
            else
                raysBase->time = time[0];
            raysBase->flags = ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE | ATTRIBUTES_FLAGS_SPECULAR_VISIBLE;
            raysBase->tags = &tags[i];
            if (lastGather->patternOnly) {
                rays[numPattern++] = raysBase;
            }
            else if (dotvv(raysBase->dir, normalN) > 0) {
                rays[numExtRays++] = raysBase;
            }
            else {
                rays[numRealVertices - 1 - numIntRays++] = raysBase;
            }
        }
        raysBase++;
        normalN += 3;
        ++time;
    }

    // "samplepattern" (GitHub #202): no ray is traced. The ray: outputs are recorded as a trace would (the origin, the direction, the length: a miss's), every
    // active point takes the miss path (the else block runs for it) and the surface: outputs are left alone
    if (lastGather->patternOnly) {
        float **nonShade = lastGather->nonShadeOutputs;
        for (CGatherVariable *cVariable = lastGather->nonShadeOutputVars; cVariable != NULL; cVariable = cVariable->next)
            cVariable->record(*nonShade++, numPattern, (CGatherRay **)rays, NULL);
        for (int k = 0; k < numPattern; ++k)
            ++*rays[k]->tags;
        lastGather->numMisses = numPattern;
        numActive -= numPattern;
        numPassive += numPattern;
        return numActive == 0;
    }

    numActive -= numSuppressed;
    numPassive += numSuppressed;
    currentShadingState->numTraceSuppressed += numSuppressed;
    bool shouldJump = numSuppressed > 0 && numActive == 0;
    if ((numIntRays + numExtRays) > 0) {
        // No volume shader for rays built inside a volume step (FR-009: they have no spawning surface)
        const bool attachVolume = cAttributes != nullptr && !currentShadingState->volumeSegment;
        if (numIntRays > 0) {
            lastGather->begin(numIntRays, (CRay **)rays + numRealVertices - numIntRays, attachVolume ? shaderInstanceOf(cAttributes->interior()) : nullptr);
            lastGather->numMisses = 0;
            libshader::traceBundle(*this, lastGather, libshader::TraceKind::Gather);
            numActive -= lastGather->numMisses;
            numPassive += lastGather->numMisses;
        }
        if (numExtRays > 0) {
            lastGather->begin(numExtRays, (CRay **)rays, attachVolume ? shaderInstanceOf(cAttributes->exterior()) : nullptr);
            lastGather->numMisses = 0;
            libshader::traceBundle(*this, lastGather, libshader::TraceKind::Gather);
            numActive -= lastGather->numMisses;
            numPassive += lastGather->numMisses;
        }

        if (numActive == 0) {
            shouldJump = true;
        }
    }
    return shouldJump;
}

bool CShadingContext::gatherElseFlip(int *&tags, int &numActive, int &numPassive) {
    int numRealVertices = currentShadingState->numRealVertices;

    for (; numRealVertices > 0; numRealVertices--, tags++) {
        if (*tags <= 1) {
            if (*tags == 1) {
                *tags = 0;
                numActive++;
                numPassive--;
            }
            else {
                *tags = 1;
                numActive--;
                numPassive++;
            }
        }
    }

    return numActive == 0;
}

bool CShadingContext::gatherEndAdvance(CGatherBundle *&lastGather, int *&tags, int &numActive, int &numPassive) {
    int numRealVertices = currentShadingState->numRealVertices;

    const int step = lastGather->skipped ? 2 : 1;
    for (; numRealVertices > 0; numRealVertices--, tags++) {
        if (*tags) {
            *tags -= step;
            if (*tags == 0) {
                numActive++;
                numPassive--;
            }
        }
    }

    lastGather->numMisses = 0;
    if (lastGather->skipped)
        lastGather->remainingSamples = 0;
    lastGather->remainingSamples--;
    if (lastGather->remainingSamples > 0) {
        return true;
    }
    else {
        CGatherBundle *outer = lastGather->outer;
        delete lastGather;
        lastGather = outer;
        return false;
    }
}

// gatherHeader() shared setup. Byte-faithful transcription of GATHERHEADEREXPR_PRE
// (giFunctions.h), minus plBegin() and the two operand()-based loops that fill
// lastGather->outputs/nonShadeOutputs -- those decode bytecode operands directly
// and have no meaning outside the interpreter, so they stay in the caller. The
// caller passes an already-bound CGatherLookup and fills the returned bundle's
// outputs/nonShadeOutputs arrays (pre-allocated here) itself.
CGatherBundle *CShadingContext::gatherHeaderBegin(const CGatherLookup *lookup, const float *P, float samplesCount, float *&dPduOut, float *&dPdvOut, const char *category) {
    // The lighting gate (spec 035, FR-019): the count becomes 0, and gatherSample's gate branch then makes its one all-miss pass, so the
    // body runs for no point and the else for all of them. Without the gate a count of 0 or less (or a fraction below 1, or NaN) is no
    // pass at all (GitHub #257): gatherSample skips the construct.
    if (lightingGateClosed())
        samplesCount = 0;

    const int numVertices = currentShadingState->numVertices;
    CShadingScratch *scratch = &(currentShadingState->scratch);

    CGatherBundle *lastGather = new CGatherBundle(*this);
    lastGather->outer = currentShadingState->currentGather; // a gather inside another's block: the end gives the slot back (GitHub #536)
    lastGather->numOutputs = lookup->numOutputs;
    lastGather->numNonShadeOutputs = lookup->numNonShadeOutputs;
    lastGather->outputs = (float **)ralloc((lookup->numOutputs + lookup->numNonShadeOutputs) * sizeof(float *), threadMemory);
    lastGather->nonShadeOutputs = lastGather->outputs + lookup->numOutputs;
    lastGather->outputVars = lookup->outputs;
    lastGather->nonShadeOutputVars = lookup->nonShadeOutputs;
    const int numPasses = samplesCount > 0 ? (int)samplesCount : 0;
    lastGather->remainingSamples = numPasses;
    lastGather->numMisses = 0;
    lastGather->label = scratch->traceParams.label;
    lastGather->numSamples = numPasses;

    // The category (RISpec 3.3 section 13, GitHub #202): "" and "illuminance" are the plain gather, "samplepattern" makes the sample rays and traces none
    // of them, anything else warns once per shader and is the plain gather (what every category did before)
    if (category != nullptr && category[0] != '\0' && strcmp(category, "illuminance") != 0) {
        if (strcmp(category, "samplepattern") == 0) {
            lastGather->patternOnly = true;
        }
        else {
            const CShaderInstance *running = currentShadingState->currentShaderInstance;
            const CShader *description = running != nullptr ? running->shaderDescription() : nullptr;
            if (description == nullptr || description->firstDeprecation(CShader::UNKNOWN_GATHER_CATEGORY))
                warning(CODE_BADTOKEN, "gather(): unknown category \"%s\" (known: \"\", \"illuminance\", \"samplepattern\"); it gathers as \"illuminance\" (shader %s)\n", category, running != nullptr ? const_cast<CShaderInstance *>(running)->getName() : "?");
        }
    }
    assert(lastGather->label != NULL);

    float *dPdu = (float *)ralloc(numVertices * 6 * sizeof(float), threadMemory);
    float *dPdv = dPdu + numVertices * 3;
    duVector(dPdu, P);
    dvVector(dPdv, P);

    // Figure out the ray distribution
    lastGather->uniformDist = FALSE;
    if (scratch->gatherParams.distribution != NULL) {
        if (strcmp(scratch->gatherParams.distribution, "uniform") == 0)
            lastGather->uniformDist = TRUE;
        else if (strcmp(scratch->gatherParams.distribution, "cosine") == 0)
            lastGather->uniformDist = FALSE;
    }

    lastGather->rays = (CRay **)ralloc(numVertices * sizeof(CGatherRay *), threadMemory);
    lastGather->raysStorage = lastGather->rays;
    lastGather->raysBase = (CGatherRay *)ralloc(numVertices * sizeof(CGatherRay), threadMemory);

    dPduOut = dPdu;
    dPdvOut = dPdv;
    return lastGather;
}

// gatherHeader() per-vertex ray setup. Byte-faithful transcription of the
// GATHERHEADEREXPR body (giFunctions.h), minus plReady() (PL-cache/bytecode
// output-variable rebind, meaningless outside the interpreter -- the caller
// invokes plReady() itself, independently, since it has no effect on the ray
// math computed here).
void CShadingContext::gatherHeaderRay(CGatherRay *ray, const float *P, const float *D, float sampleConeVal, float *dPdu, float *dPdv, float duVal, float dvVal, int vertex, uint32_t *counts, unsigned callSite, uint32_t samplesPerCall) {
    CShadingScratch *scratch = &(currentShadingState->scratch);

    mulvf(dPdu, duVal);
    mulvf(dPdv, dvVal);
    {
        float tanCone = tanf(sampleConeVal);
        float clampedTan;
        if (0.0f > tanCone) {
            clampedTan = 0.0f;
        }
        else {
            clampedTan = tanCone;
        }
        if (1.0f < clampedTan) {
            ray->da = 1.0f;
        }
        else {
            ray->da = clampedTan;
        }
    }
    ray->db = (lengthv(dPdu) + lengthv(dPdv)) * 0.5f;
    ray->sampleCone = sampleConeVal;
    ray->sampleBase = scratch->traceParams.sampleBase;
    ray->bias = scratch->traceParams.bias;
    ray->maxDist = scratch->traceParams.maxDist;
    movvv(ray->gatherDir, D);
    movvv(ray->gatherP, P);
    movvv(ray->dPdu, dPdu);
    movvv(ray->dPdv, dPdv);

    // Spec 039: the sub-stream of this gather() call for this point (counts is null only when the caller passes none)
    ray->keyed = counts != nullptr;
    if (ray->keyed) {
        ray->sub = drawSubstream(vertex, counts, callSite, samplesPerCall, &ray->parentKey, &ray->occurrence);
        ray->callSite = callSite;
    }
}

// JIT equivalent of GATHERHEADEREXPR_PRE + the per-vertex GATHERHEADEREXPR/
// _UPDATE loop, minus plHash caching (each JIT call site builds its own
// CGatherLookup) and the operand()-based decoding (replaced by the caller-
// supplied names/valuePtrs/steps/isVarying arrays, compile-time-fixed at the
// JIT call site). Delegates to the same CGatherLookup::bind()/addOutput() and
// gatherHeaderBegin()/gatherHeaderRay() the interpreter uses; the bind-loop ->
// init() -> apply-uniform-overrides ordering below mirrors plBegin() exactly
// (execute.cpp).
void CShadingContext::jitGatherHeaderBegin(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite, const char *category) {
    CShadingState *ss = currentShadingState;
    const float samplesCount = gatherSamplesCount(samples, strideSamples, ss->tags, ss->numVertices);

    // GATHERHEADEREXPR_PRE's plBegin(CGatherLookup, 5): the overrides go
    // through CGatherLookup::bind(), the outputs through addOutput() (their
    // destIndex is the pair index), cached per call site like every JIT
    // parameter list (GitHub #55). The cached lookup outlives lastGather,
    // whose outputVars/nonShadeOutputVars alias its CGatherVariable lists, as
    // the interpreter's plHash entry does.
    const TJitParamList pl = {names, valuePtrs, steps, isVarying, numPairs};
    CGatherLookup *lookup = jitParameterList<CGatherLookup>(pl, callSite);

    float *dPdu, *dPdv;
    CGatherBundle *lastGather = gatherHeaderBegin(lookup, P, samplesCount, dPdu, dPdv, category);

    int cOutput = 0;
    for (CGatherVariable *var = lookup->outputs; var != NULL; var = var->next, cOutput++) {
        lastGather->outputs[cOutput] = (float *)valuePtrs[var->destIndex];
    }
    assert(cOutput == lookup->numOutputs);

    int cNonShade = 0;
    for (CGatherVariable *var = lookup->nonShadeOutputs; var != NULL; var = var->next, cNonShade++) {
        lastGather->nonShadeOutputs[cNonShade] = (float *)valuePtrs[var->destIndex];
    }

    const float *du = ss->varying[VARIABLE_DU];
    const float *dv = ss->varying[VARIABLE_DV];
    CGatherRay *rays = lastGather->raysBase;

    const int numVertices = ss->numVertices;
    uint32_t *drawCounts = drawCounters(callSite);
    for (int i = 0; i < numVertices; i++) {
        jitParameterListReady(lookup, pl, i);
        // Only the active vertices open a sub-stream (the interpreter's header skips the passive ones)
        gatherHeaderRay(rays, P, D, *sampleCone, dPdu, dPdv, *du, *dv, i, ss->tags[i] == 0 ? drawCounts : nullptr, callSite, samplesCount > 0 ? (uint32_t)samplesCount : 0u);
        dPdu += 3;
        dPdv += 3;
        D += strideD;
        P += strideP;
        du++;
        dv++;
        sampleCone += strideSampleCone;
        rays++;
    }

    ss->currentGather = lastGather;
}

#undef JIT_IDX
