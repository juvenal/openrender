/**
 * Project: openRender
 *
 * File: transportServices.h
 *
 * Description:
 *   What the `direct` integrator reads and calls (spec 042, contracts/integrator-abi-2.1.md, data-model.md sections 2 and 5): the visibility-sample
 *   batch a hider hands to render (OrRenderWork) and the services table (OrTransportServices) the core binds to the calling thread's shading context.
 *   Transport domain; strict C17 and C++20; it includes the interface header of its own domain and Shading's two C headers, closureAbi.h (the tree
 *   and the BSDF table) and lightAbi.h (the light records), and nothing else. Internal until spec 051, like integratorAbi.h, whose version history
 *   it belongs to (2.1.0).
 *
 *   Every function takes `call` first (OrTransportHost::call, the thread's context) and is batched; every array a function writes belongs to the caller.
 *   The caller builds the reference batch (OrLightRefBatch of lightAbi.h) from its own work and passes it to each call. eligibleLights fills the caller's
 *   OrTransportLightList; a light is named by its index in that list, and the list is valid until the next eligibleLights call on the same `call` or the
 *   close of the scope (the call keeps what a classic light's single run left, which the caller's arrays cannot hold: the list's `token` says which
 *   list that is). sampleLight and evalLight fill the caller's OrTransportDirectAnswer, whose arrays hold `capacity` entries (one entry per point in
 *   this version), and visibility reads the answer the caller holds. Camera space throughout; the measures and statuses are lightAbi.h's.
 *
 *   OrRenderWork: n visibility samples of ONE shaded object (one attribute scope), 1 to maxGridSize. All arrays are n entries (3 floats per entry
 *   where a vector or a colour), except trees[i], which may be NULL: no material, which renders black with no emission.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORT_TRANSPORTSERVICES_H
#define TRANSPORT_TRANSPORTSERVICES_H

#include "libshader/closures/closureAbi.h"
#include "libshader/lights/lightAbi.h"
#include "orplugin.h"
#include "transport/film.h"
#include "transport/integratorAbi.h"

/* The C mirror of sampling::SampleKey (common/sampling.h): the same fields in the same order */
typedef struct OrSampleKey {
        uint64_t full, path;
        int32_t pixelSampleIndex;
        uint8_t kind;
} OrSampleKey;

/* OrRenderWork::scope: where the batch is shaded from */
enum {
    OR_WORK_IN_STATE = 0,  /* the consumer path: the calling state is the batch's own, render opens no scope */
    OR_WORK_OPEN_SCOPE = 1 /* the hider path (deferred and cell): render opens the 0-D sample-point scope through the services */
};

/* OrRenderWork::origin: why the batch exists (Shading's BatchOrigin of spec 058) */
enum {
    OR_WORK_ORIGIN_CAMERA_VISIBILITY = 1,
    OR_WORK_ORIGIN_TRACED_RAY = 2
};

/* OrRenderWork::rayType (Shading's RayType) */
enum {
    OR_WORK_RAY_CAMERA = 1,
    OR_WORK_RAY_SECONDARY = 2
};

typedef struct OrRenderWork {
        uint32_t structSize;      /* sizeof(OrRenderWork) of the version that made it */
        int32_t n;                /* the samples: 1 to maxGridSize */
        const float *P;           /* 3 per sample, camera space */
        const float *Ng;          /* 3 per sample, unit length */
        const float *I;           /* 3 per sample, unit length: the incident direction, wo = -I */
        const float *time;        /* 1 per sample: the shutter fraction in [0, 1] (the z-buffer: 0) */
        const OrSampleKey *keys;  /* 1 per sample */
        const OrClosureNode *const *trees; /* 1 per sample, after the corner rule; NULL: no material */
        const float *Os;          /* 3 per sample: the opacity the hider composites with */
        const void *object;       /* the shaded object, opaque (Shading's ObjectHandle) */
        uint32_t origin;          /* OR_WORK_ORIGIN_* */
        int32_t pathDepth;
        uint32_t rayType;         /* OR_WORK_RAY_* */
        uint32_t scope;           /* OR_WORK_IN_STATE or OR_WORK_OPEN_SCOPE */
        const OrTransportFilm *film;
} OrRenderWork;

/* One eligible light of the batch, in illuminance order; its index in the list is the `light` of sampleLight and evalLight */
typedef struct OrTransportLight {
        uint8_t lightClass;    /* OrLightClass at the batch's first point */
        uint64_t key;          /* the light's key, for the draws */
        const char *kindName;  /* static */
        uint8_t hasEvalDirect; /* the kind has the light ABI 1.1.0 evalDirect slot (a BSDF strategy exists for it) */
} OrTransportLight;

/* The caller's list of the eligible lights of a batch: `lights` holds `capacity` entries, `numLights` is how many there are (it may exceed `capacity`:
   call again with room) */
