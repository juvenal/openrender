/**
 * Project: openRender
 *
 * File: areaLights.cpp
 *
 * Description:
 *   Spec 057 (area-light geometry): the Hiders' side of IAreaLightSampler (libshader/shading/areaLightSampler.h). A CHider answers
 *   whether a light is bound and what its controls are from the frame's emitter registry (Geometry), and draws points on a bound
 *   light's emitters: the registry's set chooses a leaf and a point uniformly by area (a pure function of the two numbers Shading
 *   draws), and this file evaluates the leaf's own globals at the drawn point, at the receiver's time, the way a ray hit does (the
 *   leaf's sample() and interpolate()) but without running a shader.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <string.h>

#include "common/algebra.h"
#include "common/memory.h"
#include "declarations.h"
#include "emitterRegistry.h"
#include "hider.h"
#include "object.h"

using namespace openrender::shading;

AreaLightInfo CHider::areaLight(CShadingContext &, const CShaderGroupRefTarget *light) {
    AreaLightInfo info;
    const CEmitterRegistry &registry = emitterRegistry();
    const CEmitterSet *set = registry.find(light);
    if (set == nullptr)
        return info; // a classic light

    // Resolution is done once for the frame by the renderer core before any thread renders; call_once makes a later call free (and
    // covers a context the core did not prepare)
    set->resolve(*this);

    info.bound = true;
    info.lightSamples = set->lightSamples();
    info.lightMode = static_cast<AreaLightMode>(static_cast<uint8_t>(set->lightMode()));
    info.sceneSamples = registry.sceneSamples();
    info.sceneMode = static_cast<AreaLightMode>(static_cast<uint8_t>(registry.sceneMode()));
    info.totalArea = set->totalArea();
    return info;
}

namespace {

    // The scratch table of an emitter evaluation: a buffer of one point for every global the leaf's sample() may write (it writes only what the primitive carries, but
    // never through a null pointer), no shader locals bound. Lives on the thread's memory for the length of one call.
    struct EmitterScratch {
            float **vary;
            float ***locals;
    };

    EmitterScratch makeEmitterScratch(CMemPage *&memory) {
        const int numGlobals = CDeclarations::numGlobals();
        EmitterScratch scratch;
        scratch.vary = (float **)ralloc(sizeof(float *) * numGlobals, memory);
        scratch.locals = (float ***)ralloc(sizeof(float **) * NUM_ACCESSORS, memory); // no shader locals bound
        for (int a = 0; a < NUM_ACCESSORS; a++)
            scratch.locals[a] = nullptr;
        for (int g = 0; g < numGlobals; g++) {
            const CVariable *var = CDeclarations::global(g);
            const int bytes = (int)(var->numFloats * (sizeof(char *) > sizeof(float) ? sizeof(char *) : sizeof(float)));
            scratch.vary[g] = (float *)ralloc(bytes, memory);
            memset(scratch.vary[g], 0, bytes);
        }
        return scratch;
    }

    // The nine light-surface globals of point `s` into slot i of `out`, at time `time`: the one body sampleEmitters() and intersectEmitters() share
    void evaluateEmitterPoint(const EmitterScratch &scratch, const CAreaSample &s, float **out, int i, float time) {
        float **vary = scratch.vary;
        float ***locals = scratch.locals;
        // Evaluate the leaf at the drawn (u, v) at the receiver's time, as a ray hit would (the surface's own sample and interpolate)
        float *saved[VARIABLE_CONSTANTWIDTH + 1];
        for (unsigned int var = 0; var <= VARIABLE_CONSTANTWIDTH; var++)
            saved[var] = vary[var];
        vary[VARIABLE_P] = out[VARIABLE_P] + 3 * i;
        vary[VARIABLE_N] = out[VARIABLE_N] + 3 * i;
        vary[VARIABLE_NG] = out[VARIABLE_NG] + 3 * i;
        vary[VARIABLE_DPDU] = out[VARIABLE_DPDU] + 3 * i;
        vary[VARIABLE_DPDV] = out[VARIABLE_DPDV] + 3 * i;
        vary[VARIABLE_U] = out[VARIABLE_U] + i;
        vary[VARIABLE_V] = out[VARIABLE_V] + i;
        vary[VARIABLE_S] = out[VARIABLE_S] + i;
        vary[VARIABLE_T] = out[VARIABLE_T] + i;
        float t0 = time;
        vary[VARIABLE_TIME] = &t0;
        *vary[VARIABLE_U] = s.u;
        *vary[VARIABLE_V] = s.v;
        out[VARIABLE_N][3 * i] = out[VARIABLE_N][3 * i + 1] = out[VARIABLE_N][3 * i + 2] = 0.0f;

        unsigned int up = PARAMETER_P | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_N | PARAMETER_S | PARAMETER_T;
        s.leaf->sample(0, 1, vary, locals, up);
        s.leaf->interpolate(1, vary, locals);

        // What the shading engine's complete() adds to a ray hit: s and t default to u and v (or the attribute's own s, t coordinates),
        // Orientation flips Ng, and N is Ng unless the primitive carries normals
        const CAttributes *attributes = s.leaf->attributes;
        const float u = *vary[VARIABLE_U], v = *vary[VARIABLE_V];
        if (up & PARAMETER_S) {
            if (attributes->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
                const float *c = attributes->s;
                *vary[VARIABLE_S] = (float)((c[0] * (1.0 - u) + c[1] * u) * (1.0 - v) + (c[2] * (1.0 - u) + c[3] * u) * v);
            }
            else
                *vary[VARIABLE_S] = u;
        }
        if (up & PARAMETER_T) {
            if (attributes->flags & ATTRIBUTES_FLAGS_CUSTOM_ST) {
                const float *c = attributes->t;
                *vary[VARIABLE_T] = (float)((c[0] * (1.0 - u) + c[1] * u) * (1.0 - v) + (c[2] * (1.0 - u) + c[3] * u) * v);
            }
            else
                *vary[VARIABLE_T] = v;
        }
        if (attributes->flags & ATTRIBUTES_FLAGS_INSIDE)
            mulvf(vary[VARIABLE_NG], -1);
        if (up & PARAMETER_N) {
            movvv(vary[VARIABLE_N], vary[VARIABLE_NG]);
            if (isZerovf(vary[VARIABLE_N]))
                initv(vary[VARIABLE_N], 0.0f, 1.0f, 0.0f);
        }

        for (unsigned int var = 0; var <= VARIABLE_CONSTANTWIDTH; var++)
            vary[var] = saved[var];
    }

    void zeroEmitterSlot(float **out, int i) {
        for (int c = 0; c < 3; c++) {
            out[VARIABLE_P][3 * i + c] = 0.0f;
            out[VARIABLE_N][3 * i + c] = 0.0f;
            out[VARIABLE_NG][3 * i + c] = 0.0f;
            out[VARIABLE_DPDU][3 * i + c] = 0.0f;
            out[VARIABLE_DPDV][3 * i + c] = 0.0f;
        }
        out[VARIABLE_U][i] = out[VARIABLE_V][i] = out[VARIABLE_S][i] = out[VARIABLE_T][i] = 0.0f;
    }

} // namespace


void CHider::sampleEmitters(CShadingContext &, const CShaderGroupRefTarget *light, int m, const float *u1, const float *u2, const float *time, float **out, float *pdfA) {
    const CEmitterSet *set = emitterRegistry().find(light);

    memBegin(context.threadMemory);
    const EmitterScratch scratch = makeEmitterScratch(context.threadMemory);
    for (int i = 0; i < m; i++) {
        CAreaSample s;
        if (set != nullptr)
            set->sample(u1[i], u2[i], s);
        if (set == nullptr || s.leaf == nullptr || !(s.pdfA > 0.0f)) {
            pdfA[i] = 0.0f;
            zeroEmitterSlot(out, i);
            continue;
        }
        evaluateEmitterPoint(scratch, s, out, i, time[i]);
        pdfA[i] = s.pdfA;
    }
    memEnd(context.threadMemory);
}

int CHider::intersectEmitters(CShadingContext &, const CShaderGroupRefTarget *light, int n, const float *origin, const float *dir, const float *time, OrLightPoint *points, float *t) {
    const CEmitterSet *set = emitterRegistry().find(light);
    if (set == nullptr || n <= 0)
        return 0;
    set->resolve(*this);

    // the same evaluation sampleEmitters() does, into one set of local slots per ray, then copied into the point record
    int hits = 0; // outside the memory scope: memBegin opens a block
    memBegin(context.threadMemory);
    const EmitterScratch scratch = makeEmitterScratch(context.threadMemory);
    float P[3], N[3], Ng[3], dPdu[3], dPdv[3], u, v, s, tc;
    float *slot[VARIABLE_CONSTANTWIDTH + 1] = {nullptr};
    slot[VARIABLE_P] = P;
    slot[VARIABLE_N] = N;
    slot[VARIABLE_NG] = Ng;
    slot[VARIABLE_DPDU] = dPdu;
    slot[VARIABLE_DPDV] = dPdv;
    slot[VARIABLE_U] = &u;
    slot[VARIABLE_V] = &v;
    slot[VARIABLE_S] = &s;
    slot[VARIABLE_T] = &tc;
    for (int i = 0; i < n; i++) {
        CAreaHit hit;
        if (!set->intersect(origin + 3 * i, dir + 3 * i, time[i], hit))
            continue;
        CAreaSample sample;
        sample.leaf = hit.leaf;
        sample.u = hit.u;
        sample.v = hit.v;
        sample.pdfA = set->totalArea() > 0.0 ? static_cast<float>(1.0 / set->totalArea()) : 0.0f;
        evaluateEmitterPoint(scratch, sample, slot, 0, time[i]);
        OrLightPoint &p = points[i];
        memset(&p, 0, sizeof(p));
        for (int c = 0; c < 3; c++) {
            p.P[c] = P[c];
            p.N[c] = N[c];
            p.Ng[c] = Ng[c];
            p.dPdu[c] = dPdu[c];
            p.dPdv[c] = dPdv[c];
        }
        p.u = u;
        p.v = v;
        p.s = s;
        p.t = tc;
        t[i] = hit.t;
        ++hits;
    }
    memEnd(context.threadMemory);
    return hits;
}
