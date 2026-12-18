/**
 * Project: openRender
 *
 * File: lightAbi.h
 *
 * Description:
 *   The light-kind table (spec 041, contracts/light-abi.md): a light kind is a named, versioned set of batched entry points that answer direct
 *   queries (a light sample seen from reference points, and the density it was drawn with) and emission queries (a light-subpath start, and the
 *   emission and its densities at a point and direction the caller names). Strict C17 and C++20: it includes only <stdint.h> and orplugin.h. It is
 *   NOT installed (not in OPENRENDER_PUBLIC_HEADERS): it stays internal until spec 051 loads kinds from outside the core, like bxdfAbi.h. The
 *   built-in kinds register through it (point, spot, distant, rect, sphere, mesh, environment, classic, boundarea and the rsl2 slot).
 *
 *   Measures: every density carries its measure (OrLightMeasure). A DELTA sample has pdf 0, exactly, and is never divided by. SOLID_ANGLE is
 *   sr^-1 at the reference point; AREA is (camera-space unit)^-2 on the emitter; the selection probability is its own field in the service's answer
 *   and is never folded into pdf. A bound classic area light carries OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION: the shader's emitter cosine and
 *   1/r^2 are inside its contribution, and the consumer applies no second geometry term. Colours cross this boundary as float arrays of numChannels
 *   (at most OR_LIGHT_MAX_CHANNELS), never as a type of the renderer.
 *
 *   Ownership follows orplugin.h: the table and its strings are static; create allocates and destroy frees (destroy takes NULL). The entry points
 *   sampleDirect, pdfDirect, sampleEmission, pdfEmission and evalEmission are pure functions of their arguments and of the instance's parameters
 *   (the classic and boundarea kinds run shader code: contracts/light-abi.md "Rules"). A kind that cannot answer a query writes
 *   OR_LIGHT_STATUS_UNSUPPORTED, never a zero sample that reads as "no light".
 *
 *   Version history (the single source of the numbers; DEVNOTES_DETAILS/LIGHT_SERVICE.md quotes it and LightService_DocPaths compares them):
 *
 *   | Version | Change |
 *   |---|---|
 *   | 1.0.0 | Spec 041. The table (name, aliases, create, destroy, prepare, classify, sampleDirect, pdfDirect, sampleEmission, pdfEmission, evalEmission),
 *   |       | the batch records, the measures and the statuses. Built-ins register through it (D8). It starts at 1.0.0 (maintainer, 2026-12-10). 1.x is
 *   |       | unstable until spec 055: a breaking change steps MINOR and says so here. Moves independently of kRendererServicesVersion, the closure ABI
 *   |       | and the RSL language version (D22). |
 *   | 1.1.0 | Spec 042. Additive: the optional slot `evalDirect` after `evalEmission`, read when `structSize` covers it: a light's entry along given directions from a reference batch (`NO_SAMPLE` when a direction misses the light), with the density in the measure `sampleDirect` gives. `rect`, `sphere`, `mesh`, `environment` and `boundarea` implement it; `point`, `spot`, `distant`, `classic` leave it null (delta). The `structSize` floor stays at `evalEmission`. |
 *
 *   Spec 051 (run-time loading) adds an exported orLightAbiVersion query symbol and loads the same table; no MAJOR step is needed for it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTABI_H
#define LIGHTABI_H

#include <stdint.h>

#include "orplugin.h"

#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION(1, 1, 0)

/* The colour channel count a boundary array can carry (D18: Spectrum has kSpectrumChannels = 3) */
#define OR_LIGHT_MAX_CHANNELS 4

OR_DECLARE_HANDLE(OrLightInstance); /* owned by the kind */
OR_DECLARE_HANDLE(OrLightHost);     /* owned by the host; a built-in casts it to the calling thread's shading context */

typedef enum OrLightStatus {
    OR_LIGHT_STATUS_OK = 0,
    OR_LIGHT_STATUS_NO_SAMPLE = 1,   /* a valid query with no sample here (behind a one-sided emitter, outside a cone): zero contribution */
    OR_LIGHT_STATUS_UNSUPPORTED = 2, /* the kind cannot answer this query: never a zero that reads as "no light" */
    OR_LIGHT_STATUS_UNAVAILABLE = 3, /* the query needs a state the host has not got (no shading call, no frame) */
    OR_LIGHT_STATUS_NOT_WIRED = 4    /* the slot exists and nothing is behind it (the RSL 2.0 kind before spec 047) */
} OrLightStatus;

typedef enum OrLightClass {
    OR_LIGHT_DELTA_POSITION = 0,  /* point, spot, a classic illuminate entry */
    OR_LIGHT_DELTA_DIRECTION = 1, /* distant, a classic solar(axis, 0) entry: distance is +infinity */
    OR_LIGHT_AREA = 2,            /* rect, sphere, mesh, boundarea */
    OR_LIGHT_INFINITE = 3,        /* environment */
    OR_LIGHT_AMBIENT = 4,         /* a classic light without illuminate or solar: named, never selected */
    OR_LIGHT_CONE = 5,            /* a classic solar() or solar(axis, angle > 0) entry: named, never selected */
    OR_LIGHT_NOT_WIRED_CLASS = 6  /* the rsl2 slot, or a kind whose prepare failed */
} OrLightClass;