typedef struct OrTransportLightList {
        int32_t capacity;         /* in: the entries of `lights` */
        int32_t numLights;        /* out */
        uint64_t token;           /* out: names the list the call retains; sampleLight and evalLight refuse a list that is not the call's latest */
        OrTransportLight *lights; /* caller-owned */
} OrTransportLightList;

/* The answer of sampleLight and evalLight, SoA, every array caller-owned with `capacity` entries (at least the batch's n: one entry per point in this
   version, count[p] is 1). visibility reads the same arrays back, so the caller keeps them, the annotation arrays included, until it has asked. */
typedef struct OrTransportDirectAnswer {
        int32_t capacity;                         /* in: the entries every array below holds */
        int32_t numPoints, numEntries;            /* out */
        int32_t *first, *count;                   /* per point */
        uint8_t *status, *lightClass, *measure;   /* per entry; status is an OrLightStatus, measure an OrLightMeasure */
        uint32_t *flags;                          /* OR_LIGHT_FLAG_* */
        float *wi;                                /* 3 per entry: toward the light, unit length */
        float *contribution, *opacity;            /* 3 per entry */
        float *distance, *pdf, *pdfSelect;        /* per entry; pdf is in `measure`, pdfSelect the selection probability, never folded into pdf */
        OrLightPoint *point;                      /* per entry */
        float *nonDiffuse, *nonSpecular;          /* per entry: the light's __nondiffuse and __nonspecular */
        int32_t *ordinal;                         /* per entry: what visibility keys its probe with (written by the service, read back by it) */
        uint64_t *lightKey;                       /* per entry: the light's key, as ordinal */
        const void **excludeLight;                /* per entry: the identity the entry's probe must not be blocked by, as ordinal (opaque) */
} OrTransportDirectAnswer;

/* A lobe of a flattened tree (closureTree.h's ClosureLobe in C) */
typedef struct OrTransportLobe {
        int32_t id;
        float weight[3];
        const void *params;
} OrTransportLobe;

typedef struct OrTransportServices {
        uint32_t structSize; /* sizeof(OrTransportServices) of the version that made it */

        /* The 0-D sample-point scope of the work (nesting allowed). open returns OR_STATUS_OK, or an error and no scope; close ends the innermost. */
        OrStatus (*openSamplePoints)(void *call, const OrRenderWork *work);
        void (*closeSamplePoints)(void *call);

        /* The eligible lights of `ref`, in illuminance order, with their classes; `category` is illuminance's (0: every light). Fills the caller's list. */
        OrStatus (*eligibleLights)(void *call, const OrLightRefBatch *ref, int category, OrTransportLightList *list);

        /* Every point's entry of light `light` (an index into `list`): u is 2 per point. OR_STATUS_UNSUPPORTED for a light that cannot be sampled. */
        OrStatus (*sampleLight)(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *u, OrTransportDirectAnswer *out);

        /* The light's entry along wi (3 per point): light ABI 1.1.0 evalDirect. OR_STATUS_UNSUPPORTED for a kind without it. */
        OrStatus (*evalLight)(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *wi, OrTransportDirectAnswer *out);

        /* One result per entry of `answer`, which the caller filled with sampleLight or evalLight: binary transmittance, whether it meets `quality`, the quality it is */
        OrStatus (*visibility)(void *call, const OrLightRefBatch *ref, const OrTransportDirectAnswer *answer, int quality /* OrVisibilityQuality */, OrVisibilityResult *out);

        /* The BSDF table (closure ABI 1.0.0, unchanged) and the tree accessors of closureTree.h */
        const OrBsdfTable *bsdf;
        float (*treePresence)(const OrClosureNode *tree);
        void (*treeEmission)(const OrClosureNode *tree, float out[3]);
        float (*treeHoldout)(const OrClosureNode *tree);
        /* The lobes of the tree in depth first order; returns their number, writes at most `capacity` */
        int (*treeFlatten)(const OrClosureNode *tree, OrTransportLobe *out, int capacity);

        /* `dims` (1 to 4) numbers from spec 039's sub-stream of (key, site, occurrence) at `index`: the call supplies the rest of the sub-stream's address (no shader key,
           the depth of the call's ray level, one sample per call), so a caller that takes n samples at a site numbers them from key->pixelSampleIndex * n and
           passes a copy of the key that says so (a pixel's draws then form one stratified set across its camera samples, as samplesPerCall = n does) */
        void (*draw)(void *call, const OrSampleKey *key, uint16_t site, uint32_t occurrence, uint32_t index, int dims, float *out);

        /* One diagnostic per frame per `key` (the first call of the frame reports it, `code` is a CODE_* of common/diagnostics.h); never RiLastError */
        void (*notice)(void *call, const char *key, int code, const char *message);
} OrTransportServices;

#endif
