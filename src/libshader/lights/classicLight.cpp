/**
 * Project: openRender
 *
 * File: classicLight.cpp
 *
 * Description:
 *   The classic adapter, the bound classic area light and the RSL 2.0 slot (spec 041, contracts/light-abi.md and classic-adapter.md). The classic kind (Phase 8) wraps a classic
 *   LightSource shader instance: classify and sampleDirect run the light once over the reference batch through CShadingContext::serviceRunClassicLight and answer one sample per
 *   entry per point, in execution order (runClassic, classicLight.h, is the form the light service uses: it can hold any number of entries per point, which the fixed capacity of
 *   OrDirectSamples cannot say in advance). boundarea (Phase 9) still has the stubs that answer OR_LIGHT_STATUS_UNSUPPORTED. The rsl2 slot is real: registered, its create reports
 *   CODE_INCAPABLE naming spec 047 and returns NULL, and the service maps that to OR_LIGHT_STATUS_NOT_WIRED (FR-013); nothing is created in its place, and its query entries
 *   answer OR_LIGHT_STATUS_NOT_WIRED.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "classicLight.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "libshader/shading/shader.h"
#include "libshader/shading/shaderRefs.h"
#include "libshader/shading/shading.h"
#include "lightKindSupport.h"
#include "lightRegistry.h"

namespace openrender::shading {

    namespace {

        using namespace lightkind;

        const SParamSpec kClassicParams[] = {{"shader", OR_LIGHT_PARAM_HANDLE, 1}};
        const SParamSpec kBoundAreaParams[] = {{"shader", OR_LIGHT_PARAM_HANDLE, 1}, {"info", OR_LIGHT_PARAM_HANDLE, 1}};

        // The classic kind's instance: the shader instance it wraps (null for a seam light made with a null handle: every query then answers UNAVAILABLE)
        struct ClassicInstance : OrLightInstance {
                explicit ClassicInstance(CShaderInstance *s) : OrLightInstance("classic"), shader(s) {}
                CShaderInstance *shader;
        };

        OrLightInstance *createClassic(int n, const OrLightParam *p) {
            if (!checkParams("classic", n, p, kClassicParams))
                return nullptr;
            CShaderInstance *shader = nullptr;
            if (n == 1)
                shader = const_cast<CShaderInstance *>(static_cast<const CShaderInstance *>(static_cast<const void *const *>(p[0].values)[0]));
            return new ClassicInstance(shader);
        }
        // The boundarea kind's instance: the bound light's shader instance (its identity is the emitter set's key); null: every query answers UNAVAILABLE
        struct BoundAreaInstance : OrLightInstance {
                explicit BoundAreaInstance(CShaderInstance *s) : OrLightInstance("boundarea"), shader(s) {}
                CShaderInstance *shader;
        };
        OrLightInstance *createBoundArea(int n, const OrLightParam *p) {
            if (!checkParams("boundarea", n, p, kBoundAreaParams))
                return nullptr;
            CShaderInstance *shader = nullptr;
            for (int i = 0; i < n; ++i)
                if (std::strcmp(p[i].name, "shader") == 0)
                    shader = const_cast<CShaderInstance *>(static_cast<const CShaderInstance *>(static_cast<const void *const *>(p[i].values)[0]));
            return new BoundAreaInstance(shader);
        }
        BoundAreaInstance *asBound(OrLightInstance *i) { return (i != nullptr && std::strcmp(i->kind, "boundarea") == 0) ? static_cast<BoundAreaInstance *>(i) : nullptr; }

        // The RSL 2.0 plausible light has no implementation before spec 047: it refuses, and nothing else is created in its place
        OrLightInstance *createRsl2(int, const OrLightParam *) {
            error(CODE_INCAPABLE, "RSL 2.0 plausible lights are not available in this build (spec 047)\n");
            return nullptr;
        }

        ClassicInstance *asClassic(OrLightInstance *i) { return (i != nullptr && std::strcmp(i->kind, "classic") == 0) ? static_cast<ClassicInstance *>(i) : nullptr; }

        // One entry of the run, at point i, in the layout of the contract: samples of a classic light
        ClassicEntry makeEntry(const CShadedLight *e, int i, const OrLightRefBatch &ref, const CShaderInstance *shader) {
            ClassicEntry out;
            out.lightClass = e->distant ? (e->cone ? (uint8_t)OR_LIGHT_CONE : (uint8_t)OR_LIGHT_DELTA_DIRECTION) : (uint8_t)OR_LIGHT_DELTA_POSITION;
            out.category = (shader->categories != nullptr) ? shader->categories[0] : 0;
            if (e->lightTags[i] != 0) { // culled by the light's own cone or back-face test: no sample, zero contribution
                out.status = OR_LIGHT_STATUS_NO_SAMPLE;
                out.measure = OR_LIGHT_MEASURE_NONE;
                return out;
            }
            out.status = OR_LIGHT_STATUS_OK;
            const float *L = e->savedState[0] + 3 * (size_t)i; // the vector from the receiver toward the light, as ILLUMINATION_COPYIN copies it
            const float *Cl = e->savedState[1] + 3 * (size_t)i;
            const float *Ol = e->savedOl + 3 * (size_t)i;
            const float len = std::sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            for (int k = 0; k < 3; ++k) {
                out.wi[k] = len > 0.0f ? L[k] / len : 0.0f;
                out.contribution[k] = Cl[k];
                out.opacity[k] = Ol[k];
                out.point.P[k] = ref.P[3 * (size_t)i + (size_t)k] + L[k]; // the point on the light: the receiver's P plus the saved vector (the other globals are zero)
            }
            out.distance = e->distant ? std::numeric_limits<float>::infinity() : len;
            out.pdf = 0.0f;
            if (out.lightClass == OR_LIGHT_CONE) {
                out.measure = OR_LIGHT_MEASURE_NONE; // named, never selected
                out.flags = 0;
            }
            else {
                out.measure = OR_LIGHT_MEASURE_DELTA;
                out.flags = OR_LIGHT_FLAG_DELTA;
            }
            if (shader->shaderDescription() != nullptr && shader->shaderDescription()->lightVisibilityEvidence)
                out.flags |= OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY;
            if ((shader->flags & SHADERFLAGS_NONDIFFUSE) != 0 && shader->data != nullptr) {
                const CLightShaderData *d = static_cast<const CLightShaderData *>(shader->data);
                out.nonDiffuse = e->savedState[2 + d->nonDiffuseIndex][d->nonDiffuseStep * i];
            }
            if ((shader->flags & SHADERFLAGS_NONSPECULAR) != 0 && shader->data != nullptr) {
                const CLightShaderData *d = static_cast<const CLightShaderData *>(shader->data);
                out.nonSpecular = e->savedState[2 + d->nonSpecularIndex][d->nonSpecularStep * i];
            }
            return out;
        }

        // The table's entry points. classify and sampleDirect run the light (the service itself uses runClassic and keeps the run, so the light runs once per eligibleLights call)
        void classicPrepare(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}

        void classicClassify(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, uint8_t *lightClass) {
            uint8_t cls = OR_LIGHT_NOT_WIRED_CLASS;
            if (ClassicInstance *c = asClassic(instance); c != nullptr && c->shader != nullptr) {
                if ((c->shader->flags & SHADERFLAGS_NONAMBIENT) == 0)
                    cls = OR_LIGHT_AMBIENT;
                else if (host != nullptr)
                    cls = runClassic(*reinterpret_cast<CShadingContext *>(host), instance, *ref).lightClass;
            }
            for (int i = 0; i < ref->n; ++i)
                lightClass[i] = cls;
        }

        // One entry per point, in point order, the FIRST entry of the run, when the caller's capacity is one per point; capacity for every entry of every point makes all of them, in
        // execution order, first[p] + ordinal. An entry that does not fit is not written (count[p] shorter): the service never calls this, it uses runClassic.
        void classicSampleDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *, OrDirectSamples *out) {
            ClassicInstance *c = asClassic(instance);
            ClassicRun run;
            if (c != nullptr && c->shader != nullptr && host != nullptr)
                run = runClassic(*reinterpret_cast<CShadingContext *>(host), instance, *ref);
            int next = 0;
            for (int p = 0; p < ref->n; ++p) {
                out->first[p] = next;
                out->count[p] = 0;
                const int numEntries = (run.available && !run.ambient) ? run.numEntries : 1;
                for (int j = 0; j < numEntries && next < out->capacity; ++j, ++next) {
                    ClassicEntry e;
                    if (!run.available) {
                        e.status = OR_LIGHT_STATUS_UNAVAILABLE;
                        e.lightClass = OR_LIGHT_NOT_WIRED_CLASS;
                    }
                    else if (run.ambient) {
                        e.lightClass = OR_LIGHT_AMBIENT;
                    }
                    else {
                        e = run.at(j, p);
                    }
                    const int q = next;
                    out->status[q] = e.status;
                    out->lightClass[q] = e.lightClass;
                    out->measure[q] = e.measure;
                    out->flags[q] = e.flags;
                    for (int k = 0; k < 3; ++k) {
                        out->wi[3 * q + k] = e.wi[k];
                        out->contribution[3 * q + k] = e.contribution[k];
                        out->opacity[3 * q + k] = e.opacity[k];
                    }
                    out->distance[q] = e.distance;
                    out->pdf[q] = e.pdf;
                    out->point[q] = e.point;
                    out->ordinal[q] = j;
                    out->category[q] = e.category;
                    out->nonDiffuse[q] = e.nonDiffuse;
                    out->nonSpecular[q] = e.nonSpecular;
                    ++out->count[p];
                }
            }
        }

        // a delta light has no density to evaluate: the service never asks a classic light (pdf 0, measure NONE)
        void classicPdfDirect(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const OrLightPoint *, const float *, float *pdf, uint8_t *measure) {
            for (int i = 0; i < ref->n; ++i) {
                pdf[i] = 0.0f;
                measure[i] = OR_LIGHT_MEASURE_NONE;
            }
        }

        // ---- boundarea: the direct entries (Phase 9); emission is Phase 10 ------------------------------------------------------------------------------------------------------

        void boundPrepare(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}

        // a bound light that reaches a list is AREA (eligibleLights has applied the receiver skip, the controls and the area)
        void boundClassify(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *lightClass) {
            for (int i = 0; i < ref->n; ++i)
                lightClass[i] = OR_LIGHT_AREA;
        }

        void setEntry(OrDirectSamples *out, int i, uint8_t status, uint8_t cls) {
            out->first[i] = i;
            out->count[i] = 1;
            out->status[i] = status;
            out->lightClass[i] = cls;
            out->measure[i] = OR_LIGHT_MEASURE_NONE;
            out->flags[i] = 0;
            out->pdf[i] = 0.0f;
            out->distance[i] = 0.0f;
            out->ordinal[i] = 0;
            out->category[i] = 0;
            out->nonDiffuse[i] = 0.0f;
            out->nonSpecular[i] = 0.0f;
            for (int k = 0; k < 3; ++k)
                out->wi[3 * i + k] = out->contribution[3 * i + k] = 0.0f;
            for (int k = 0; k < 3; ++k)
                out->opacity[3 * i + k] = 1.0f;
            std::memset(&out->point[i], 0, sizeof(OrLightPoint));
        }

        // One sample per point: the light's own Cl at the point the caller's draw (u1, u2) names on the emitters, measure AREA, pdf 1 / totalArea, the geometry term in Cl
        void boundSampleDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *u, OrDirectSamples *out) {
            BoundAreaInstance *b = asBound(instance);
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            const int n = std::min(ref->n, out->capacity);
            openrender::shading::AreaLightInfo info;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && ctx->areaLightSampler() != nullptr)
                info = ctx->areaLightSampler()->areaLight(*ctx, b->shader);
            CShadingContext::BoundLightSample s;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && info.bound && info.totalArea > 0.0) {
                std::vector<float> u1((size_t)ref->n), u2((size_t)ref->n);
                for (int i = 0; i < ref->n; ++i) {
                    u1[(size_t)i] = u[2 * (size_t)i];
                    u2[(size_t)i] = u[2 * (size_t)i + 1];
                }
                s = ctx->serviceSampleBoundLight(b->shader, info, *ref, u1.data(), u2.data());
            }
            const float pdf = (float)(1.0 / info.totalArea); // the one expression of sampleDirect and pdfDirect
            for (int i = 0; i < n; ++i) {
                if (!s.available) {
                    setEntry(out, i, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS);
                    continue;
                }
                if (!(s.pdfA[(size_t)i] > 0.0f) || s.tags[(size_t)i] != 0) { // no emitter point here, or the light's own cone culled the receiver
                    setEntry(out, i, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_AREA);
                    continue;
                }
                setEntry(out, i, OR_LIGHT_STATUS_OK, OR_LIGHT_AREA);
                OrLightPoint &pt = out->point[i];
                for (int k = 0; k < 3; ++k) {
                    pt.P[k] = s.P[3 * (size_t)i + (size_t)k];
                    pt.N[k] = s.N[3 * (size_t)i + (size_t)k];
                    pt.Ng[k] = s.Ng[3 * (size_t)i + (size_t)k];
                    pt.dPdu[k] = s.dPdu[3 * (size_t)i + (size_t)k];
                    pt.dPdv[k] = s.dPdv[3 * (size_t)i + (size_t)k];
                    out->contribution[3 * i + k] = s.Cl[3 * (size_t)i + (size_t)k];
                    out->opacity[3 * i + k] = s.Ol[3 * (size_t)i + (size_t)k];
                }
                pt.u = s.uvst[4 * (size_t)i];
                pt.v = s.uvst[4 * (size_t)i + 1];
                pt.s = s.uvst[4 * (size_t)i + 2];
                pt.t = s.uvst[4 * (size_t)i + 3];
                double d[3], r2 = 0.0;
                for (int k = 0; k < 3; ++k) {
                    d[k] = (double)pt.P[k] - (double)ref->P[3 * i + k];
                    r2 += d[k] * d[k];
                }
                const double r = std::sqrt(r2);
                for (int k = 0; k < 3; ++k)
                    out->wi[3 * i + k] = r > 0.0 ? (float)(d[k] / r) : 0.0f;
                out->distance[i] = (float)r;
                out->measure[i] = OR_LIGHT_MEASURE_AREA;
                out->flags[i] = OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION;
                out->pdf[i] = pdf;
            }
        }

        // the density by area, the same number for every point (a sample's own point included: rule 2)
        void boundPdfDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const OrLightPoint *, const float *, float *pdf, uint8_t *measure) {
            BoundAreaInstance *b = asBound(instance);
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            double area = 0.0;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && ctx->areaLightSampler() != nullptr) {
                const openrender::shading::AreaLightInfo info = ctx->areaLightSampler()->areaLight(*ctx, b->shader);
                area = info.bound ? info.totalArea : 0.0;
            }
            for (int i = 0; i < ref->n; ++i) {
                pdf[i] = area > 0.0 ? (float)(1.0 / area) : 0.0f;
                measure[i] = area > 0.0 ? (uint8_t)OR_LIGHT_MEASURE_AREA : (uint8_t)OR_LIGHT_MEASURE_NONE;
            }
        }

        const OrLightKindTable kBoundArea = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "boundarea", nullptr, 0, createBoundArea, openrender::shading::lightkind::destroyInstance, boundPrepare,
                                             boundClassify, boundSampleDirect, boundPdfDirect, Unsupported::sampleEmission, Unsupported::pdfEmission, Unsupported::evalEmission};
        OR_LIGHT_STUB_TABLE(kRsl2, "rsl2", createRsl2, NotWired);

        // every emission entry of a classic light is UNSUPPORTED (FR-016, US4-3): the stubs' emission entries
        const OrLightKindTable kClassic = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "classic", nullptr, 0, createClassic, openrender::shading::lightkind::destroyInstance,
                                           classicPrepare, classicClassify, classicSampleDirect, classicPdfDirect, Unsupported::sampleEmission, Unsupported::pdfEmission,
                                           Unsupported::evalEmission};

    } // namespace

    const OrLightKindTable *classicLightTable() { return &kClassic; }
    const OrLightKindTable *boundAreaLightTable() { return &kBoundArea; }
    const OrLightKindTable *rsl2LightTable() { return &kRsl2; }

    OrLightInstance *makeClassicInstance(const CShaderInstance *shader) {
        const void *handle[1] = {shader};
        const OrLightParam param{"shader", OR_LIGHT_PARAM_HANDLE, 1, handle};
        return createClassic(1, &param);
    }

    OrLightInstance *makeBoundAreaInstance(const CShaderInstance *shader) {
        const void *handle[1] = {shader};
        const OrLightParam param{"shader", OR_LIGHT_PARAM_HANDLE, 1, handle};
        return createBoundArea(1, &param);
    }

    CShaderInstance *classicShaderOf(const OrLightInstance *instance) {
        const ClassicInstance *c = (instance != nullptr && std::strcmp(instance->kind, "classic") == 0) ? static_cast<const ClassicInstance *>(instance) : nullptr;
        return c != nullptr ? c->shader : nullptr;
    }

    ClassicRun runClassic(CShadingContext &context, OrLightInstance *instance, const OrLightRefBatch &ref) {
        ClassicRun out;
        ClassicInstance *c = asClassic(instance);
        if (c == nullptr || c->shader == nullptr || context.currentShadingState == nullptr || context.currentShadingState->currentAttributes == nullptr || ref.n != context.currentShadingState->numVertices ||
            ref.n <= 0)
            return out; // not available
        out.available = true;
        out.n = ref.n;
        if ((c->shader->flags & SHADERFLAGS_NONAMBIENT) == 0) { // no illuminate and no solar: AMBIENT, never run
            out.ambient = true;
            out.lightClass = OR_LIGHT_AMBIENT;
            return out;
        }
        // the entries live in the thread arena until `run` dies; they are copied into `out` first, so the arena goes back to where it was when this returns
        CShadingContext::ClassicLightRun run = context.serviceRunClassicLight(c->shader, ref);
        if (!run.available) {
            out.available = false;
            return out;
        }
        out.numEntries = (int)run.entries.size();
        out.entries.resize((size_t)out.numEntries * (size_t)out.n);
        for (int j = 0; j < out.numEntries; ++j)
            for (int i = 0; i < out.n; ++i)
                out.entries[(size_t)j * (size_t)out.n + (size_t)i] = makeEntry(run.entries[(size_t)j], i, ref, c->shader);
        if (out.numEntries > 0)
            out.lightClass = out.entries[0].lightClass;
        return out;
    }

} // namespace openrender::shading