typedef enum OrLightMeasure {
    OR_LIGHT_MEASURE_NONE = 0,        /* no sample here: no density */
    OR_LIGHT_MEASURE_DELTA = 1,       /* no density: pdf is 0 and is never divided by */
    OR_LIGHT_MEASURE_SOLID_ANGLE = 2, /* sr^-1 at the reference point */
    OR_LIGHT_MEASURE_AREA = 3         /* (camera-space unit)^-2 on the emitter */
} OrLightMeasure;

enum {
    OR_LIGHT_FLAG_DELTA = 1u,
    OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION = 2u, /* the shader's emitter cosine and 1/r^2 are inside the contribution (a bound classic light) */
    OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY = 4u     /* the light's own shader computes its shadow: the service does not test again */
};

typedef enum OrVisibilityQuality {
    OR_VISIBILITY_EXACT = 0,
    OR_VISIBILITY_APPROXIMATE = 1
} OrVisibilityQuality;

/* transmittance: 0 or 1 per channel (binary occlusion); valid: the answer meets the quality requested; quality: the quality it is */
typedef struct OrVisibilityResult {
        float transmittance[OR_LIGHT_MAX_CHANNELS];
        uint8_t valid;
        uint8_t quality; /* OrVisibilityQuality */
} OrVisibilityResult;

typedef struct OrLightAlias {
        const char *name;
        int deprecated; /* the shape of the hider and integrator registries' aliases */
} OrLightAlias;

/* The type of a parameter of a kind's create() */
enum {
    OR_LIGHT_PARAM_FLOAT = 1, /* count 1 */
    OR_LIGHT_PARAM_COLOR,     /* count 3 floats */
    OR_LIGHT_PARAM_POINT,     /* count 3 floats, camera space */
    OR_LIGHT_PARAM_VECTOR,    /* count 3 floats, camera space */
    OR_LIGHT_PARAM_STRING,    /* count 1 const char * */
    OR_LIGHT_PARAM_HANDLE     /* count 1 const void *: an object of the host (a shader instance, an emitter set) */
};

typedef struct OrLightParam {
        const char *name;
        int type;           /* OR_LIGHT_PARAM_* */
        int count;          /* the number of values */
        const void *values; /* count floats, const char * or handles, by type */
} OrLightParam;

/* The nine light-surface globals of a point on a light (spec 057): what an emission sample returns, what a hit can fill, and what an emission
   evaluation takes. The C++ kinds fill P and N and leave the rest zero. Camera space. */
typedef struct OrLightPoint {
        float P[3], N[3], Ng[3], dPdu[3], dPdv[3];
        float u, v, s, t;
} OrLightPoint;

/* n reference points, SoA: 3 floats per point for P, Ns, Ng and wo (Ng and wo may be NULL) */
typedef struct OrLightRefBatch {
        int n;
        const float *P, *Ns, *Ng, *wo;
        const float *cosAngle; /* 1 per point: the illuminance cone's cosine; NULL means 0 (the hemisphere about Ns) */
        const float *time;     /* 1 per point: the shutter fraction */
} OrLightRefBatch;

/* What prepare() receives once per frame: the world bound in camera space, the sampling frame and seed, the channel count */
typedef struct OrLightFrameView {
        float worldMin[3], worldMax[3];
        uint32_t frame, seed;
        int numChannels;
} OrLightFrameView;

/* The SoA output of a direct query: the host allocates `capacity` entries; a kind writes count[i] entries at first[i] for point i. */
typedef struct OrDirectSamples {
        /* per entry */
        uint8_t *status, *lightClass, *measure;
        uint32_t *flags;
        float *wi, *contribution, *opacity, *distance, *pdf;
        OrLightPoint *point;
        int *ordinal;
        int *category;
        float *nonDiffuse, *nonSpecular;
        /* per point */
        int *first, *count;
        int capacity;
} OrDirectSamples;

typedef struct OrEmissionSamples {
        uint8_t *status, *positionMeasure, *directionMeasure;
        uint32_t *flags;
        float *origin, *direction, *Le, *pdfPosition, *pdfDirection;
        OrLightPoint *point;
} OrEmissionSamples;

typedef struct OrLightKindTable {
        OrTableHeader header; /* structSize = sizeof(OrLightKindTable), abiVersion = OR_LIGHT_ABI_VERSION */
        const char *name;
        const OrLightAlias *aliases;
        int numAliases;
        /* Returns NULL, after one diagnostic, for an unknown parameter, a wrong type or count, or a value out of range */
        OrLightInstance *(*create)(int numParams, const OrLightParam *params);
        void (*destroy)(OrLightInstance *);
        void (*prepare)(OrLightInstance *, OrLightHost *, const OrLightFrameView *);
        void (*classify)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, uint8_t *lightClass /* n */);
        void (*sampleDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *u /* 2 per point */, OrDirectSamples *out);
        void (*pdfDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *points, const float *wi, float *pdf, uint8_t *measure);
        void (*sampleEmission)(OrLightInstance *, OrLightHost *, int n, const float *u /* 4 per sample */, const float *time, const uint64_t *keys /* 1 per sample */, OrEmissionSamples *out);
        void (*pdfEmission)(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *points, const float *dir, float *pdfPosition, float *pdfDirection, uint8_t *status);
        void (*evalEmission)(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le, uint8_t *status);
        /* since 1.1.0 (optional, read only when structSize covers it, NULL for a delta light): the entry along wi (3 per point) from the reference batch; NO_SAMPLE when wi misses the light */
        void (*evalDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const float *wi, OrDirectSamples *out);
} OrLightKindTable;

#endif
