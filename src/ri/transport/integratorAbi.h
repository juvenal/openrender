/**
 * Project: openRender
 *
 * File: integratorAbi.h
 *
 * Description:
 *   The integrator interface (spec 030, FR-010 to FR-016, contracts/integrator-interface.md). Transport domain; strict C17
 *   and C++20, includes only orplugin.h and capability.h. An integrator is a transport strategy a frame is rendered
 *   with; `classic` is the built-in one that leaves the Surface shader to integrate itself. The table here is what a
 *   built-in or a static registrar registers (OR_REGISTER_INTEGRATOR, integratorAbi.hpp); dlopened integrator modules
 *   come with spec 051. Not installed (not in OPENRENDER_PUBLIC_HEADERS).
 *
 *   Lifecycle (host side, per frame; all three on the thread that runs RiWorldBegin/RiWorldEnd, never concurrently):
 *     create -> configure -> ... displays and hiders are built ... -> prepare -> (render) -> finish -> destroy.
 *   configure sets acceptedParameters[i] = 1 for every parameter it defines and accepts, 0 otherwise; the host reports
 *   every 0. A status other than OR_STATUS_OK from configure refuses the frame (the instance is destroyed; prepare and
 *   finish are never called). A status other than OR_STATUS_OK from prepare aborts the frame (the instance is destroyed
 *   without finish). finish is called once for every frame whose prepare returned OK.
 *
 *   render (2.1.0): called by a hider, on a render thread and concurrently with the other threads' calls, with the host bound to the calling
 *   thread's shading context and one OrRenderWork of n visibility samples of one shaded object, n from 1 to maxGridSize. It writes every sample of the
 *   work through work->film exactly once and returns OR_STATUS_OK; any other status makes the caller write black with opacity Os for the batch and report
 *   one CODE_BUG per frame. A table with no render (NULL, or a 2.0.0 table whose structSize ends at finish) is never given work. The structSize floor of
 *   the table stays at finish. OrRenderWork, OrTransportFilm and OrTransportServices are in film.h and transportServices.h, which this header does not
 *   include: it names them only as incomplete types, so it stays free of the closure and light interfaces.
 *
 *   Ownership follows orplugin.h: tables, names and capability arrays are static; the settings, host and frame views
 *   are host memory, valid for the call.
 *
 *   Version history (this table also versions the capability vocabulary of capability.h):
 *
 *   | Version | Change |
 *   |---|---|
 *   | 1 | None: no integrator existed; the Surface shader integrated itself. |
 *   | 2.0.0 | Spec 030 (starting version confirmed by the maintainer, 2026-11-07): the table (name, aliases, required and optional capabilities, create/destroy, configure/prepare/finish), the settings, host and frame structs, the capability vocabulary rasterization, display-output, display-channels, deep-shadow-output and illumination-hook at 1.0.0, and the reserved names. Until spec 055 MAJOR stays 2 and 2.x is unstable: a breaking change steps MINOR and says so here. Spec 042 is expected to append `render` and the host services as a MINOR step. |
 *   | 2.1.0 | Spec 042. Additive: the `render` slot after `finish` (read when `structSize` covers it), `OrRenderWork`, `OrTransportFilm`, the members of `OrTransportHost` (the transport services) and of `OrIntegratorFrame` (the frame view and the film layout); the capability names `light-sampling`, `ray-occlusion` and `surface-closures` defined at 1.0.0 (they were reserved). Non-breaking for a 2.0.0 table (its `structSize` ends at `finish`: accepted, never rendered). `classic` takes the 2.1.0 size with `render = NULL`. |
 *   | 2.2.0 | Spec 064. Additive: `OrFilmLayout`, `OrFilmFilter` and `OrFilmDeepOutput` after `writeSamples` in `OrTransportFilm` (read when `structSize` covers them); a 2.1.0 integrator and a 2.1.0 film are unchanged. |
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TRANSPORT_INTEGRATORABI_H
#define TRANSPORT_INTEGRATORABI_H

#include "orplugin.h"
#include "transport/capability.h"

#define OR_INTEGRATOR_ABI_VERSION OR_ABI_VERSION(2, 2, 0)

OR_DECLARE_HANDLE(OrIntegratorInstance);

struct OrTransportServices; /* transportServices.h */
struct OrRenderWork;        /* transportServices.h */

