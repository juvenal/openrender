/**
 * Project: openRender
 *
 * File: RSLShade.h
 *
 * Description:
 *   The C API of the openRender shading runtime library (libRSLShade, spec 052): load a compiled shader from a path or from memory,
 *   bind instances of it, and run surface, displacement and light shaders over a batch of points with the engine's own interpreter or
 *   JIT, in a program that is not a renderer. Strict C17, C linkage. No function writes to stdout or stderr, reads an environment
 *   variable or ends the process; every failure is a status and records. The contract text is
 *   specs/052-shading-runtime-library/contracts/c-api.md.
 *
 *   One process, one at a time: in a program that also renders with openRender, destroy every session before RiBegin.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef OPENRENDER_RSLSHADE_H
#define OPENRENDER_RSLSHADE_H

#include <stddef.h>
#include <stdint.h>

#include "orplugin.h" /* OrStatus, OR_ABI_VERSION, OR_VISIBLE, OR_DECLARE_HANDLE, OR_EXTERN_C_* */

/*
 * Version history of the openRender shading runtime C API (the single source; the developer guide quotes it, and Shade_DocPaths compares
 * them):
 *
 *   1.0.0  first version (spec 052): sessions, loading .rslo/.slo from a path or memory, instances, scenes of light instances, grid and
 *          point-set evaluation of surface, displacement and light shaders, the host table (attributes, options, renderer information,
 *          coordinate systems, texture files and images).
 *
 * Unstable within 1.x until the openRender 026-055 milestone closes, as the compiler API is: until then a MINOR step may break source or
 * binary compatibility, and its row says so. A bug fix steps PATCH; a comment-only change steps nothing. The API version is independent of the
 * library's SOVERSION, of the RSL language level and of the .rslo and .slo format versions.
 *
 * The rules that hold for the whole interface:
 *
 *   Structs.   Every struct the caller fills or the library fills starts with `uint32_t structSize`, and a struct only grows within a MAJOR,
 *              by appended members. A caller sets structSize to the size of the struct it compiled against; the library reads a caller's
 *              struct and writes a library-filled one only up to min(structSize, its own size) bytes, never a byte past what the caller said
 *              it owns, and never rewrites the caller's structSize. A member past the caller's structSize is absent (a host function) or has
 *              its documented default. A structSize of 0 is refused with OR_STATUS_BAD_ARGUMENT; so is one too small to hold what the call
 *              needs (a session description needs structSize and apiVersion: 8 bytes). A struct that is only an element of an array the
 *              caller lays out (OrRslsField, OrRslsOutput) has no structSize and is fixed within a MAJOR.
 *   Enums.     Plain C enumerations, 4 bytes wide; an open enumeration may return a value newer than the header knows. A field that holds
 *              bits is a uint32_t, not an enumeration.
 *   Ownership. Whoever allocates frees: every handle has a release or destroy function, and a buffer the library hands out is valid as
 *              documented at its declaration. The caller's pointers are never kept past the call, except the host `user` pointer, which
 *              must stay valid for the life of the session. Every string the caller passes is copied.
 *   Threads.   A session and a loaded shader may be used from several threads at once; the library serialises what it must. An instance
 *              takes one evaluation at a time: a second, concurrent evaluation of the same instance is refused with
 *              OR_STATUS_BAD_ARGUMENT. A scene may be read by concurrent evaluations; changing or releasing a scene that is in use is the
 *              caller's error, and so is releasing any handle that is in use. A result belongs to one thread at a time. Host callbacks run
 *              on the thread that called the library, possibly on several threads at once.
 *   Failure.   No function throws or ends the process. A call returns an OrStatus; every call with an `OrRslsResult **result` parameter
 *              stores, when the pointer is non-null, a result that holds the call's records, which the caller releases (also when the call
 *              failed). The session's callback sees every record as it happens. The status of a call is its return value.
 */
