/**
 * Project: openRender
 *
 * File: transportServicesImpl.cpp
 *
 * Description:
 *   See transportServicesImpl.h. Every function is a thin forward over Shading (the sample-point scope, the light service, the closure tree accessors, the BSDF
 *   table) and Infra (spec 039's sub-streams); the answers' storage is the call's.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "transportServicesImpl.h"

#include <cmath>
#include <cstring>
#include <optional>
#include <string>

#include "common/diagnostics.h"
#include "state/attributes.h"
#include "common/sampling.h"
#include "libshader/closures/closureFrame.h"
#include "libshader/closures/closureTree.h"
#include "libshader/lights/lightRegistry.h"

namespace {

    using namespace openrender::shading;

    STransportCall &self(void *call) { return *static_cast<STransportCall *>(call); }

    OrStatus openSamplePoints(void *call, const OrRenderWork *work) {
        STransportCall &c = self(call);
        if (c.context == nullptr || work == nullptr || work->n < 1 || work->P == nullptr || work->Ng == nullptr || work->keys == nullptr || work->time == nullptr)
            return OR_STATUS_BAD_ARGUMENT;
        std::vector<openrender::sampling::SampleKey> keys((size_t)work->n);
        for (int i = 0; i < work->n; ++i) {
            keys[(size_t)i].full = work->keys[i].full;
            keys[(size_t)i].path = work->keys[i].path;
            keys[(size_t)i].pixelSampleIndex = work->keys[i].pixelSampleIndex;
            keys[(size_t)i].kind = work->keys[i].kind;
        }
        SamplePointBatch batch = {};
        batch.n = work->n;
        batch.P = work->P;
        batch.N = work->Ng; // a tree carries its own normals; the scope's N is the geometric one
        batch.Ng = work->Ng;
        batch.I = work->I;
        batch.time = work->time;
        batch.keys = keys.data();
        batch.batchKey = openrender::sampling::detail::mix(work->keys[0].full, 0xD1EC7B17ull, (uint64_t)work->n);
        batch.object = c.surface;
        batch.handle = c.handle.ptr != nullptr ? c.handle : ObjectHandle{work->object};
        batch.attributes = c.attributes != nullptr ? c.attributes : (c.context->currentShadingState != nullptr ? c.context->currentShadingState->currentAttributes : nullptr);
        noteVolumeShaders(*c.context, batch.attributes);
        std::unique_ptr<CShadingContext::SamplePointScope> scope(new CShadingContext::SamplePointScope(*c.context, batch));
        if (!scope->entered())
            return OR_STATUS_ERROR;
        c.scopes.push_back(std::move(scope));
        return OR_STATUS_OK;
    }

    void closeSamplePoints(void *call) {
        STransportCall &c = self(call);
        if (!c.scopes.empty())
            c.scopes.pop_back(); // the innermost: scopes end in reverse order of their opening
    }

    // The list the call retains is the one the caller's token names; a list of another call, or an older one, is refused
    bool validList(const STransportCall &c, const OrTransportLightList *list, int light) {
        return list != nullptr && list->token != 0 && list->token == c.eligibleToken && light >= 0 && light < (int)c.eligible.lights.size();
    }

    OrStatus eligibleLights(void *call, const OrLightRefBatch *ref, int category, OrTransportLightList *list) {
        STransportCall &c = self(call);
        CLightService *service = c.context != nullptr ? c.context->lightService() : nullptr;
        if (service == nullptr || ref == nullptr || list == nullptr || (list->capacity > 0 && list->lights == nullptr))
            return OR_STATUS_BAD_ARGUMENT;
        c.eligible = service->eligibleLights(*ref, category);
        c.eligibleToken = c.eligibleToken + 1;
        list->token = c.eligibleToken;
        const int total = (int)c.eligible.lights.size();
        list->numLights = total;
        for (int i = 0; i < total && i < list->capacity; ++i) {
            const EligibleLight &l = c.eligible.lights[(size_t)i];
            OrTransportLight &out = list->lights[i];
            out.lightClass = l.lightClass;
            out.key = l.key;
            out.kindName = l.handle.kind != nullptr ? l.handle.kind->name : "";
            out.hasEvalDirect = lightKindHasEvalDirect(l.handle.kind) ? 1 : 0;
        }
        return OR_STATUS_OK;
    }

    bool answerArraysAreUsable(const OrTransportDirectAnswer *a) {
        return a != nullptr && a->first != nullptr && a->count != nullptr && a->status != nullptr && a->lightClass != nullptr && a->measure != nullptr && a->flags != nullptr &&
               a->wi != nullptr && a->contribution != nullptr && a->opacity != nullptr && a->distance != nullptr && a->pdf != nullptr && a->pdfSelect != nullptr && a->point != nullptr &&
               a->nonDiffuse != nullptr && a->nonSpecular != nullptr && a->ordinal != nullptr && a->lightKey != nullptr && a->excludeLight != nullptr;
    }

    // The service's answer copied into the caller's arrays (one entry per point in this version: the entry count is checked against the caller's capacity)
    OrStatus publishAnswer(const OrDirectAnswer &a, OrTransportDirectAnswer *out) {
        const int entries = (int)a.status.size();
        if (entries > out->capacity || a.numPoints > out->capacity)
            return OR_STATUS_BAD_ARGUMENT;
        out->numPoints = a.numPoints;
        out->numEntries = entries;
        for (int p = 0; p < a.numPoints; ++p) {
            out->first[p] = a.first[(size_t)p];
            out->count[p] = a.count[(size_t)p];
        }
        for (int e = 0; e < entries; ++e) {
            const size_t k = (size_t)e;
            out->status[e] = a.status[k];
            out->lightClass[e] = a.lightClass[k];
            out->measure[e] = a.measure[k];
            out->flags[e] = a.flags[k];
            for (int c = 0; c < 3; ++c) {
                out->wi[3 * e + c] = a.wi[3 * k + (size_t)c];
                out->contribution[3 * e + c] = a.contribution[3 * k + (size_t)c];
                out->opacity[3 * e + c] = a.opacity[3 * k + (size_t)c];
            }
            out->distance[e] = a.distance[k];
            out->pdf[e] = a.pdf[k];
            out->pdfSelect[e] = a.pdfSelect[k];
            out->point[e] = a.point[k];
            out->nonDiffuse[e] = a.nonDiffuse[k];
            out->nonSpecular[e] = a.nonSpecular[k];
            out->ordinal[e] = k < a.ordinal.size() ? a.ordinal[k] : 0;
            out->lightKey[e] = k < a.lightKey.size() ? a.lightKey[k] : 0;
            out->excludeLight[e] = k < a.excludeLight.size() ? static_cast<const void *>(a.excludeLight[k]) : nullptr;
        }
        return OR_STATUS_OK;
    }

    OrStatus sampleLight(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *u, OrTransportDirectAnswer *out) {
        STransportCall &c = self(call);
        CLightService *service = c.context != nullptr ? c.context->lightService() : nullptr;
        if (service == nullptr || ref == nullptr || u == nullptr || !answerArraysAreUsable(out) || !validList(c, list, light))
            return OR_STATUS_BAD_ARGUMENT;
        return publishAnswer(service->sampleLight(*ref, c.eligible, c.eligible.lights[(size_t)light].handle, u), out);
    }

    OrStatus evalLight(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *wi, OrTransportDirectAnswer *out) {
        STransportCall &c = self(call);
        CLightService *service = c.context != nullptr ? c.context->lightService() : nullptr;
        if (service == nullptr || ref == nullptr || wi == nullptr || !answerArraysAreUsable(out) || !validList(c, list, light))
            return OR_STATUS_BAD_ARGUMENT;
        if (!lightKindHasEvalDirect(c.eligible.lights[(size_t)light].handle.kind))
            return OR_STATUS_UNSUPPORTED;
        return publishAnswer(service->evalLight(*ref, c.eligible, c.eligible.lights[(size_t)light].handle, wi), out);
    }

    // The caller's answer arrays rebuilt as the light service's own answer: what visibility reads (the entries' status, class, flags, wi, point, key, ordinal and exclusion)
    OrStatus visibility(void *call, const OrLightRefBatch *ref, const OrTransportDirectAnswer *answer, int quality, OrVisibilityResult *out) {
        STransportCall &c = self(call);
        CLightService *service = c.context != nullptr ? c.context->lightService() : nullptr;
        if (service == nullptr || ref == nullptr || out == nullptr || !answerArraysAreUsable(answer) || answer->numPoints < 0 || answer->numEntries < 0 ||
            answer->numPoints > answer->capacity || answer->numEntries > answer->capacity)
            return OR_STATUS_BAD_ARGUMENT;
        OrDirectAnswer a;
        a.numPoints = answer->numPoints;
        a.first.assign(answer->first, answer->first + answer->numPoints);
        a.count.assign(answer->count, answer->count + answer->numPoints);
        const size_t entries = (size_t)answer->numEntries;
        a.status.assign(answer->status, answer->status + entries);
        a.lightClass.assign(answer->lightClass, answer->lightClass + entries);
        a.measure.assign(answer->measure, answer->measure + entries);
        a.flags.assign(answer->flags, answer->flags + entries);
        a.wi.assign(answer->wi, answer->wi + 3 * entries);
        a.contribution.assign(answer->contribution, answer->contribution + 3 * entries);
        a.opacity.assign(answer->opacity, answer->opacity + 3 * entries);
        a.distance.assign(answer->distance, answer->distance + entries);
        a.pdf.assign(answer->pdf, answer->pdf + entries);
        a.pdfSelect.assign(answer->pdfSelect, answer->pdfSelect + entries);
        a.point.assign(answer->point, answer->point + entries);
        a.nonDiffuse.assign(answer->nonDiffuse, answer->nonDiffuse + entries);
        a.nonSpecular.assign(answer->nonSpecular, answer->nonSpecular + entries);
        a.ordinal.assign(answer->ordinal, answer->ordinal + entries);
        a.lightKey.assign(answer->lightKey, answer->lightKey + entries);
        a.excludeLight.resize(entries);
        for (size_t e = 0; e < entries; ++e)
            a.excludeLight[e] = static_cast<const CShaderGroupRefTarget *>(answer->excludeLight[e]);
        service->visibility(*ref, a, static_cast<OrVisibilityQuality>(quality), out);
        return OR_STATUS_OK;
    }

    float treePresence(const OrClosureNode *tree) { return closureTreePresence(tree); }
    void treeEmission(const OrClosureNode *tree, float out[3]) { closureTreeEmission(tree).toArray3(out); }
    float treeHoldout(const OrClosureNode *tree) { return closureTreeHoldout(tree); }

    // The lobes go to the caller's array; the list itself is allocated on the thread arena of the call's state (released with its batch)
    int treeFlatten(const OrClosureNode *tree, OrTransportLobe *out, int capacity) {
        CMemPage *scratch = nullptr;
        memoryInit(scratch);
        const ClosureLobeList list = closureFlatten(tree, scratch);
        for (int i = 0; i < list.count && i < capacity; ++i) {
            out[i].id = list.lobes[i].id;
            list.lobes[i].weight.toArray3(out[i].weight);
            out[i].params = list.lobes[i].params;
        }
        const int count = list.count;
        memoryTini(scratch);
        return count;
    }

    // The sub-stream of (key, site, occurrence): no shader key, the call's ray level for the depth, one sample per call (the caller numbers its samples through the key's
    // pixelSampleIndex, see transportServices.h)
    void draw(void *call, const OrSampleKey *key, uint16_t site, uint32_t occurrence, uint32_t index, int dims, float *out) {
        STransportCall &c = self(call);
        using namespace openrender::sampling;
        SampleKey k;
        k.full = key->full;
        k.path = key->path;
        k.pixelSampleIndex = key->pixelSampleIndex;
        k.kind = key->kind;
        const Backend backend = c.context->samplingConfig().backend;
        const uint16_t depth = (uint16_t)std::max(c.context->rayDepth(), 0);
        const SubstreamKey sub = substream(k, 0, site, occurrence, depth, 1);
        index = indexAt(sub, index); // GitHub #362: the draw is get(sub, dim, indexBase + i), the pixel sample's slot of the sub-stream (the one add of indexBase)
        if (dims <= 1)
            out[0] = get1D(backend, sub, 0, index);
        else if (dims == 2) {
            const Sample2D a = get2D(backend, sub, 0, index);
            out[0] = a.u, out[1] = a.v;
        }
        else if (dims == 3) {
            const Sample3D a = get3D(backend, sub, 0, index);
            out[0] = a.u, out[1] = a.v, out[2] = a.w;
        }
        else {
            const Sample4D a = get4D(backend, sub, 0, index);
            out[0] = a.u, out[1] = a.v, out[2] = a.w, out[3] = a.x;
        }
    }

    // One diagnostic per frame per key: the warning path of IR-026 (a warning reaches the handler as RIE_WARNING and never sets RiLastError)
    void notice(void *call, const char *key, int code, const char *message) {
        STransportCall &c = self(call);
        const ClosureFrame *frame = c.context != nullptr ? c.context->closureFrame() : nullptr;
        if (frame == nullptr || frame->firstInFrame(std::string("direct|") + (key != nullptr ? key : "")))
            warning(static_cast<EErrorCode>(code), "%s\n", message != nullptr ? message : "");
    }

    const OrTransportServices kServices = {
        sizeof(OrTransportServices),
        openSamplePoints,
        closeSamplePoints,
        eligibleLights,
        sampleLight,
        evalLight,
        visibility,
        nullptr, // bsdf: filled by transportServices() (orBsdfTable() is a function)
        treePresence,
        treeEmission,
        treeHoldout,
        treeFlatten,
        draw,
        notice,
    };

} // namespace

const OrTransportServices *transportServices() {
    static const OrTransportServices services = [] {
        OrTransportServices s = kServices;
        s.bsdf = orBsdfTable();
        return s;
    }();
    return &services;
}

namespace {

    SRenderFailureReport &theReport() {
        static SRenderFailureReport report;
        return report;
    }

    class CFrameTransportCalls final : public ITransportCalls {
        public:
            OrStatus render(CShadingContext &context, const OrIntegratorTable *table, OrIntegratorInstance *instance, const CSurface *surface, openrender::shading::ObjectHandle handle,
                            const CAttributes *attributes, const OrRenderWork &work) override {
                STransportCall call(context);
                call.surface = surface;
                call.handle = handle;
                call.attributes = attributes;
                const OrTransportHost host = {sizeof(OrTransportHost), transportServices(), &call};
                return integratorRender(table, instance, &host, &work, theReport());
            }
    };

} // namespace

ITransportCalls *frameTransportCalls() {
    static CFrameTransportCalls calls;
    return &calls;
}

void resetFrameTransportCalls() { theReport().reported.store(false, std::memory_order_release); }

SRenderFailureReport &frameRenderFailureReport() { return theReport(); }

void noteVolumeShaders(CShadingContext &context, const CAttributes *attributes) {
    if (attributes == nullptr || !(attributes->interior() || attributes->exterior()))
        return;
    const openrender::shading::ClosureFrame *frame = context.closureFrame();
    if (frame == nullptr || frame->firstInFrame("direct|volume"))
        warning(CODE_INCAPABLE, "Integrator \"direct\": volume shaders do not apply to a Bxdf object's own transport\n");
}
