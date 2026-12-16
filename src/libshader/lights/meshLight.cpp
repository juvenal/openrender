/**
 * Project: openRender
 *
 * File: meshLight.cpp
 *
 * Description:
 *   The mesh light kind (spec 041, contracts/light-abi.md, research R9): a one-sided emitter that samples the emitter set of a bound light through the unchanged
 *   IAreaLightSampler, reached through the host (the calling thread's shading context). Its radiance is its own, Le = intensity x lightcolor, on the side of the emitter's normal;
 *   the point comes from the sampler (areaLight() for totalArea, sampleEmitters() for the point and its normal, the caller's draws); the density is converted to solid angle at the
 *   reference point, pdf = (r^2 / |cos thetaL|) / totalArea, and a point behind the emitter or at a grazing angle is NO_SAMPLE. With no area-light sampler on the context, or an
 *   identity that names a light with no emitting area, every query answers UNAVAILABLE (no sample, no density, no contribution: contracts/light-abi.md, "mesh"). Emission is Phase 10.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "libshader/shading/shading.h"
#include "lightKindSupport.h"
#include "lightRegistry.h"
#include "lightSampling.h"

namespace openrender::shading {

    namespace {

        using namespace lightkind;

        const SParamSpec kMeshParams[] = {kIntensity, kLightColor, {"emitters", OR_LIGHT_PARAM_HANDLE, 1}};

        // a point whose cosine with the emitter's normal is below this is edge-on: NO_SAMPLE (the density r^2 / |cos| would blow up)
        constexpr double kMinCos = 1e-6;

        struct MeshInstance : OrLightInstance {
                MeshInstance() : OrLightInstance("mesh") {}
                float intensity = 1.0f;
                float lightcolor[3] = {1.0f, 1.0f, 1.0f};
                const CShaderGroupRefTarget *emitters = nullptr;
        };

        OrLightInstance *createMesh(int n, const OrLightParam *p) {
            if (!checkParams("mesh", n, p, kMeshParams))
                return nullptr;
            MeshInstance *m = new MeshInstance;
            if (const float *v = paramValues(n, p, "intensity"))
                m->intensity = v[0];
            if (const float *v = paramValues(n, p, "lightcolor"))
                std::memcpy(m->lightcolor, v, sizeof(m->lightcolor));
            for (int i = 0; i < n; ++i)
                if (std::strcmp(p[i].name, "emitters") == 0)
                    m->emitters = static_cast<const CShaderGroupRefTarget *>(static_cast<const void *const *>(p[i].values)[0]);
            return m;
        }

        MeshInstance *asMesh(OrLightInstance *i) { return (i != nullptr && std::strcmp(i->kind, "mesh") == 0) ? static_cast<MeshInstance *>(i) : nullptr; }

        // the context's sampler and the emitter set's total area, or false (no sampler, no identity, an identity that is not a bound light, no area)
        bool emitterArea(OrLightHost *host, MeshInstance *m, CShadingContext **ctxOut, double *totalArea) {
            CShadingContext *ctx = reinterpret_cast<CShadingContext *>(host);
            if (ctx == nullptr || m == nullptr || m->emitters == nullptr || ctx->areaLightSampler() == nullptr)
                return false;
            const AreaLightInfo info = ctx->areaLightSampler()->areaLight(*ctx, m->emitters);
            if (!info.bound || !(info.totalArea > 0.0))
                return false;
            *ctxOut = ctx;
            *totalArea = info.totalArea;
            return true;
        }

        // The solid-angle density of the emitter point `Pl` (normal `Nl`) seen from the receiver `P`: (r^2 / |cos thetaL|) / totalArea, and whether the receiver is in front of the
        // emitter and not edge-on. One expression, shared by the sample and pdfDirect (rule 2: bit for bit).
        bool solidAnglePdf(const float *P, const float *Pl, const float *Nl, double totalArea, float *pdf, double wi[3], double *dist) {
            double d[3], r2 = 0.0, nl2 = 0.0;
            for (int k = 0; k < 3; ++k) {
                d[k] = (double)Pl[k] - (double)P[k];
                r2 += d[k] * d[k];
                nl2 += (double)Nl[k] * Nl[k];
            }
            if (!(r2 > 0.0) || !(nl2 > 0.0))
                return false;
            const double r = std::sqrt(r2), nl = std::sqrt(nl2);
            double cosl = 0.0;
            for (int k = 0; k < 3; ++k) {
                wi[k] = d[k] / r;
                cosl -= (double)Nl[k] / nl * wi[k]; // the emitter's side faces the receiver when its normal is against wi
            }
            if (!(cosl > kMinCos))
                return false; // behind the emitter, in its plane or edge-on
            *pdf = (float)((r2 / cosl) / totalArea);
            *dist = r;
            return true;
        }

        void meshPrepare(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}

        void meshClassify(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, uint8_t *lightClass) {
            CShadingContext *ctx = nullptr;
            double area = 0.0;
            const uint8_t cls = emitterArea(host, asMesh(instance), &ctx, &area) ? (uint8_t)OR_LIGHT_AREA : (uint8_t)OR_LIGHT_NOT_WIRED_CLASS;
            for (int i = 0; i < ref->n; ++i)
                lightClass[i] = cls;
        }

        void setMeshEntry(OrDirectSamples *out, int i, uint8_t status, uint8_t cls) {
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
            for (int k = 0; k < 3; ++k) {
                out->wi[3 * i + k] = out->contribution[3 * i + k] = 0.0f;
                out->opacity[3 * i + k] = 1.0f;
            }
            std::memset(&out->point[i], 0, sizeof(OrLightPoint));
        }

        void meshSampleDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *u, OrDirectSamples *out) {
            MeshInstance *m = asMesh(instance);
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            const int n = std::min(ref->n, out->capacity);
            if (!emitterArea(host, m, &ctx, &totalArea)) { // no sampler, or nothing to sample: no sample, no density, no contribution
                for (int i = 0; i < n; ++i)
                    setMeshEntry(out, i, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS);
                return;
            }
            // the nine light-surface globals of the emitter points, one buffer each; the caller's draws, the receiver's shutter fractions
            const size_t k1 = (size_t)std::max(n, 1);
            std::vector<float> P(3 * k1), N(3 * k1), Ng(3 * k1), dPdu(3 * k1), dPdv(3 * k1), U(k1), V(k1), S(k1), T(k1), u1(k1), u2(k1), time(k1, 0.0f), pdfA(k1, 0.0f);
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
            for (int i = 0; i < n; ++i) {
                u1[(size_t)i] = u[2 * (size_t)i];
                u2[(size_t)i] = u[2 * (size_t)i + 1];
                time[(size_t)i] = ref->time != nullptr ? ref->time[i] : 0.0f;
            }
            ctx->areaLightSampler()->sampleEmitters(*ctx, m->emitters, n, u1.data(), u2.data(), time.data(), table.data(), pdfA.data());
            for (int i = 0; i < n; ++i) {
                setMeshEntry(out, i, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_AREA); // until the point is a sample
                if (!(pdfA[(size_t)i] > 0.0f))
                    continue;
                float pdf;
                double wd[3], dist;
                if (!solidAnglePdf(ref->P + 3 * i, &P[3 * (size_t)i], &N[3 * (size_t)i], totalArea, &pdf, wd, &dist))
                    continue;
                // Spec 042 (maintainer decision, 2026-12-15, option (a)): the entry is what meshEvalDirect returns for the sample's own direction, bit for bit. The float direction wi0 to the
                // draw's point is the one reported; the point is the nearest emitter point along wi0 (the call meshEvalDirect makes); a ray that finds none keeps the draw's own point.
                float wi0[3];
                for (int k = 0; k < 3; ++k)
                    wi0[k] = (float)wd[k];
                OrLightPoint pt;
                std::memset(&pt, 0, sizeof(pt));
                float tHit = -1.0f;
                if (ctx->areaLightSampler()->intersectEmitters(*ctx, m->emitters, 1, ref->P + 3 * i, wi0, &time[(size_t)i], &pt, &tHit) < 1) {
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
                if (!solidAnglePdf(ref->P + 3 * i, pt.P, pt.N, totalArea, &pdf, wd, &dist))
                    continue;
                out->status[i] = OR_LIGHT_STATUS_OK;
                out->measure[i] = OR_LIGHT_MEASURE_SOLID_ANGLE;
                out->pdf[i] = pdf;
                out->distance[i] = (float)dist;
                out->point[i] = pt;
                for (int k = 0; k < 3; ++k) {
                    out->wi[3 * i + k] = wi0[k];
                    out->contribution[3 * i + k] = m->intensity * m->lightcolor[k]; // Le, one-sided: this side of the emitter
                }
            }
        }

        // Spec 042 (light ABI 1.1.0): the entry along wi (3 floats per point): the nearest point of the emitters along the ray from the receiver, found by the sampler's
        // intersectEmitters(), with the sample's own fields (the same density expression); NO_SAMPLE where the ray misses or the receiver is behind or edge-on
        void meshEvalDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const float *wi, OrDirectSamples *out) {
            MeshInstance *m = asMesh(instance);
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            const int n = std::min(ref->n, out->capacity);
            if (!emitterArea(host, m, &ctx, &totalArea)) {
                for (int i = 0; i < n; ++i)
                    setMeshEntry(out, i, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS);
                return;
            }
            const size_t k1 = (size_t)std::max(n, 1);
            std::vector<float> time(k1, 0.0f), t(k1, 0.0f);
            std::vector<OrLightPoint> points(k1);
            for (int i = 0; i < n; ++i)
                time[(size_t)i] = ref->time != nullptr ? ref->time[i] : 0.0f;
            // one ray at a time: a miss leaves its slot alone, so the hit count says nothing about which rays hit
            for (int i = 0; i < n; ++i) {
                setMeshEntry(out, i, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_AREA);
                std::memset(&points[(size_t)i], 0, sizeof(OrLightPoint));
                t[(size_t)i] = -1.0f;
                if (ctx->areaLightSampler()->intersectEmitters(*ctx, m->emitters, 1, ref->P + 3 * i, wi + 3 * i, &time[(size_t)i], &points[(size_t)i], &t[(size_t)i]) < 1)
                    continue;
                const OrLightPoint &hit = points[(size_t)i];
                float pdf;
                double w[3], dist;
                if (!solidAnglePdf(ref->P + 3 * i, hit.P, hit.N, totalArea, &pdf, w, &dist))
                    continue;
                out->status[i] = OR_LIGHT_STATUS_OK;
                out->measure[i] = OR_LIGHT_MEASURE_SOLID_ANGLE;
                out->pdf[i] = pdf;
                out->distance[i] = (float)dist;
                out->point[i] = hit;
                for (int k = 0; k < 3; ++k) {
                    out->wi[3 * i + k] = wi[3 * i + k]; // the caller's direction, as sampleDirect reports the one it found its point along
                    out->contribution[3 * i + k] = m->intensity * m->lightcolor[k];
                }
            }
        }

        // at the caller's point record: the same expression as the sample (bit for bit at the sample's own point), 0 and NONE where the receiver is behind or edge-on
        void meshPdfDirect(OrLightInstance *instance, OrLightHost *host, const OrLightRefBatch *ref, const OrLightPoint *points, const float *, float *pdf, uint8_t *measure) {
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            const bool have = emitterArea(host, asMesh(instance), &ctx, &totalArea);
            for (int i = 0; i < ref->n; ++i) {
                pdf[i] = 0.0f;
                measure[i] = OR_LIGHT_MEASURE_NONE;
                float p;
                double wi[3], dist;
                if (have && solidAnglePdf(ref->P + 3 * i, points[i].P, points[i].N, totalArea, &p, wi, &dist)) {
                    pdf[i] = p;
                    measure[i] = OR_LIGHT_MEASURE_SOLID_ANGLE;
                }
            }
        }

        // ---- emission (Phase 10): the kind emits from the emitters of its bound light, one-sided, cosine-weighted about the emitter's normal ------------------------------------------
        // pdfPosition = 1 / totalArea, pdfDirection = |d . N| / pi (one expression, shared by the sample and pdfEmission), Le = intensity x lightcolor on the side the normal faces (no cosine
        // inside it: the estimator is Le w / (pdfPosition pdfDirection) with w = |d . N|); UNAVAILABLE with no sampler or no emitting area, as the direct queries

        double meshCosine(const float *dir, const float *N) {
            double c = 0.0, nl = 0.0;
            for (int k = 0; k < 3; ++k) {
                c += (double)dir[k] * N[k];
                nl += (double)N[k] * N[k];
            }
            return nl > 0.0 ? c / std::sqrt(nl) : 0.0;
        }

        float meshDirectionPdf(const float *dir, const float *N) {
            const double c = meshCosine(dir, N);
            return c > 0.0 ? (float)(c / 3.14159265358979323846) : 0.0f;
        }

        void clearMeshEmission(OrEmissionSamples *out, int i, uint8_t status) {
            out->status[i] = status;
            out->positionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->directionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->flags[i] = 0;
            for (int k = 0; k < 3; ++k)
                out->origin[3 * i + k] = out->direction[3 * i + k] = out->Le[3 * i + k] = 0.0f;
            out->pdfPosition[i] = out->pdfDirection[i] = 0.0f;
            std::memset(&out->point[i], 0, sizeof(OrLightPoint));
        }

        void meshSampleEmission(OrLightInstance *instance, OrLightHost *host, int n, const float *u, const float *time, const uint64_t *, OrEmissionSamples *out) {
            for (int i = 0; i < n; ++i)
                clearMeshEmission(out, i, OR_LIGHT_STATUS_UNAVAILABLE);
            MeshInstance *m = asMesh(instance);
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            if (n <= 0 || !emitterArea(host, m, &ctx, &totalArea))
                return;
            const size_t c = (size_t)n;
            std::vector<float> P(3 * c), N(3 * c), Ng(3 * c), dPdu(3 * c), dPdv(3 * c), U(c), V(c), S(c), T(c), u1(c), u2(c), pdfA(c, 0.0f);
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
                u1[i] = u[4 * i];
                u2[i] = u[4 * i + 1];
            }
            ctx->areaLightSampler()->sampleEmitters(*ctx, m->emitters, n, u1.data(), u2.data(), time, table.data(), pdfA.data());
            const float pdfPosition = (float)(1.0 / totalArea);
            for (size_t i = 0; i < c; ++i) {
                double nn[3] = {N[3 * i], N[3 * i + 1], N[3 * i + 2]};
                const double nl = std::sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
                if (!(pdfA[i] > 0.0f) || !(nl > 0.0)) {
                    clearMeshEmission(out, (int)i, OR_LIGHT_STATUS_NO_SAMPLE);
                    continue;
                }
                for (int k = 0; k < 3; ++k)
                    nn[k] /= nl;
                double w[3];
                openrender::shading::lightmath::cosineHemisphere(nn, (double)u[4 * i + 2], (double)u[4 * i + 3], w);
                out->status[i] = OR_LIGHT_STATUS_OK;
                out->positionMeasure[i] = OR_LIGHT_MEASURE_AREA;
                out->directionMeasure[i] = OR_LIGHT_MEASURE_SOLID_ANGLE;
                out->flags[i] = 0;
                OrLightPoint &pt = out->point[i];
                std::memset(&pt, 0, sizeof(pt));
                for (int k = 0; k < 3; ++k) {
                    out->direction[3 * i + (size_t)k] = (float)w[k];
                    out->origin[3 * i + (size_t)k] = P[3 * i + (size_t)k];
                    out->Le[3 * i + (size_t)k] = m->intensity * m->lightcolor[k];
                    pt.P[k] = P[3 * i + (size_t)k];
                    pt.N[k] = N[3 * i + (size_t)k];
                    pt.Ng[k] = Ng[3 * i + (size_t)k];
                    pt.dPdu[k] = dPdu[3 * i + (size_t)k];
                    pt.dPdv[k] = dPdv[3 * i + (size_t)k];
                }
                pt.u = U[i];
                pt.v = V[i];
                pt.s = S[i];
                pt.t = T[i];
                out->pdfPosition[i] = pdfPosition;
                out->pdfDirection[i] = meshDirectionPdf(&out->direction[3 * i], pt.N);
            }
        }

        void meshPdfEmission(OrLightInstance *instance, OrLightHost *host, int n, const OrLightPoint *points, const float *dir, float *pdfPosition, float *pdfDirection, uint8_t *status) {
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            const bool have = emitterArea(host, asMesh(instance), &ctx, &totalArea);
            for (int i = 0; i < n; ++i) {
                pdfPosition[i] = pdfDirection[i] = 0.0f;
                if (!have) {
                    status[i] = OR_LIGHT_STATUS_UNAVAILABLE;
                    continue;
                }
                const float pd = meshDirectionPdf(dir + 3 * i, points[i].N);
                status[i] = pd > 0.0f ? OR_LIGHT_STATUS_OK : OR_LIGHT_STATUS_NO_SAMPLE; // behind the emitter, in its plane: nothing is emitted that way
                if (pd > 0.0f) {
                    pdfPosition[i] = (float)(1.0 / totalArea);
                    pdfDirection[i] = pd;
                }
            }
        }

        void meshEvalEmission(OrLightInstance *instance, OrLightHost *host, int n, const OrLightPoint *points, const float *dir, const float *, const uint64_t *, float *Le, uint8_t *status) {
            MeshInstance *m = asMesh(instance);
            CShadingContext *ctx = nullptr;
            double totalArea = 0.0;
            const bool have = emitterArea(host, m, &ctx, &totalArea);
            for (int i = 0; i < n; ++i) {
                for (int k = 0; k < 3; ++k)
                    Le[3 * i + k] = 0.0f;
                if (!have) {
                    status[i] = OR_LIGHT_STATUS_UNAVAILABLE;
                    continue;
                }
                status[i] = OR_LIGHT_STATUS_OK;
                if (meshCosine(dir + 3 * i, points[i].N) > 0.0)
                    for (int k = 0; k < 3; ++k)
                        Le[3 * i + k] = m->intensity * m->lightcolor[k];
            }
        }

        const OrLightKindTable kMesh = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION}, "mesh", nullptr, 0, createMesh, openrender::shading::lightkind::destroyInstance, meshPrepare, meshClassify,
                                        meshSampleDirect, meshPdfDirect, meshSampleEmission, meshPdfEmission, meshEvalEmission, meshEvalDirect};

    } // namespace

    const OrLightKindTable *meshLightTable() { return &kMesh; }

    const CShaderGroupRefTarget *meshEmittersOf(const OrLightInstance *instance) {
        const MeshInstance *m = (instance != nullptr && std::strcmp(instance->kind, "mesh") == 0) ? static_cast<const MeshInstance *>(instance) : nullptr;
        return m != nullptr ? m->emitters : nullptr;
    }

} // namespace openrender::shading