#define OR_RSLS_API_VERSION_MAJOR 1
#define OR_RSLS_API_VERSION_MINOR 0
#define OR_RSLS_API_VERSION_PATCH 0
#define OR_RSLS_API_VERSION OR_ABI_VERSION(OR_RSLS_API_VERSION_MAJOR, OR_RSLS_API_VERSION_MINOR, OR_RSLS_API_VERSION_PATCH)

#define OR_RSLS_API OR_VISIBLE

OR_EXTERN_C_BEGIN

OR_RSLS_API uint32_t orRslsApiVersion(void);

/* ---- capabilities ---- */
typedef enum OrRslsFormat { OR_RSLS_FORMAT_AUTO = 0,
                            OR_RSLS_FORMAT_RSLO = 1,
                            OR_RSLS_FORMAT_SLO = 2 } OrRslsFormat;
typedef enum OrRslsShaderType { OR_RSLS_TYPE_SURFACE = 1,
                                OR_RSLS_TYPE_DISPLACEMENT = 2,
                                OR_RSLS_TYPE_LIGHT = 4 } OrRslsShaderType;
typedef enum OrRslsShape { OR_RSLS_SHAPE_GRID = 1,
                           OR_RSLS_SHAPE_POINTS = 2 } OrRslsShape;

/* open enumeration: a reserved feature asked for is OR_STATUS_UNSUPPORTED, naming it */
typedef enum OrRslsFeature {
    OR_RSLS_FEATURE_NETWORKS = 1u << 0,   /* Pattern nodes, reference parameters: reserved */
    OR_RSLS_FEATURE_CLOSURES = 1u << 1,   /* closure trees, Bxdf: reserved */
    OR_RSLS_FEATURE_RAYS = 1u << 2,       /* a host ray service: reserved */
    OR_RSLS_FEATURE_VOLUME = 1u << 3,     /* volume, imager, transformation shaders: reserved */
    OR_RSLS_FEATURE_AREALIGHTS = 1u << 4, /* AreaLightSource emitters: reserved */
    OR_RSLS_FEATURE_ENV_MEMORY = 1u << 5  /* environment and shadow maps from memory: reserved */
} OrRslsFeature;

typedef struct OrRslsCapabilities {
        uint32_t structSize;
        uint32_t apiVersion;
        uint32_t formats;            /* OR_RSLS_FORMAT_RSLO (always) | OR_RSLS_FORMAT_SLO (a build with the JIT only) */
        uint32_t shaderTypes;        /* OR_RSLS_TYPE_SURFACE | _DISPLACEMENT | _LIGHT */
        uint32_t batchShapes;        /* OR_RSLS_SHAPE_GRID | OR_RSLS_SHAPE_POINTS */
        uint32_t features;           /* bits of OrRslsFeature that are offered: 1.0 offers none of the reserved ones */
        int32_t hasJit;              /* 1 when .slo can be loaded */
        uint32_t maxGridSizeLimit;   /* 100000 */
        uint32_t defaultMaxGridSize; /* 256 */
} OrRslsCapabilities;
/* Fills min(out->structSize, sizeof) bytes; the caller's structSize is left as it was. OR_STATUS_BAD_ARGUMENT for NULL or structSize 0. */
OR_RSLS_API OrStatus orRslsCapabilities(OrRslsCapabilities *out);

/* ---- diagnostics ---- */
typedef enum OrRslsSeverity { OR_RSLS_ERROR = 0,
                              OR_RSLS_WARNING = 1,
                              OR_RSLS_INFO = 2 } OrRslsSeverity;
typedef enum OrRslsCategory {
    OR_RSLS_CAT_LOAD,
    OR_RSLS_CAT_BIND,
    OR_RSLS_CAT_PARAMETER,
    OR_RSLS_CAT_EVALUATE,
    OR_RSLS_CAT_SERVICE,
    OR_RSLS_CAT_TEXTURE,
    OR_RSLS_CAT_VERSION,
    OR_RSLS_CAT_USAGE,
    OR_RSLS_CAT_INTERNAL,
    OR_RSLS_CAT_ENGINE
} OrRslsCategory;