/* 2.0.0: structSize. 2.1.0 appends the transport services and the opaque context they are bound to: the host the core hands one render thread is bound
   to that thread's shading context, and every function of the services takes `call` first. Host memory, valid for the call. */
typedef struct OrTransportHost {
        uint32_t structSize;
        const struct OrTransportServices *services; /* NULL: no services (a host that runs no render) */
        void *call;                                 /* opaque; passed back to every function of the services */
} OrTransportHost;

/* The most display channels fed by Ci that the frame view describes */
#define OR_INTEGRATOR_MAX_CI_CHANNELS 16

/* 2.0.0: structSize. 2.1.0 appends the frame view and the film layout: filled once by the core in beginFrame after the hiders are built and before
   prepare, read-only during the frame. The film layout members are zero until a hider that stages samples fills them (spec 042, Phase 5). */
typedef struct OrIntegratorFrame {
        uint32_t structSize;
        const char *hiderName;                              /* the resolved hider */
        int32_t numCiChannels;                              /* the display channels fed by Ci */
        int32_t ciChannelOffset[OR_INTEGRATOR_MAX_CI_CHANNELS]; /* their offsets in the per-sample extra floats */
        int32_t numExtraSamples;                            /* the per-sample extra floats */
        float shutterOpen, shutterClose;
        float worldMin[3], worldMax[3];                     /* the world bound, camera space */
        uint32_t samplingFrame, samplingSeed;               /* spec 039 */
        uint8_t surfaceFallbackOption;                      /* the option's value: 0 emission, 1 hybrid, 2 error */
} OrIntegratorFrame;

typedef struct OrIntegratorAlias {
        const char *name;
        const char *deprecationWarning; /* NULL: a plain alias; else printed once when the alias is used */
} OrIntegratorAlias;

typedef struct OrIntegratorParameter {
        const char *name;
        int type; /* TYPE_FLOAT, TYPE_INTEGER, TYPE_STRING, TYPE_COLOR, TYPE_POINT, TYPE_VECTOR, TYPE_NORMAL, TYPE_MATRIX */
        int numItems;
        const void *data; /* normalised at statement time: float[numItems] (TYPE_FLOAT), float[numItems*3] (color, point, vector,
                             normal), float[numItems*16] (matrix), int[numItems] (TYPE_INTEGER), const char *[numItems]
                             (TYPE_STRING); host memory, valid during configure */
} OrIntegratorParameter;

typedef struct OrIntegratorSettings {
        uint32_t structSize;
        const char *hiderName;             /* the resolved hider */
        const OrCapability *hiderProvides; /* what that hider provides */
        int numHiderProvides;
        const OrIntegratorParameter *parameters; /* the statement's list, without "handle" */
        int numParameters;
} OrIntegratorSettings;

typedef struct OrIntegratorTable {
        OrTableHeader header;
        const char *name;
        const OrIntegratorAlias *aliases;
        int numAliases;
        const OrCapability *required; /* not "requires": a C++20 keyword, and this header is also compiled as C++20 */
        int numRequired;
        const OrCapability *optional;
        int numOptional;
        OrIntegratorInstance *(*create)(void);
        void (*destroy)(OrIntegratorInstance *);
        /* Lifecycle. Signatures pinned at 2.0.0; later versions add members to the structs they take and append slots to
           this table (structSize-checked), never change these. */
        OrStatus (*configure)(OrIntegratorInstance *, const OrIntegratorSettings *settings, int *acceptedParameters);
        OrStatus (*prepare)(OrIntegratorInstance *, const OrTransportHost *host, const OrIntegratorFrame *frame);
        void (*finish)(OrIntegratorInstance *, const OrTransportHost *host);
        /* 2.1.0: read only when header.structSize covers it, and when it is non-NULL (classic: NULL) */
        OrStatus (*render)(OrIntegratorInstance *, const OrTransportHost *host, const struct OrRenderWork *work);
} OrIntegratorTable;

#endif
