/**
 * Project: openRender
 *
 * File: lightKindSupport.h
 *
 * Description:
 *   What the built-in light kinds share (spec 041), internal to src/libshader/lights: the parameter check of create() (the parameters of
 *   contracts/light-abi.md "The built-in kinds and their parameters"; an unknown parameter, a wrong type or a wrong count is refused with one
 *   diagnostic, never ignored) and the entry points of a kind that answers nothing yet. A stub answers OR_LIGHT_STATUS_UNSUPPORTED for every query
 *   (never a zero that reads as "no light"); the rsl2 slot answers OR_LIGHT_STATUS_NOT_WIRED. The analytic kinds replace their stubs in
 *   tasks.md Phase 4, classic and boundarea in Phases 8 and 9.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTKINDSUPPORT_H
#define LIGHTKINDSUPPORT_H

#include <cfloat>
#include <cmath>
#include <cstring>

#include "common/diagnostics.h"
#include "lightAbi.h"

// The one definition of an instance: a base the kinds derive from (the analytic kinds add their parameters), deleted through its virtual destructor. A kind that
// answers nothing yet (the stubs) makes the base itself.
struct OrLightInstance {
        explicit OrLightInstance(const char *kindName) : kind(kindName) {}
        virtual ~OrLightInstance() = default;
        const char *kind; // the kind's name, for diagnostics
};

namespace openrender::shading::lightkind {

    struct SParamSpec {
            const char *name;
            int type;                           // OR_LIGHT_PARAM_*
            int count;                          // the number of values the type carries
            double lo = -DBL_MAX, hi = DBL_MAX; // the range of each value (a NaN or an infinity is always out of range)
    };

    inline const SParamSpec kIntensity = {"intensity", OR_LIGHT_PARAM_FLOAT, 1};
    inline const SParamSpec kLightColor = {"lightcolor", OR_LIGHT_PARAM_COLOR, 3};
    inline const SParamSpec kFrom = {"from", OR_LIGHT_PARAM_POINT, 3};
    inline const SParamSpec kTo = {"to", OR_LIGHT_PARAM_POINT, 3};

    // true when every parameter is one of `allowed` with its type and count; else one diagnostic naming the kind and the parameter, false
    template <int N>
    bool checkParams(const char *kind, int numParams, const OrLightParam *params, const SParamSpec (&allowed)[N]) {
        for (int i = 0; i < numParams; ++i) {
            const OrLightParam &p = params[i];
            const SParamSpec *spec = nullptr;
            for (const SParamSpec &a : allowed)
                if (p.name != nullptr && std::strcmp(a.name, p.name) == 0)
                    spec = &a;
            if (spec == nullptr) {
                error(CODE_BADTOKEN, "Light kind \"%s\" has no parameter \"%s\"; the light is not created\n", kind, p.name != nullptr ? p.name : "(null)");
                return false;
            }
            if (p.type != spec->type || p.count != spec->count || p.values == nullptr) {
                error(CODE_RANGE, "Light kind \"%s\": parameter \"%s\" has the wrong type or count (expected %d value(s) of type %d); the light is not created\n", kind,
                      spec->name, spec->count, spec->type);
                return false;
            }
            if (spec->type == OR_LIGHT_PARAM_STRING || spec->type == OR_LIGHT_PARAM_HANDLE)
                continue;
            const float *v = static_cast<const float *>(p.values);
            for (int k = 0; k < spec->count; ++k)
                if (!std::isfinite(v[k]) || (double)v[k] < spec->lo || (double)v[k] > spec->hi) {
                    error(CODE_RANGE, "Light kind \"%s\": parameter \"%s\" has a value out of range (%g); the light is not created\n", kind, spec->name, (double)v[k]);
                    return false;
                }
        }
        return true;
    }

    inline OrLightInstance *makeInstance(const char *kind) { return new OrLightInstance(kind); }
    inline void destroyInstance(OrLightInstance *instance) { delete instance; }

    // The values of the parameter `name` of a validated list, or nullptr when it was not given (the caller keeps its default)
    inline const float *paramValues(int numParams, const OrLightParam *params, const char *name) {
        for (int i = 0; i < numParams; ++i)
            if (params[i].name != nullptr && std::strcmp(params[i].name, name) == 0)
                return static_cast<const float *>(params[i].values);
        return nullptr;
    }

    // The entry points of a kind that answers nothing: Status is OR_LIGHT_STATUS_UNSUPPORTED, or OR_LIGHT_STATUS_NOT_WIRED for the rsl2 slot.
    template <int Status, int Class>
    struct SStubQueries {
            static void prepare(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}
            static void classify(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *lightClass) {
                for (int i = 0; i < ref->n; ++i)
                    lightClass[i] = (uint8_t)Class;
            }
            // one entry per point, in point order: the answer for point i is entry i
            static void sampleDirect(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const float *, OrDirectSamples *out) {
                for (int i = 0; i < ref->n && i < out->capacity; ++i) {
                    out->first[i] = i;
                    out->count[i] = 1;
                    out->status[i] = (uint8_t)Status;
                    out->lightClass[i] = (uint8_t)Class;
                    out->measure[i] = OR_LIGHT_MEASURE_NONE;
                    out->flags[i] = 0;
                    out->pdf[i] = 0.0f;
                    out->distance[i] = 0.0f;
                    out->ordinal[i] = 0;
                    out->category[i] = 0;
                    out->nonDiffuse[i] = 0.0f;
                    out->nonSpecular[i] = 0.0f;
                    for (int k = 0; k < 3; ++k)
                        out->wi[3 * i + k] = out->contribution[3 * i + k] = out->opacity[3 * i + k] = 0.0f;
                    std::memset(&out->point[i], 0, sizeof(OrLightPoint));
                }
            }
            static void pdfDirect(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const OrLightPoint *, const float *, float *pdf, uint8_t *measure) {
                for (int i = 0; i < ref->n; ++i) {
                    pdf[i] = 0.0f;
                    measure[i] = OR_LIGHT_MEASURE_NONE;
                }
            }
            static void sampleEmission(OrLightInstance *, OrLightHost *, int n, const float *, const float *, const uint64_t *, OrEmissionSamples *out) {
                for (int i = 0; i < n; ++i) {
                    out->status[i] = (uint8_t)Status;
                    out->positionMeasure[i] = out->directionMeasure[i] = OR_LIGHT_MEASURE_NONE;
                    out->flags[i] = 0;
                    out->pdfPosition[i] = out->pdfDirection[i] = 0.0f;
                    for (int k = 0; k < 3; ++k)
                        out->origin[3 * i + k] = out->direction[3 * i + k] = out->Le[3 * i + k] = 0.0f;
                    std::memset(&out->point[i], 0, sizeof(OrLightPoint));
                }
            }
            static void pdfEmission(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *, const float *, float *pdfPosition, float *pdfDirection, uint8_t *status) {
                for (int i = 0; i < n; ++i) {
                    pdfPosition[i] = pdfDirection[i] = 0.0f;
                    status[i] = (uint8_t)Status;
                }
            }
            static void evalEmission(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *, const float *, const float *, const uint64_t *, float *Le, uint8_t *status) {
                for (int i = 0; i < n; ++i) {
                    for (int k = 0; k < 3; ++k)
                        Le[3 * i + k] = 0.0f;
                    status[i] = (uint8_t)Status;
                }
            }
    };

    using Unsupported = SStubQueries<OR_LIGHT_STATUS_UNSUPPORTED, OR_LIGHT_NOT_WIRED_CLASS>;
    using NotWired = SStubQueries<OR_LIGHT_STATUS_NOT_WIRED, OR_LIGHT_NOT_WIRED_CLASS>;

} // namespace openrender::shading::lightkind

// A table whose queries are the stubs of SStubQueries: no aliases, the kind's own create, the shared destroy
#define OR_LIGHT_STUB_TABLE(var, kindName, createFn, Queries) \
    const OrLightKindTable var = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, kindName, nullptr, 0, createFn, openrender::shading::lightkind::destroyInstance, Queries::prepare, Queries::classify, Queries::sampleDirect, Queries::pdfDirect, Queries::sampleEmission, Queries::pdfEmission, Queries::evalEmission, nullptr}

#endif