typedef struct OrRslsDiagnostic {
        uint32_t structSize;
        OrRslsSeverity severity;
        OrRslsCategory category;
        int32_t engineCode;  /* the engine's error code for category ENGINE, else 0 */
        const char *object;  /* logical name of the shader or instance concerned, or "" */
        const char *message; /* category ENGINE: the engine's text unchanged, a trailing newline included; otherwise the library's own */
} OrRslsDiagnostic;          /* strings valid for the duration of the callback, or as long as the result that stores the record */
typedef void (*OrRslsDiagnosticFn)(void *user, const OrRslsDiagnostic *diagnostic);

OR_DECLARE_HANDLE(OrRslsResult); /* per call: the stored records (capped) and the count of those dropped; the status is the call's return value */
OR_RSLS_API size_t orRslsResultDiagnosticCount(const OrRslsResult *r);
/* fills min(out->structSize, sizeof) bytes; OR_STATUS_BAD_ARGUMENT for a null argument, structSize 0 or an index past the count */
OR_RSLS_API OrStatus orRslsResultDiagnostic(const OrRslsResult *r, size_t index, OrRslsDiagnostic *out);
OR_RSLS_API size_t orRslsResultDroppedCount(const OrRslsResult *r);
OR_RSLS_API void orRslsResultRelease(OrRslsResult *r); /* NULL is a no-op; a result may outlive its session */

/* ---- the host service table ---- */
typedef enum OrRslsQueryStatus { OR_RSLS_FOUND,
                                 OR_RSLS_NOT_FOUND,
                                 OR_RSLS_TYPE_MISMATCH,
                                 OR_RSLS_UNAVAILABLE } OrRslsQueryStatus;
typedef enum OrRslsValueType { OR_RSLS_VALUE_FLOAT,
                               OR_RSLS_VALUE_TRIPLE,
                               OR_RSLS_VALUE_MATRIX,
                               OR_RSLS_VALUE_STRING } OrRslsValueType;
typedef enum OrRslsScope { OR_RSLS_SCOPE_ATTRIBUTE,
                           OR_RSLS_SCOPE_OPTION,
                           OR_RSLS_SCOPE_RENDERERINFO } OrRslsScope;

typedef struct OrRslsValue { /* filled by the host */
        uint32_t structSize;
        OrRslsQueryStatus status;
        OrRslsValueType type; /* the type of the stored value */
        uint32_t count;       /* floats, or strings */
        const float *floats;  /* valid until the evaluation call that asked returns */
        const char *const *strings;
} OrRslsValue;

typedef struct OrRslsMatrixAnswer { /* filled by the host */
        uint32_t structSize;
        OrRslsQueryStatus status;
        float from[16], to[16];  /* column-major; `from` takes points of the named system into camera space; `to` is its inverse */
        int32_t hasShutterClose; /* 1: from1 and to1 are the shutter-close key (a moving system) */
        float from1[16], to1[16];
} OrRslsMatrixAnswer;

typedef enum OrRslsSampleType { OR_RSLS_SAMPLE_U8,
                                OR_RSLS_SAMPLE_U16,
                                OR_RSLS_SAMPLE_F32 } OrRslsSampleType;
typedef struct OrRslsImageInfo {
        uint32_t structSize;
        uint32_t width, height, channels; /* channels 1..4 */
        OrRslsSampleType sampleType;
} OrRslsImageInfo;

/*
 * Every member is optional: a missing one answers UNAVAILABLE and the shader builtin degrades as the engine does with no services. A
 * table is copied at session creation; its members past the structSize the caller gave are absent. An answer is valid until the evaluation
 * call that asked returns. Callbacks run on the caller's thread, possibly on several threads at once, and while the library holds
 * internal locks: a callback must not wait for anything a thread inside the library holds, and must not call the library (a call from a
 * callback is refused with OR_STATUS_ERROR and a record, and the outer call goes on). The reserved ray members must be NULL: a non-NULL one
 * is refused at session creation, OR_STATUS_BAD_ARGUMENT with a record of category OR_RSLS_CAT_USAGE naming "reservedRays".
 */
