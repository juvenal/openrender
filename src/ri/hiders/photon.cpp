/**
 * Project: openRender
 *
 * File: photon.cpp
 *
 * Description:
 *   This file implements the functionality for photon.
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
//  File				:	photon.cpp
//  Classes				:	CPhotonHider
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <algorithm>
#include <math.h>

#include "common/diagnostics.h"
#include "common/cancel.h"
#include "common/memory.h"
#include "object.h"
#include "photon.h"
#include "hiderAbi.hpp"
#include "hiderFrameValue.h"
#include "hiderRegistry.h"
#include "photonMapAccess.h"
#include "libshader/shading/areaLightControls.h"
#include "common/random.h"
#include "renderer.h"
#include "ri_config.h"
#include "common/stats.h"

static vector spectrumSpline[] = {{0, 0, 0},
                                  {0, 0, 0},
                                  {1, 0, 0},
                                  {1, 0.72f, 0},
                                  {0, 1, 0},
                                  {0, 0.72f, 1},
                                  {0, 0, 1},
                                  {0, 0, 0},
                                  {0, 0, 0}};

// A phony surface class
class CPhonySurface : public CSurface {
    public:
        CPhonySurface(CAttributes *a, CXform *x) : CSurface(a, x) {}
        ~CPhonySurface() {}

        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }
};

// Spec 039: a photon draws from the sampler sub-stream of its own identity,
// hash(seed, frame, light, index in the frame's sequence), so it does not matter
// which thread traces it. The sites stand in for the call-site ordinal.
static const unsigned kPhotonEmitSite = 0xFF11;  // Where the photon leaves the light
static const unsigned kPhotonTraceSite = 0xFF12; // Its bounces

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	CPhotonHider
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPhotonHider::CPhotonHider(int thread, CAttributes *a) : CHider(thread) {
    context.setIlluminationHook(this);

    CRenderer::raytracingFlags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
    bias = a->bias;
    phony = new CPhonySurface(a, hiderFrameValue().world);
    phony->attach();

    numTracedPhotons = 0;

    // Set by the solar/illuminate begin hooks and renderingLoop() before use
    powerScale = 0;
    photonPower = 0;
    worldRadius = 0;
    initv(worldCenter, 0, 0, 0);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	~CPhotonHider
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CPhotonHider::~CPhotonHider() {
    openrender::shading::CPhotonMapRefTarget *cMap;

    // Balance the maps that have been modified
    while ((cMap = balanceList.pop()) != NULL) {
        // Note that we are single threaded in the destructor
        // but we may have items in this list which are already written
        // write() takes care of this
        // A cancelled frame writes no data file (spec 067, M1): the map would hold some of the photons
        if (!discardFrameData())
            cMap->writePhotons(hiderFrameValue().world);
    }

    phony->detach();

    // Update the stats
    stats.numPhotonRays += numTracedPhotons;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	renderFrame
// Description			:	Renders the frame
// Return Value			:	-
// Comments				:
void CPhotonHider::renderingLoop() {
    CRenderer::CJob job;

    // This is da loop
    while (TRUE) {

        // Get the job from the renderer
        CRenderer::dispatchJob(context.thread, job);

        if (job.type == CRenderer::CJob::TERMINATE) {
            break;
        }
        else if (job.type == CRenderer::CJob::PHOTON_BUNDLE) {

            // Compute the world bounding sphere
            vector tmp;
            addvv(worldCenter, hiderFrameValue().worldBmin, hiderFrameValue().worldBmax);
            mulvf(worldCenter, 0.5f);
            subvv(tmp, hiderFrameValue().worldBmax, worldCenter);
            worldRadius = lengthv(tmp);

            // The actual photon tracing stage
            const int numLights = hiderFrameValue().allLights->numItems;
            CShaderInstance **lights = hiderFrameValue().allLights->array;
            int i, j;
            for (i = 0; i < numLights; i++) {
                CShaderInstance *cLight = lights[i];
                CShadedLight **alights = &context.currentShadingState->alights;
                int emit;
                float *Clsave;

                // A light created by AreaLightSource emits from points of its emitters (spec 057, FR-013); a classic light is as it always was
                const openrender::shading::AreaLightInfo areaInfo = areaLight(context, cLight);
                if (areaInfo.bound) {
                    // off at the light or scene level, or no emitting geometry: the light emits nothing (as it contributes nothing to shading)
                    const openrender::shading::AreaLightControls controls = openrender::shading::resolveAreaLightControls(0, openrender::shading::AreaLightMode::Unset, areaInfo);
                    if (controls.mode == openrender::shading::AreaLightMode::Off || !(areaInfo.totalArea > 0.0))
                        continue;
                }

                // Figure out how much we want to emit
                emit = job.numPhotons;

                if (emit > 0) {
                    photonPower = 1 / (float)hiderFrameValue().numEmitPhotons;

                    while (emit > 0) {
                        int numVertices;
                        if (emit < hiderFrameValue().maxGridSize) {
                            numVertices = emit;
                        }
                        else {
                            numVertices = hiderFrameValue().maxGridSize;
                        }

                        context.currentShadingState->numVertices = numVertices;
                        context.currentShadingState->numRealVertices = numVertices;
                        context.currentShadingState->numUvertices = -1;
                        context.currentShadingState->numVvertices = -1;
                        context.currentShadingState->numActive = numVertices;
                        context.currentShadingState->numPassive = 0;
                        context.currentShadingState->shadingDim = SHADING_0D;
                        context.setShadedObject(phony, openrender::shading::ObjectHandle{static_cast<const CObject *>(phony)}, phony->attributes);
                        context.currentShadingState->lightCategory = 0;

                        // Ensure there's space for the ambient lights
                        memBegin(context.threadMemory);
                        *alights = (CShadedLight *)ralloc(sizeof(CShadedLight), context.threadMemory);
                        (*alights)->savedState = (float **)ralloc(2 * sizeof(float *), context.threadMemory);
                        (*alights)->savedState[1] = (float *)ralloc(3 * sizeof(float) * numVertices, context.threadMemory);
                        (*alights)->savedState[0] = NULL; /* ambient lights do not use tags or save L */
                        (*alights)->savedOl = NULL;       /* nor Ol: never copied in (spec 059); ralloc does not zero */
                        (*alights)->distant = false;      /* never a currentLight (spec 060); ralloc does not zero */
                        (*alights)->cone = false;         /* spec 041: not a solar block */
                        (*alights)->lightTags = NULL;
                        (*alights)->instance = NULL;
                        (*alights)->next = NULL;

                        // Reset the state
                        context.currentShadingState->lights = NULL;       // Lights			:	Cool
                        context.currentShadingState->currentLight = NULL; // Light iterator	:	Cool
                        context.currentShadingState->freeLights = NULL;   // Free light list	:	Cool

                        Clsave = (*alights)->savedState[1];

                        int *tags = context.currentShadingState->tags;
                        for (j = 0; j < numVertices; j++) {
                            initv(Clsave, 0, 0, 0); // Ambient lights	:	Cool
                            tags[j] = 0;            // Exec tags		:	Cool
                            Clsave += 3;
                        }

                        // Give the photons of this chunk their identities (spec 039)
                        {
                            context.resetDrawOccurrences();
                            const int firstOfChunk = job.firstPhoton + (job.numPhotons - emit);
                            for (j = 0; j < numVertices; j++)
                                context.currentShadingState->pointKeys[j] = openrender::sampling::cellKey(openrender::sampling::detail::mix(0xF07011ull, (uint64_t)i), 0.0f, 0.0f,
                                                                                                  (uint32_t)(firstOfChunk + j), context.samplingConfig().frame, context.samplingConfig().seed);
                            context.currentShadingState->batchKey = openrender::sampling::detail::mix(0xBA7C4F0ull, (uint64_t)i, (uint64_t)firstOfChunk);
                        }

                        // A bound light: one point of its emitters for every photon, drawn from the photon's own sub-stream, written into the light
                        // shader's globals (P, N, Ng, dPdu, dPdv, u, v, s, t), where the shader reads them (spec 057)
                        if (areaInfo.bound) {
                            float **vary = context.currentShadingState->varying;
                            float *u1 = (float *)ralloc(sizeof(float) * numVertices, context.threadMemory);
                            float *u2 = (float *)ralloc(sizeof(float) * numVertices, context.threadMemory);
                            float *shutter = (float *)ralloc(sizeof(float) * numVertices, context.threadMemory);
                            float *pdfA = (float *)ralloc(sizeof(float) * numVertices, context.threadMemory);
                            uint32_t *emitterCounts = context.drawCounters(openrender::sampling::kAreaLightPhotonSite);
                            for (j = 0; j < numVertices; j++) {
                                context.bindDraws(j, emitterCounts, openrender::sampling::kAreaLightPhotonSite, 2);
                                u1[j] = context.drawNext();
                                u2[j] = context.drawNext();
                                shutter[j] = 0.0f; // shutter open: the photon's own time is drawn later, as for a classic light
                            }
                            sampleEmitters(context, cLight, numVertices, u1, u2, shutter, vary, pdfA);
                            boundP = vary[VARIABLE_P];
                            boundN = vary[VARIABLE_N];
                            boundScale = (float)areaInfo.totalArea; // 1 / pdfA: the draws are uniform by area over the emitters
                        }

                        // Prepare the lightsource parameters
                        context.currentShadingState->locals[ACCESSOR_LIGHTSOURCE] = cLight->prepare(context.threadMemory, context.currentShadingState->varying, numVertices);

                        // Execute the light source shader
                        cLight->illuminate(&context, context.currentShadingState->locals[ACCESSOR_LIGHTSOURCE]);

                        boundP = nullptr;
                        boundN = nullptr;
                        boundScale = 1.0f;

                        // Restore the thread memory
                        memEnd(context.threadMemory);

                        // We emitted this many photons
                        emit -= numVertices;
                    }
                }
            }
        }
        else {
            error(CODE_BUG, "Unexpected job type in photon hider\n");
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	solarBegin
// Description			:	Solar begin hook
// Return Value			:	-
// Comments				:
void CPhotonHider::solarBegin(const float *L, const float *) {
    if (L == NULL) {
        // solar() with no arguments: light arrives from every direction, with
        // Cl the radiance from each. Every photon gets its own direction,
        // uniform over the sphere, and starts on the disc of radius
        // worldRadius through worldCenter perpendicular to it, as the
        // directional case below does for its single axis (solarEnd() moves
        // it back by worldRadius along L). The sampling density is
        // 1 / (4 pi) over directions times 1 / (pi R^2) over the disc, so
        // powerScale is its inverse, matching 4 pi for a point light, 2 pi
        // for the hemisphere and pi R^2 for the directional disc. (GitHub #52:
        // this branch used to do nothing, so solarEnd() traced from stale L,
        // Ps and powerScale.)
        float **varying = context.currentShadingState->varying;
        float *shaderL = varying[VARIABLE_L];
        float *shaderPs = varying[VARIABLE_PS];
        int numVertices = context.currentShadingState->numVertices;
        float r4[4];
        vector X, Y, helper;

        powerScale = (float)(4 * C_PI * C_PI * worldRadius * worldRadius);

        const int totalVertices = numVertices;
        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        for (; numVertices > 0; numVertices--, shaderL += 3, shaderPs += 3) {
            context.bindDraws(totalVertices - numVertices, emitCounts, kPhotonEmitSite, 1);
            r4[0] = context.drawNext();
            r4[1] = context.drawNext();
            r4[2] = context.drawNext();
            r4[3] = context.drawNext();

            // Uniform direction on the unit sphere
            const float z = 1 - 2 * r4[0];
            const float s = sqrtf(std::max(0.0f, 1 - z * z));
            const float phi = (float)(r4[1] * 2 * C_PI);
            initv(shaderL, s * cosf(phi), s * sinf(phi), z);

            // An orthonormal basis perpendicular to it, from a coordinate
            // axis at least 30 degrees from parallel to it (the fixed helper
            // of the directional case degenerates near its own direction)
            if (fabsf(shaderL[0]) < 0.5f) {
                initv(helper, 1, 0, 0);
            }
            else {
                initv(helper, 0, 1, 0);
            }
            crossvv(X, shaderL, helper);
            normalizev(X);
            crossvv(Y, X, shaderL);

            // Uniform point on the disc
            const float r = sqrtf(r4[2]) * worldRadius;
            const float theta = (float)(r4[3] * 2 * C_PI);
            mulvf(X, r * cosf(theta));
            mulvf(Y, r * sinf(theta));
            addvv(shaderPs, worldCenter, X);
            addvv(shaderPs, Y);
        }
    }
    else {
        float **varying = context.currentShadingState->varying;
        float *shaderL = varying[VARIABLE_L];
        float *shaderPs = varying[VARIABLE_PS];
        int numVertices = context.currentShadingState->numVertices;
        float xy[2];
        vector cX;
        vector X, Y;

        powerScale = (float)(C_PI * worldRadius * worldRadius);

        initv(Y, 1, 2, 3);
        crossvv(X, L, Y);
        crossvv(Y, X, L);
        normalizev(X);
        normalizev(Y);
        mulvf(X, worldRadius);
        mulvf(Y, worldRadius);

        // Generate the solar samples
        const int totalVertices = numVertices;
        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        for (; numVertices > 0; numVertices--, shaderL += 3, shaderPs += 3) {
            context.bindDraws(totalVertices - numVertices, emitCounts, kPhotonEmitSite, 1);
            xy[0] = context.drawNext();
            xy[1] = context.drawNext();

            const float r = sqrtf(xy[0]);
            const float theta = (float)(xy[1] * 2 * C_PI);

            mulvf(cX, X, r * cosf(theta));
            mulvf(shaderPs, Y, r * sinf(theta));
            addvv(shaderPs, cX);
            addvv(shaderPs, worldCenter);
            normalizev(shaderL, L);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	solarEnd
// Description			:	Solar end hook
// Return Value			:	-
// Comments				:
void CPhotonHider::solarEnd() {
    int numVertices = context.currentShadingState->numVertices;
    float **varying = context.currentShadingState->varying;

    // Photon casting
    float *Ps = varying[VARIABLE_PS];
    float *L = varying[VARIABLE_L];
    float *Cl = varying[VARIABLE_CL];
    int i;

    if (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLESPECTRUM) {
        vector T;
        vector Ce, Cc;
        const float *ubasis = (const float *)RiBSplineBasis;
        const int numPoints = sizeof(spectrumSpline) / (sizeof(float) * 3);
        const int step = 1;
        const int n = (numPoints - 4) / step + 1;

        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        uint32_t *traceCounts = context.drawCounters(kPhotonTraceSite);
        for (i = numVertices; i > 0; i--, Ps += 3, L += 3, Cl += 3) {
            context.bindDraws(numVertices - i, emitCounts, kPhotonEmitSite, 1);
            float wavelen = context.drawNext();
            int piece = (int)floor(wavelen * n);
            int pieceid = piece * step;
            float u = wavelen * n - piece;

            float tmp[4];
            float ub[4];

            ub[3] = 1;
            ub[2] = u;
            ub[1] = u * u;
            ub[0] = u * ub[2];

            tmp[0] = ub[0] * ubasis[element(0, 0)] + ub[1] * ubasis[element(0, 1)] + ub[2] * ubasis[element(0, 2)] + ub[3] * ubasis[element(0, 3)];
            tmp[1] = ub[0] * ubasis[element(1, 0)] + ub[1] * ubasis[element(1, 1)] + ub[2] * ubasis[element(1, 2)] + ub[3] * ubasis[element(1, 3)];
            tmp[2] = ub[0] * ubasis[element(2, 0)] + ub[1] * ubasis[element(2, 1)] + ub[2] * ubasis[element(2, 2)] + ub[3] * ubasis[element(2, 3)];
            tmp[3] = ub[0] * ubasis[element(3, 0)] + ub[1] * ubasis[element(3, 1)] + ub[2] * ubasis[element(3, 2)] + ub[3] * ubasis[element(3, 3)];

            Ce[0] = tmp[0] * spectrumSpline[pieceid + 0][0] +
                    tmp[1] * spectrumSpline[pieceid + 1][0] +
                    tmp[2] * spectrumSpline[pieceid + 2][0] +
                    tmp[3] * spectrumSpline[pieceid + 3][0];
            Ce[1] = tmp[0] * spectrumSpline[pieceid + 0][1] +
                    tmp[1] * spectrumSpline[pieceid + 1][1] +
                    tmp[2] * spectrumSpline[pieceid + 2][1] +
                    tmp[3] * spectrumSpline[pieceid + 3][1];
            Ce[2] = tmp[0] * spectrumSpline[pieceid + 0][2] +
                    tmp[1] * spectrumSpline[pieceid + 1][2] +
                    tmp[2] * spectrumSpline[pieceid + 2][2] +
                    tmp[3] * spectrumSpline[pieceid + 3][2];
            mulvv(Cc, Cl, Ce);

            mulvf(T, L, worldRadius);
            subvv(Ps, T);
            mulvf(Cc, powerScale * photonPower * boundScale);
            context.bindDraws(numVertices - i, traceCounts, kPhotonTraceSite, 1);
            tracePhoton(Ps, L, Cc, wavelen, context.currentShadingState->pointKeys[numVertices - i].full);
        }
    }
    else {
        uint32_t *traceCounts = context.drawCounters(kPhotonTraceSite);
        for (i = numVertices; i > 0; i--, Ps += 3, L += 3, Cl += 3) {
            vector T;

            mulvf(T, L, worldRadius);
            subvv(Ps, T);
            mulvf(Cl, powerScale * photonPower * boundScale);
            context.bindDraws(numVertices - i, traceCounts, kPhotonTraceSite, 1);
            tracePhoton(Ps, L, Cl, 0.5, context.currentShadingState->pointKeys[numVertices - i].full);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	illuminateBegin
// Description			:	Illuminate begin hook
// Return Value			:	-
// Comments				:
void CPhotonHider::illuminateBegin(const float *P, const float *N, const float *theta) {
    float **varying = context.currentShadingState->varying;
    int numVertices = context.currentShadingState->numVertices;
    float *shaderPs = varying[VARIABLE_PS];
    float *shaderL = varying[VARIABLE_L];

    if (theta == NULL) {
        // We must be a point light source
        powerScale = (float)(4 * C_PI);

        // Save the tangent of the angle for the ray differential
        varying[VARIABLE_PW][0] = DEFAULT_RAY_DA;

        const int totalVertices = numVertices;
        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        for (; numVertices > 0; numVertices--, shaderPs += 3, shaderL += 3) {
            context.bindDraws(totalVertices - numVertices, emitCounts, kPhotonEmitSite, 1);
            // Sample a direction in the unit sphere
            do {
                shaderL[0] = context.drawNext();
                shaderL[1] = context.drawNext();
                shaderL[2] = context.drawNext();

                shaderL[0] = 2 * shaderL[0] - 1;
                shaderL[1] = 2 * shaderL[1] - 1;
                shaderL[2] = 2 * shaderL[2] - 1;
            } while (dotvv(shaderL, shaderL) > 1);

            // Compute the point being shaded
            normalizev(shaderL);
            addvv(shaderPs, boundP != nullptr ? boundP + 3 * (totalVertices - numVertices) : P, shaderL);
        }
    }
    else {
        // We must be an area light source
        powerScale = (float)(2 * C_PI);

        assert(N != NULL);

        // Save the tangent of the angle for the ray differential
        float tanTheta = tanf(theta[0]);
        float minDa;
        if (tanTheta < DEFAULT_RAY_DA) {
            minDa = tanTheta;
        }
        else {
            minDa = DEFAULT_RAY_DA;
        }
        varying[VARIABLE_PW][0] = minDa;

        const int totalVertices = numVertices;
        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        for (; numVertices > 0; numVertices--, shaderPs += 3, shaderL += 3) {

            // Sample a direction in the unit sphere
            {
                context.bindDraws(totalVertices - numVertices, emitCounts, kPhotonEmitSite, 1);
                const float u = context.drawNext(), v = context.drawNext();
                sampleHemisphere(shaderL, boundN != nullptr ? boundN + 3 * (totalVertices - numVertices) : N, theta[0], openrender::sampling::Sample2D{u, v});
            }

            // Compute the point being shaded
            normalizev(shaderL);
            addvv(shaderPs, boundP != nullptr ? boundP + 3 * (totalVertices - numVertices) : P, shaderL);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	illuminateEnd
// Description			:	Illuminate end hook
// Return Value			:	-
// Comments				:
void CPhotonHider::illuminateEnd() {
    int numVertices = context.currentShadingState->numVertices;
    float **varying = context.currentShadingState->varying;
    float *Ps = varying[VARIABLE_PS];
    float *L = varying[VARIABLE_L];
    float *Cl = varying[VARIABLE_CL];
    int i;

    if (hiderFrameValue().flags & OPTIONS_FLAGS_SAMPLESPECTRUM) {
        vector Ce, Cc;
        float *ubasis = (float *)RiBSplineBasis;
        const int numPoints = sizeof(spectrumSpline) / (sizeof(float) * 3);
        const int step = 1;
        const int n = (numPoints - 4) / step + 1;

        uint32_t *emitCounts = context.drawCounters(kPhotonEmitSite);
        uint32_t *traceCounts = context.drawCounters(kPhotonTraceSite);
        for (i = numVertices; i > 0; i--, Ps += 3, L += 3, Cl += 3) {
            context.bindDraws(numVertices - i, emitCounts, kPhotonEmitSite, 1);
            float wavelen = context.drawNext();
            int piece = (int)floor(wavelen * n);
            int pieceid = piece * step;
            float u = wavelen * n - piece;

            float tmp[4];
            float ub[4];

            ub[3] = 1;
            ub[2] = u;
            ub[1] = u * u;
            ub[0] = u * ub[2];

            tmp[0] = ub[0] * ubasis[element(0, 0)] + ub[1] * ubasis[element(0, 1)] + ub[2] * ubasis[element(0, 2)] + ub[3] * ubasis[element(0, 3)];
            tmp[1] = ub[0] * ubasis[element(1, 0)] + ub[1] * ubasis[element(1, 1)] + ub[2] * ubasis[element(1, 2)] + ub[3] * ubasis[element(1, 3)];
            tmp[2] = ub[0] * ubasis[element(2, 0)] + ub[1] * ubasis[element(2, 1)] + ub[2] * ubasis[element(2, 2)] + ub[3] * ubasis[element(2, 3)];
            tmp[3] = ub[0] * ubasis[element(3, 0)] + ub[1] * ubasis[element(3, 1)] + ub[2] * ubasis[element(3, 2)] + ub[3] * ubasis[element(3, 3)];

            Ce[0] = tmp[0] * spectrumSpline[pieceid + 0][0] +
                    tmp[1] * spectrumSpline[pieceid + 1][0] +
                    tmp[2] * spectrumSpline[pieceid + 2][0] +
                    tmp[3] * spectrumSpline[pieceid + 3][0];
            Ce[1] = tmp[0] * spectrumSpline[pieceid + 0][1] +
                    tmp[1] * spectrumSpline[pieceid + 1][1] +
                    tmp[2] * spectrumSpline[pieceid + 2][1] +
                    tmp[3] * spectrumSpline[pieceid + 3][1];
            Ce[2] = tmp[0] * spectrumSpline[pieceid + 0][2] +
                    tmp[1] * spectrumSpline[pieceid + 1][2] +
                    tmp[2] * spectrumSpline[pieceid + 2][2] +
                    tmp[3] * spectrumSpline[pieceid + 3][2];
            mulvv(Cc, Cl, Ce);

            subvv(Ps, L);
            mulvf(Cc, powerScale * photonPower * boundScale);
            context.bindDraws(numVertices - i, traceCounts, kPhotonTraceSite, 1);
            tracePhoton(Ps, L, Cc, wavelen, context.currentShadingState->pointKeys[numVertices - i].full);
        }
    }
    else {
        uint32_t *traceCounts = context.drawCounters(kPhotonTraceSite);
        for (i = numVertices; i > 0; i--, Ps += 3, L += 3, Cl += 3) {
            subvv(Ps, L);
            mulvf(Cl, powerScale * photonPower * boundScale);
            context.bindDraws(numVertices - i, traceCounts, kPhotonTraceSite, 1);
            tracePhoton(Ps, L, Cl, 0.5, context.currentShadingState->pointKeys[numVertices - i].full);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonHider
// Method				:	tracePhotons
// Description			:	Trace the photons generated by a light source
// Return Value			:	-
// Comments				:
void CPhotonHider::tracePhoton(float *P, float *L, float *C, float wavelength, uint64_t pointKeyFull) {
    CRay ray;
    vector Cl, Pl, Nl;
    int numDiffuseBounces, numSpecularBounces, lastBounceSpecular;

    ray.flags = ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;

    // The L must be unit vector
    assert((dotvv(L, L) - 1) * (dotvv(L, L) - 1) < 0.00001);

    movvv(ray.from, P);
    movvv(ray.dir, L);
    movvv(Cl, C);

    // The maximum number of diffuse and specular bounces
    numDiffuseBounces = 0;
    numSpecularBounces = 0;
    lastBounceSpecular = FALSE;

    // The intersection bias
    ray.tmin = bias;
    ray.da = 0;
    ray.db = C_INFINITY;

processBounce:;

    // Set misc variables
    ray.t = C_INFINITY;
    ray.time = context.drawNext();

    // Trace the ray in the scene
    numTracedPhotons++;
    traceRayImpl(context, &ray);

    // Do we have an intersection ?
    if (ray.object != NULL) {
        CAttributes *attributes = ray.object->attributes;
        const float *surfaceColor = attributes->surfaceColor;

        if (attributes->flags & ATTRIBUTES_FLAGS_ILLUMINATE_FRONT_ONLY) {
            if (dotvv(ray.N, ray.dir) > 0)
                return;
        }

        mulvf(Pl, ray.dir, ray.t);
        addvv(Pl, ray.from);

        // Process this hit
        switch (attributes->shadingModel) {

            // Matte surface
            case SM_MATTE:
            {
                openrender::shading::CPhotonMapRefTarget *globalMap;
                openrender::shading::CPhotonMapRefTarget *causticMap;

                // Compute the normalized normal vector at the intersection
                normalizev(Nl, ray.N);
                if (dotvv(ray.dir, Nl) > 0) {
                    mulvf(Nl, -1);
                }

                // Save the photon
                if ((globalMap = openrender::shading::photonMapOf(attributes->globalMap)) != NULL) {
                    // One critical section in the store: the first photon of the frame resets the map and the one thread that stored it
                    // puts the map on its balance list
                    if (globalMap->storePhotonForFrame(Pl, Nl, ray.dir, Cl, openrender::shading::photonKey(pointKeyFull, (uint32_t)(numDiffuseBounces + numSpecularBounces)))) {
                        balanceList.push(globalMap);
                    }
                }

                if ((causticMap = openrender::shading::photonMapOf(attributes->causticMap)) != NULL) {
                    if (lastBounceSpecular) {
                        if (causticMap->storePhotonForFrame(Pl, Nl, ray.dir, Cl, openrender::shading::photonKey(pointKeyFull, (uint32_t)(numDiffuseBounces + numSpecularBounces)))) {
                            balanceList.push(causticMap);
                        }

                        return;
                    }
                }

                // Check if we hit the maximum number of bounces
                if (numDiffuseBounces >= attributes->maxDiffuseDepth)
                    return;
                numDiffuseBounces++;

                // Sample the reflection direction
                {
                    const float u = context.drawNext(), v = context.drawNext();
                    sampleCosineHemisphere(ray.dir, Nl, (float)(C_PI / 2.0), openrender::sampling::Sample2D{u, v});
                }
                assert(dotvv(Nl, ray.dir) > 0);
                normalizev(ray.dir);

                // Bounce the photon
                mulvv(Cl, surfaceColor);

                // Process the current hit
                movvv(ray.from, Pl);
                ray.tmin = attributes->bias;
                lastBounceSpecular = FALSE;

                // We just hit a diffuse surface, so set the ray differential to something big

                goto processBounce;
            }

            break;

            case SM_TRANSLUCENT:
                // Not supported
                break;
            case SM_CHROME:
            {
                vector Ll;

                // Check if we hit the maximum number of bounces
                if (numSpecularBounces >= attributes->maxSpecularDepth)
                    return;
                numSpecularBounces++;

                // Sample the reflection direction
                normalizev(Nl, ray.N);
                if (dotvv(ray.dir, Nl) > 0) {
                    mulvf(Nl, -1);
                }

                movvv(Ll, ray.dir);
                reflect(ray.dir, Ll, Nl);

                // Modulate by surface color
                mulvv(Cl, surfaceColor);

                // Bounce the photon
                movvv(ray.from, Pl);
                ray.tmin = attributes->bias;
                lastBounceSpecular = TRUE;

                // No change in the ray differentials
                goto processBounce;
            } break;

            case SM_GLASS:
            {
                float eta;
                float Kr, Kt;
                vector R, T;

                // Check if we hit the maximum number of bounces
                if (numSpecularBounces >= attributes->maxSpecularDepth)
                    return;
                numSpecularBounces++;

                // Sample the reflection direction
                normalizev(Nl, ray.N);
                if (dotvv(ray.dir, Nl) > 0) {
                    mulvf(Nl, -1);
                    eta = 1.5f;
                }
                else {
                    eta = 1 / 1.5f;
                }

                assert(dotvv(ray.dir, Nl) < 0);
                fresnel(ray.dir, Nl, eta, Kr, Kt, R, T);

                // Decide on reflection or refraction
                if (context.drawNext() <= Kr) {
                    assert(dotvv(R, R) > 0);
                    normalizev(ray.dir, R);
                }
                else {
                    assert(dotvv(T, T) > 0);
                    normalizev(ray.dir, T);
                    // Modulate by surface color for transmitted photons
                    mulvv(Cl, surfaceColor);
                }

                // Bounce the photon
                movvv(ray.from, Pl);
                ray.tmin = attributes->bias;
                lastBounceSpecular = TRUE;

                // No change in the ray differential

                goto processBounce;
            } break;

            case SM_WATER:
            {
                float eta;
                float Kr, Kt;
                vector R, T;

                // Check if we hit the maximum number of bounces
                if (numSpecularBounces >= attributes->maxSpecularDepth)
                    return;
                numSpecularBounces++;

                // Sample the reflection direction
                normalizev(Nl, ray.N);
                if (dotvv(ray.dir, Nl) > 0) {
                    mulvf(Nl, -1);
                    eta = 1.3333333f;
                }
                else {
                    eta = 1 / 1.3333333f;
                }

                assert(dotvv(ray.dir, Nl) < 0);
                fresnel(ray.dir, Nl, eta, Kr, Kt, R, T);

                // Decide on reflection or refraction
                if (context.drawNext() <= Kr) {
                    assert(dotvv(R, R) > 0);
                    normalizev(ray.dir, R);
                }
                else {
                    assert(dotvv(T, T) > 0);
                    normalizev(ray.dir, T);
                    // Modulate by surface color for transmitted photons
                    mulvv(Cl, surfaceColor);
                }

                // Bounce the photon
                movvv(ray.from, Pl);
                ray.tmin = attributes->bias;
                lastBounceSpecular = TRUE;

                goto processBounce;
            } break;

            case SM_DIELECTRIC:
            {
                float eta;
                float Kr, Kt;
                vector R, T;

                // Check if we hit the maximum number of bounces
                if (numSpecularBounces >= attributes->maxSpecularDepth)
                    return;
                numSpecularBounces++;

                // Calculate the effective ior: wavelength 0 is the red end of spectrumSpline, so red sees iorrange[0] and blue iorrange[1]
                float iorR = attributes->photonIor[0];
                float iorB = attributes->photonIor[1];

                float ior = ((1.0f - wavelength) * iorR + wavelength * iorB);

                // Sample the reflection direction
                normalizev(Nl, ray.N);
                if (dotvv(ray.dir, Nl) > 0) {
                    mulvf(Nl, -1);
                    eta = ior;
                }
                else {
                    eta = 1 / ior;
                }

                assert(dotvv(ray.dir, Nl) < 0);
                fresnel(ray.dir, Nl, eta, Kr, Kt, R, T);

                // Decide on reflection or refraction
                if (context.drawNext() <= Kr) {
                    assert(dotvv(R, R) > 0);
                    normalizev(ray.dir, R);
                }
                else {
                    assert(dotvv(T, T) > 0);
                    normalizev(ray.dir, T);
                    // Modulate by surface color for transmitted photons
                    mulvv(Cl, surfaceColor);
                }

                // Bounce the photon
                movvv(ray.from, Pl);
                ray.tmin = attributes->bias;
                lastBounceSpecular = TRUE;

                // No change in the ray differential
                goto processBounce;
            } break;
            case SM_TRANSPARENT:
            {
                vector tmp;

                // Just keep on tracing the ray
                mulvf(tmp, ray.dir, ray.t);
                addvv(ray.from, tmp);
                Cl[0] *= (1 - attributes->surfaceOpacity[0]);
                Cl[1] *= (1 - attributes->surfaceOpacity[1]);
                Cl[2] *= (1 - attributes->surfaceOpacity[2]);

                // No change in the ray differential
            } break;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// The registration table of this hider (spec 030, contracts/hider-registration.md "Built-in registrations")
namespace {

    const OrCapability kPhotonProvides[] = {{OR_CAP_ILLUMINATION_HOOK, OR_CAP_VERSION}};

    OrHiderInstance *photonCreate(const OrHiderCreateInfo *info) {
        const SHiderFrame &frame = frameOf(info->frame);
        return instanceOf(new CPhotonHider(info->thread, frame.acquireWorldAttributes(frame.host)));
    }

    void photonDestroy(OrHiderInstance *instance) {
        delete hiderOf(instance);
    }

    const OrHiderTable kPhotonTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION},
        "photon",
        nullptr,
        0,
        kPhotonProvides,
        1,
        OR_HIDER_DISPATCH_PHOTONS,
        nullptr,
        photonCreate,
        photonDestroy,
    };

} // namespace

const OrHiderTable *orHiderTablePhoton() {
    return &kPhotonTable;
}
