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
#include "lightFrame.h"
#include "lightKindSupport.h"
#include "lightRegistry.h"
#include "lightSampling.h"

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

        // The entries of a bound light's samples: what boundSampleDirect and boundEvalDirect both write from a CShadingContext::BoundLightSample
        void boundFill(OrDirectSamples *out, const OrLightRefBatch *ref, int n, const CShadingContext::BoundLightSample &s, float pdf) {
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

        // Spec 042 (maintainer decision, 2026-12-15, option (a)): a sample is what evalDirect returns for the sample's own direction, bit for bit. The caller's draw (u1, u2) names a point P0
        // (the sampler's own table); the float direction wi0 from the receiver to P0 is the one this entry reports, the point is the nearest emitter point along wi0 (the same
        // intersectEmitters call boundEvalDirect makes, so the same bits), and the light shader runs once there. Where the ray finds no emitter (a grazing point) the entry keeps P0.
        // One sample per point: the light's own Cl at that point, measure AREA, pdf 1 / totalArea, the geometry term in Cl
        void boundSampleDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *u, OrDirectSamples *out) {
            BoundAreaInstance *b = asBound(instance);
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            const int n = std::min(ref->n, out->capacity);
            openrender::shading::AreaLightInfo info;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && ctx->areaLightSampler() != nullptr)
                info = ctx->areaLightSampler()->areaLight(*ctx, b->shader);
            CShadingContext::BoundLightSample s;
            std::vector<float> wi0;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && info.bound && info.totalArea > 0.0) {
                const size_t k1 = (size_t)std::max(ref->n, 1);
                std::vector<float> u1(k1), u2(k1), time(k1, 0.0f), pdfA(k1, 0.0f);
                std::vector<float> P(3 * k1), N(3 * k1), Ng(3 * k1), dPdu(3 * k1), dPdv(3 * k1), U(k1), V(k1), S(k1), T(k1);
                std::vector<float *> table((size_t)VARIABLE_CONSTANTWIDTH + 1, nullptr);
                table[VARIABLE_P] = P.data();
                table[VARIABLE_N] = N.data();
                table[VARIABLE_NG] = Ng.data();
                table[VARIABLE_DPDU] = dPdu.data();
                table[VARIABLE_DPDV] = dPdv.data();
                table[VARIABLE_U] = U.data();
                table[VARIABLE_V] = V.data();
                table[VARIABLE_S] = S.data();
                table[VARIABLE_T] = T.data();
                for (int i = 0; i < ref->n; ++i) {
                    u1[(size_t)i] = u[2 * (size_t)i];
                    u2[(size_t)i] = u[2 * (size_t)i + 1];
                    time[(size_t)i] = ref->time != nullptr ? ref->time[i] : 0.0f;
                }
                ctx->areaLightSampler()->sampleEmitters(*ctx, b->shader, ref->n, u1.data(), u2.data(), time.data(), table.data(), pdfA.data());
                std::vector<OrLightPoint> points(k1);
                std::vector<uint8_t> hit(k1, 0);
                wi0.assign(3 * k1, 0.0f);
                for (int i = 0; i < ref->n; ++i) {
                    std::memset(&points[(size_t)i], 0, sizeof(OrLightPoint));
                    if (!(pdfA[(size_t)i] > 0.0f))
                        continue; // no emitter point for this draw: the shader is not run for it
                    double d[3], r2 = 0.0;
                    for (int k = 0; k < 3; ++k) {
                        d[k] = (double)P[3 * (size_t)i + (size_t)k] - (double)ref->P[3 * i + k];
                        r2 += d[k] * d[k];
                    }
                    const double r = std::sqrt(r2);
                    for (int k = 0; k < 3; ++k)
                        wi0[3 * (size_t)i + (size_t)k] = r > 0.0 ? (float)(d[k] / r) : 0.0f;
                    float t = -1.0f;
                    hit[(size_t)i] = 1;
                    if (ctx->areaLightSampler()->intersectEmitters(*ctx, b->shader, 1, ref->P + 3 * i, &wi0[3 * (size_t)i], &time[(size_t)i], &points[(size_t)i], &t) < 1) {
                        OrLightPoint &pt = points[(size_t)i]; // the ray misses: the draw's own point
                        for (int k = 0; k < 3; ++k) {
                            pt.P[k] = P[3 * (size_t)i + (size_t)k];
                            pt.N[k] = N[3 * (size_t)i + (size_t)k];
                            pt.Ng[k] = Ng[3 * (size_t)i + (size_t)k];
                            pt.dPdu[k] = dPdu[3 * (size_t)i + (size_t)k];
                            pt.dPdv[k] = dPdv[3 * (size_t)i + (size_t)k];
                        }
                        pt.u = U[(size_t)i];
                        pt.v = V[(size_t)i];
                        pt.s = S[(size_t)i];
                        pt.t = T[(size_t)i];
                    }
                }
                s = ctx->serviceSampleBoundLight(b->shader, info, *ref, nullptr, nullptr, points.data(), hit.data());
            }
            boundFill(out, ref, n, s, (float)(1.0 / info.totalArea)); // the one expression of sampleDirect and pdfDirect
            for (int i = 0; i < n && !wi0.empty(); ++i)
                if (out->status[i] == OR_LIGHT_STATUS_OK)
                    for (int k = 0; k < 3; ++k)
                        out->wi[3 * i + k] = wi0[3 * (size_t)i + (size_t)k]; // the direction the point was found along: what evalDirect is given for this sample
        }

        // Spec 042 (light ABI 1.1.0): the entry along wi (3 floats per point): the emitter point is the nearest the ray from the receiver meets (IAreaLightSampler::intersectEmitters), the
        // light shader runs once, 0-D, with the real receiver as sampleDirect's run does, and the entry has the same fields (wi is the caller's direction, as sampleDirect reports its own).
        // Inside a shading call or a scope only (else UNAVAILABLE, as sampleDirect).
        void boundEvalDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *wi, OrDirectSamples *out) {
            BoundAreaInstance *b = asBound(instance);
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            const int n = std::min(ref->n, out->capacity);
            openrender::shading::AreaLightInfo info;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && ctx->areaLightSampler() != nullptr)
                info = ctx->areaLightSampler()->areaLight(*ctx, b->shader);
            CShadingContext::BoundLightSample s;
            if (ctx != nullptr && b != nullptr && b->shader != nullptr && info.bound && info.totalArea > 0.0) {
                std::vector<OrLightPoint> points((size_t)std::max(ref->n, 1));
                std::vector<uint8_t> hit((size_t)std::max(ref->n, 1), 0);
                for (int i = 0; i < ref->n; ++i) {
                    std::memset(&points[(size_t)i], 0, sizeof(OrLightPoint));
                    const float time = ref->time != nullptr ? ref->time[i] : 0.0f;
                    float t = -1.0f;
                    // one ray at a time: a miss leaves its slot alone, so the hit count is the only word on which ray hit
                    hit[(size_t)i] = ctx->areaLightSampler()->intersectEmitters(*ctx, b->shader, 1, ref->P + 3 * i, wi + 3 * i, &time, &points[(size_t)i], &t) > 0 ? 1 : 0;
                }
                s = ctx->serviceSampleBoundLight(b->shader, info, *ref, nullptr, nullptr, points.data(), hit.data());
            }
            boundFill(out, ref, n, s, (float)(1.0 / info.totalArea));
            for (int i = 0; i < n; ++i)
                if (out->status[i] == OR_LIGHT_STATUS_OK)
                    for (int k = 0; k < 3; ++k)
                        out->wi[3 * i + k] = wi[3 * i + k];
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

        // ---- the emission of a bound light (Phase 10, contracts/classic-adapter.md "Emission") -----------------------------------------------------------------------------------
        // The position is drawn by area over the emitters, from the photon-site stream of the sample's key (spec 057, FR-019: substream(root, lightKey, kAreaLightPhotonSite, 0, 0, 1)); the
        // direction is uniform on the hemisphere about the emitter's normal, from u[2], u[3]; Le is the shader's Cl with the receiver at unit distance (serviceEmitBoundLight), which carries
        // the emitter cosine. u[0], u[1] are not read: the position is the sample key's.

        // The density of the direction, one expression shared by the sample and pdfEmission (rule 2): 1 / (2 pi) on the emitter's side of its normal, 0 off it
        float boundDirectionPdf(const float *dir, const float *N) {
            double c = 0.0, nl = 0.0;
            for (int k = 0; k < 3; ++k) {
                c += (double)dir[k] * N[k];
                nl += (double)N[k] * N[k];
            }
            return (nl > 0.0 && c > 0.0) ? (float)(1.0 / (2.0 * 3.14159265358979323846)) : 0.0f;
        }

        // the context, the sampler's information and the frame, or false (UNAVAILABLE)
        bool boundEmitter(OrLightHost *host, BoundAreaInstance *b, CShadingContext **ctxOut, openrender::shading::AreaLightInfo *info, const openrender::shading::LightFrame **frame) {
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            if (ctx == nullptr || b == nullptr || b->shader == nullptr || ctx->areaLightSampler() == nullptr || ctx->lightFrame() == nullptr)
                return false;
            *info = ctx->areaLightSampler()->areaLight(*ctx, b->shader);
            if (!info->bound || !(info->totalArea > 0.0))
                return false;
            *ctxOut = ctx;
            *frame = ctx->lightFrame();
            return true;
        }

        void clearEmission(OrEmissionSamples *out, int i, uint8_t status) {
            out->status[i] = status;
            out->positionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->directionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->flags[i] = 0;
            for (int k = 0; k < 3; ++k)
                out->origin[3 * i + k] = out->direction[3 * i + k] = out->Le[3 * i + k] = 0.0f;
            out->pdfPosition[i] = out->pdfDirection[i] = 0.0f;
            std::memset(&out->point[i], 0, sizeof(OrLightPoint));
        }

        void boundSampleEmission(OrLightInstance *instance, OrLightHost *host, int n, const float *u, const float *time, const uint64_t *keys, OrEmissionSamples *out) {
            for (int i = 0; i < n; ++i)
                clearEmission(out, i, OR_LIGHT_STATUS_UNAVAILABLE);
            CShadingContext *ctx = nullptr;
            openrender::shading::AreaLightInfo info;
            const openrender::shading::LightFrame *frame = nullptr;
            BoundAreaInstance *b = asBound(instance);
            if (n <= 0 || !boundEmitter(host, b, &ctx, &info, &frame))
                return;
            namespace smp = openrender::sampling;
            const size_t c = (size_t)n;
            // the emitter points: one pair per sample from the photon site of its key
            const uint64_t lightKey = CShadingContext::boundLightKey(b->shader);
            std::vector<float> u1(c), u2(c), P(3 * c), N(3 * c), Ng(3 * c), dPdu(3 * c), dPdv(3 * c), U(c), V(c), S(c), T(c), pdfA(c, 0.0f);
            std::vector<float *> table((size_t)VARIABLE_CONSTANTWIDTH + 1, nullptr);
            table[VARIABLE_P] = P.data();
            table[VARIABLE_N] = N.data();
            table[VARIABLE_NG] = Ng.data();
            table[VARIABLE_DPDU] = dPdu.data();
            table[VARIABLE_DPDV] = dPdv.data();
            table[VARIABLE_U] = U.data();
            table[VARIABLE_V] = V.data();
            table[VARIABLE_S] = S.data();
            table[VARIABLE_T] = T.data();
            for (size_t i = 0; i < c; ++i) {
                smp::SampleKey root;
                root.full = root.path = keys[i];
                root.pixelSampleIndex = -1;
                root.kind = static_cast<uint8_t>(smp::SampleKind::Cell);
                const smp::Sample2D d = smp::drawAt2D(ctx->samplingConfig().backend, smp::substream(root, lightKey, smp::kAreaLightPhotonSite, 0, 0, 1), 0, 0);
                u1[i] = d.u;
                u2[i] = d.v;
            }
            ctx->areaLightSampler()->sampleEmitters(*ctx, b->shader, n, u1.data(), u2.data(), time, table.data(), pdfA.data());
            // the directions, uniform on the hemisphere about each point's normal
            std::vector<OrLightPoint> pts(c);
            std::vector<float> dir(3 * c, 0.0f), Cl(3 * c, 0.0f);
            std::vector<uint8_t> kept(c, 0);
            std::memset(pts.data(), 0, c * sizeof(OrLightPoint));
            for (size_t i = 0; i < c; ++i) {
                for (int k = 0; k < 3; ++k) {
                    pts[i].P[k] = P[3 * i + (size_t)k];
                    pts[i].N[k] = N[3 * i + (size_t)k];
                    pts[i].Ng[k] = Ng[3 * i + (size_t)k];
                    pts[i].dPdu[k] = dPdu[3 * i + (size_t)k];
                    pts[i].dPdv[k] = dPdv[3 * i + (size_t)k];
                }
                pts[i].u = U[i];
                pts[i].v = V[i];
                pts[i].s = S[i];
                pts[i].t = T[i];
                double nn[3] = {pts[i].N[0], pts[i].N[1], pts[i].N[2]};
                const double nl = std::sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
                if (!(pdfA[i] > 0.0f) || !(nl > 0.0))
                    continue;
                for (int k = 0; k < 3; ++k)
                    nn[k] /= nl;
                double w[3];
                openrender::shading::lightmath::uniformHemisphere(nn, (double)u[4 * i + 2], (double)u[4 * i + 3], w);
                for (int k = 0; k < 3; ++k)
                    dir[3 * i + (size_t)k] = (float)w[k];
            }
            if (!ctx->serviceEmitBoundLight(b->shader, *frame, n, pts.data(), dir.data(), time, keys, Cl.data(), kept.data()))
                return; // the shader could not run (no frame attributes, no services, the illumination hook): UNAVAILABLE
            const float pdfPosition = (float)(1.0 / info.totalArea);
            for (size_t i = 0; i < c; ++i) {
                const bool sample = pdfA[i] > 0.0f && kept[i] != 0;
                if (!sample) {
                    clearEmission(out, (int)i, OR_LIGHT_STATUS_NO_SAMPLE); // no emitter point here, or the run left no entry at it
                    continue;
                }
                out->status[i] = OR_LIGHT_STATUS_OK;
                out->positionMeasure[i] = OR_LIGHT_MEASURE_AREA;
                out->directionMeasure[i] = OR_LIGHT_MEASURE_SOLID_ANGLE;
                out->flags[i] = OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION;
                for (int k = 0; k < 3; ++k) {
                    out->origin[3 * i + (size_t)k] = pts[i].P[k];
                    out->direction[3 * i + (size_t)k] = dir[3 * i + (size_t)k];
                    out->Le[3 * i + (size_t)k] = Cl[3 * i + (size_t)k];
                }
                out->pdfPosition[i] = pdfPosition;
                out->pdfDirection[i] = boundDirectionPdf(&dir[3 * i], pts[i].N);
                out->point[i] = pts[i];
            }
        }

        void boundPdfEmission(OrLightInstance *instance, OrLightHost *host, int n, const OrLightPoint *points, const float *dir, float *pdfPosition, float *pdfDirection, uint8_t *status) {
            CShadingContext *ctx = nullptr;
            openrender::shading::AreaLightInfo info;
            const openrender::shading::LightFrame *frame = nullptr;
            const bool have = boundEmitter(host, asBound(instance), &ctx, &info, &frame);
            for (int i = 0; i < n; ++i) {
                pdfPosition[i] = pdfDirection[i] = 0.0f;
                if (!have) {
                    status[i] = OR_LIGHT_STATUS_UNAVAILABLE;
                    continue;
                }
                const float pd = boundDirectionPdf(dir + 3 * i, points[i].N);
                if (!(pd > 0.0f)) {
                    status[i] = OR_LIGHT_STATUS_NO_SAMPLE; // off the emitter's side: nothing is emitted that way
                    continue;
                }
                status[i] = OR_LIGHT_STATUS_OK;
                pdfPosition[i] = (float)(1.0 / info.totalArea);
                pdfDirection[i] = pd;
            }
        }

        void boundEvalEmission(OrLightInstance *instance, OrLightHost *host, int n, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le,
                               uint8_t *status) {
            CShadingContext *ctx = nullptr;
            openrender::shading::AreaLightInfo info;
            const openrender::shading::LightFrame *frame = nullptr;
            BoundAreaInstance *b = asBound(instance);
            for (int i = 0; i < n; ++i) {
                status[i] = OR_LIGHT_STATUS_UNAVAILABLE;
                Le[3 * i] = Le[3 * i + 1] = Le[3 * i + 2] = 0.0f;
            }
            if (n <= 0 || !boundEmitter(host, b, &ctx, &info, &frame))
                return;
            std::vector<uint8_t> kept((size_t)n, 0);
            if (!ctx->serviceEmitBoundLight(b->shader, *frame, n, points, dir, time, keys, Le, kept.data()))
                return;
            for (int i = 0; i < n; ++i)
                status[i] = kept[(size_t)i] != 0 ? OR_LIGHT_STATUS_OK : OR_LIGHT_STATUS_NO_SAMPLE;
        }

        const OrLightKindTable kBoundArea = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "boundarea", nullptr, 0, createBoundArea, openrender::shading::lightkind::destroyInstance, boundPrepare,
                                             boundClassify, boundSampleDirect, boundPdfDirect, boundSampleEmission, boundPdfEmission, boundEvalEmission, boundEvalDirect};
        OR_LIGHT_STUB_TABLE(kRsl2, "rsl2", createRsl2, NotWired);

        // every emission entry of a classic light is UNSUPPORTED (FR-016, US4-3): the stubs' emission entries
        const OrLightKindTable kClassic = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "classic", nullptr, 0, createClassic, openrender::shading::lightkind::destroyInstance,
                                           classicPrepare, classicClassify, classicSampleDirect, classicPdfDirect, Unsupported::sampleEmission, Unsupported::pdfEmission,
                                           Unsupported::evalEmission, nullptr};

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

    const CShaderInstance *boundAreaShaderOf(const OrLightInstance *instance) {
        const BoundAreaInstance *b = (instance != nullptr && std::strcmp(instance->kind, "boundarea") == 0) ? static_cast<const BoundAreaInstance *>(instance) : nullptr;
        return b != nullptr ? b->shader : nullptr;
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