typedef struct OrRslsHostServices {
        uint32_t structSize;
        void *user;
        void (*getAttribute)(void *user, OrRslsScope scope, const char *name, OrRslsValueType expected, OrRslsValue *out);
        void (*getMatrix)(void *user, const char *name, OrRslsMatrixAnswer *out);             /* named systems the library does not answer */
        int32_t (*resolveTexture)(void *user, const char *name, char *path, size_t capacity); /* 1: path written */
        int32_t (*describeImage)(void *user, const char *name, OrRslsImageInfo *out);         /* 1: the host holds this image */
        int32_t (*readImage)(void *user, const char *name, void *dest, size_t rowStride);     /* level 0, top row first */
        void *reservedRays[4];                                                                /* must be NULL in 1.0 */
} OrRslsHostServices;

/* ---- the session ---- */
OR_DECLARE_HANDLE(OrRslsSession);

typedef struct OrRslsPreviewSettings {
        uint32_t structSize;
        float shutterOpen, shutterClose;  /* 0, 1 */
        int32_t perspective;              /* 1 */
        float imagePlane, dxdPixel;       /* 1, 1/256 */
        float clipNear, clipFar;          /* the engine's C_EPSILON and C_INFINITY */
        float worldBmin[3], worldBmax[3]; /* (-1,-1,-1), (1,1,1) */
} OrRslsPreviewSettings;

typedef struct OrRslsSessionDesc {
        uint32_t structSize;                  /* at least 8: structSize and apiVersion */
        uint32_t apiVersion;                  /* OR_RSLS_API_VERSION */
        const OrRslsHostServices *host;       /* copied; NULL = no host answers */
        const OrRslsPreviewSettings *preview; /* copied; NULL = the defaults above */
        const char *const *shadeopDirs;       /* the only shadeop search: the library reads no environment */
        size_t numShadeopDirs;
        uint32_t maxGridSize;              /* 0 = 256; 128..100000, otherwise refused */
        uint32_t maxConcurrentEvaluations; /* 0 = 8; 1..256, otherwise refused */
        uint64_t textureMemory;            /* bytes; 0 = the renderer's default; clamped to INT_MAX (the texture budget is an int) */
        uint64_t seed;                     /* the default sampling seed */
        OrRslsDiagnosticFn diagnostic;     /* sees every record of every call of the session, as it happens */
        void *diagnosticUser;
        uint32_t maxStoredDiagnostics; /* per result; 0 = 1000 */
} OrRslsSessionDesc;

/*
 * OR_STATUS_VERSION when the API MAJOR differs (a record names both versions), OR_STATUS_OK with one warning record when the caller's MINOR
 * is newer than the library's, OR_STATUS_BAD_ARGUMENT for a null or malformed argument or a limit out of range. `*out` is NULL on failure.
 * The records of a create go to `desc->diagnostic` and, when `result` is non-null, to `*result`.
 */
OR_RSLS_API OrStatus orRslsSessionCreate(const OrRslsSessionDesc *desc, OrRslsSession **out, OrRslsResult **result);

/*
 * NULL is a no-op. The session's shaders, instances and scenes then fail every call but their release function, and its memory is freed
 * when the last of them is released.
 *
 * In a program that also renders with openRender (RiBegin/RiEnd): destroy EVERY session, and release every shader, instance and scene of
 * it, before RiBegin, on every thread and in every build of openRender. No session may exist between RiBegin and RiEnd; create a new one
 * after RiEnd. The library cannot detect a breach, and the behaviour is then undefined. Sessions do not limit each other: any number may
 * exist and run at once while no renderer session is active.
 */
OR_RSLS_API void orRslsSessionDestroy(OrRslsSession *s);

/* ---- loading ---- */
OR_DECLARE_HANDLE(OrRslsShader);
OR_RSLS_API OrStatus orRslsShaderLoadFile(OrRslsSession *s, const char *path, OrRslsFormat format, OrRslsShader **out, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsShaderLoadMemory(OrRslsSession *s, const char *logicalName, const void *bytes, size_t length, OrRslsFormat format, OrRslsShader **out, OrRslsResult **result);
OR_RSLS_API void orRslsShaderRelease(OrRslsShader *sh);
OR_RSLS_API const char *orRslsShaderName(const OrRslsShader *sh);
OR_RSLS_API OrRslsShaderType orRslsShaderType(const OrRslsShader *sh);
OR_RSLS_API OrRslsFormat orRslsShaderFormat(const OrRslsShader *sh);
OR_RSLS_API uint64_t orRslsShaderContentHash(const OrRslsShader *sh);

/* ---- parameters ---- */
typedef enum OrRslsVarType {
    OR_RSLS_VAR_FLOAT,
    OR_RSLS_VAR_COLOR,
    OR_RSLS_VAR_POINT,
    OR_RSLS_VAR_VECTOR,
    OR_RSLS_VAR_NORMAL,
    OR_RSLS_VAR_MATRIX,
    OR_RSLS_VAR_STRING
} OrRslsVarType;
typedef struct OrRslsParameter {
        uint32_t structSize;
        const char *name;
        OrRslsVarType type;
        int32_t varying;    /* 1 varying, 0 uniform */
        uint32_t arraySize; /* 0 scalar */
        int32_t output;
        const char *space;  /* "" when none */
        uint32_t numFloats; /* default values: channels x max(arraySize, 1) floats, colour channels = 3 today */
        const float *defaultFloats;
        uint32_t numStrings;
        const char *const *defaultStrings;
} OrRslsParameter; /* strings valid as long as the shader */
OR_RSLS_API size_t orRslsShaderParameterCount(const OrRslsShader *sh);
OR_RSLS_API OrStatus orRslsShaderParameter(const OrRslsShader *sh, size_t index, OrRslsParameter *out);

/* ---- instances ---- */
typedef enum OrRslsRole { OR_RSLS_ROLE_SURFACE = 1,
                          OR_RSLS_ROLE_DISPLACEMENT = 2,
                          OR_RSLS_ROLE_LIGHT = 4 } OrRslsRole;
OR_DECLARE_HANDLE(OrRslsInstance);
typedef struct OrRslsBindOptions {
        uint32_t structSize;
        uint64_t instanceKey; /* 0 = mix(session seed, content hash, role, ordinal): the ordinal is the n-th instance created from this loaded shader */
        uint32_t features;    /* must be 0 in 1.0; a reserved feature is OR_STATUS_UNSUPPORTED */
        float from[16];       /* the instance's "shader" space (shader to camera) at bind time; all zero = identity */
        const float *from1;   /* the shutter-close key, or NULL (static) */
} OrRslsBindOptions;
OR_RSLS_API OrStatus orRslsInstanceCreate(OrRslsShader *sh, OrRslsRole role, const OrRslsBindOptions *options, OrRslsInstance **out, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsInstanceSetFloats(OrRslsInstance *in, const char *name, OrRslsVarType type, uint32_t channels, uint32_t arrayLength, const float *values, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsInstanceSetStrings(OrRslsInstance *in, const char *name, uint32_t arrayLength, const char *const *values, OrRslsResult **result);
/* A re-bind: the instance is bound again with the new transform, keeps its instance key and has its parameter values applied again in the
 * order they were set. Refused with OR_STATUS_BAD_ARGUMENT while the instance is in use. */
OR_RSLS_API OrStatus orRslsInstanceSetTransform(OrRslsInstance *in, const float from[16], const float *from1, OrRslsResult **result);
OR_RSLS_API void orRslsInstanceRelease(OrRslsInstance *in);

/* ---- scenes of lights ---- */
OR_DECLARE_HANDLE(OrRslsScene);
/* The scene calls take no result: their failures reach the session's callback, and their status is the return value. */
OR_RSLS_API OrStatus orRslsSceneCreate(OrRslsSession *s, OrRslsScene **out);
OR_RSLS_API OrStatus orRslsSceneAddLight(OrRslsScene *sc, OrRslsInstance *light); /* role LIGHT, same session */
OR_RSLS_API void orRslsSceneClear(OrRslsScene *sc);
OR_RSLS_API void orRslsSceneRelease(OrRslsScene *sc);

/* ---- evaluation ---- */
/*
 * One per-point field: `data` is NULL when the field is absent. `stride` counts elements of the field's own type from one point's value to
 * the next: floats for the float fields (a packed array of vectors has stride 3, a scalar array stride 1) and uint64_t for sampleKey. 0 is
 * one value for every point; any other value must be at least the field's width (3 or 1; 1 for sampleKey), more for padded vectors. The
 * library checks the descriptors before it reads an array: a stride shorter than the width, a stride with no data and a required field
 * with no data are OR_STATUS_BAD_ARGUMENT, with a record that names the member, and nothing of the caller's arrays is read or written.
 */
typedef struct OrRslsField {
        const void *data;
        uint32_t stride;
} OrRslsField; /* an element of an array the caller lays out: no structSize, fixed within a MAJOR */
/*
 * A batch of points, in camera space. numPoints is 1 to the session's maxGridSize, refused beyond it (never chunked); a grid has
 * gridU * gridV == numPoints (checked in 64 bits), a point set ignores gridU and gridV. P is required; every other field is optional.
 *
 * What a batch leaves out is the engine's own, as for a primitive of the renderer: s = u and t = v, Cs and Os are the attributes' colour
 * and opacity ((1, 1, 1)), N is derived from Ng, I = P (a perspective camera) and, on a grid, du and dv follow from the footprint; a batch
 * that gives I, du or dv has them shown as given. Ng omitted with N given is the N; both omitted is a zero Ng and an N of (0, 1, 0). u and v
 * omitted are the point's position in the grid (0 for a point set); time, dPdu, dPdv and dPdtime omitted are zero. sampleKey omitted is
 * mix(seed, batchId, index). objectToCamera and worldToCamera, all zero, are the identity.
 */
typedef struct OrRslsBatch {
        uint32_t structSize;
        OrRslsShape shape;
        uint32_t numPoints, gridU, gridV;
        OrRslsField P, N, Ng, I, u, v, du, dv, s, t, dPdu, dPdv, time, dPdtime, Cs, Os; /* float; P required */
        OrRslsField sampleKey;                                                          /* uint64_t; optional */
        uint64_t seed, batchId;
        float objectToCamera[16];     /* the "object" space; identity when all zero */
        const float *objectToCamera1; /* shutter-close key or NULL */
        float worldToCamera[16];      /* the "world" space; identity when all zero */
} OrRslsBatch;
typedef struct OrRslsOutput {
        const char *name;
        float *dest;
        uint32_t floatsPerPoint;
} OrRslsOutput; /* an output parameter; an element of an array the caller lays out: no structSize, fixed within a MAJOR */
typedef struct OrRslsOutputs {
        uint32_t structSize;
        float *Ci, *Oi;     /* surface: 3 floats per point */
        float *P, *N;       /* displacement */
        float *L, *Cl, *Ol; /* light (L points from the light toward the point, as the light shader leaves it) */
        const OrRslsOutput *extra;
        size_t numExtra;
} OrRslsOutputs;
typedef struct OrRslsEvaluation {
        uint32_t structSize;
        OrRslsInstance *surface;      /* or NULL */
        OrRslsInstance *displacement; /* or NULL; runs first when both are given */
        OrRslsInstance *light;        /* evaluate one light alone; exclusive with surface and displacement */
        const OrRslsScene *scene;     /* lights for the surface; NULL = none */
} OrRslsEvaluation;
OR_RSLS_API OrStatus orRslsEvaluate(OrRslsSession *s, const OrRslsEvaluation *what, const OrRslsBatch *batch, OrRslsOutputs *outputs, OrRslsResult **result);

OR_EXTERN_C_END

#endif
