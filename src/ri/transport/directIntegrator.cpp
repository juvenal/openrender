/**
 * Project: openRender
 *
 * File: directIntegrator.cpp
 *
 * Description:
 *   See directIntegrator.h. The estimator is one function, direct::estimate, which render calls for every path (research R4, contracts/estimator-and-cells.md
 *   section 1, contracts/mis-pdf.md section 3). For each visibility sample, with the tree T, wo = -I and the shading frame of the tree (its own normal; the
 *   work's Ng where it has none):
 *
 *     Lo = emission(T) + sum over the eligible lights of pi * (the light's terms)
 *     radiance = Oi * (1 - holdout) * Lo, opacity = Oi, with Oi the work's Os (the hider has folded the presence into it)
 *
 *   A delta light takes one sample and no BSDF companion. A non-delta light takes `lightsamples` light samples, each with its BSDF companion (a sample of the
 *   BSDF whose direction is asked of the light's evalDirect), weighted by the power heuristic of mis::weights; a kind with no evalDirect takes the light strategy
 *   alone with weight 1. __nondiffuse and __nonspecular scale the lobes by group through the same OrBsdfTable. Every draw is keyed by the sample's key.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "transport/directIntegrator.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "common/diagnostics.h"
#include "common/rendererc.h"
#include "common/sampling.h"
#include "libshader/lights/lightKeys.h"
#include "libshader/lights/misContract.h"
#include "transport/transportServices.h"

namespace {

    namespace mis = openrender::shading::mis;
    namespace sampling = openrender::sampling;

    constexpr float kPi = 3.14159265358979323846f;

    std::atomic<uint64_t> createCalls{0}, configureCalls{0}, prepareCalls{0}, renderCalls{0}, finishCalls{0}, destroyCalls{0};

    // Read only after configure: nothing here is per point or per frame state of a render
    struct SDirectInstance {
            int lightSamples = 1;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The table
    // ---------------------------------------------------------------------------------------------------------------------------------

    OrIntegratorInstance *directCreate(void) {
        createCalls.fetch_add(1, std::memory_order_relaxed);
        return reinterpret_cast<OrIntegratorInstance *>(new (std::nothrow) SDirectInstance());
    }

    void directDestroy(OrIntegratorInstance *instance) {
        destroyCalls.fetch_add(1, std::memory_order_relaxed);
        delete reinterpret_cast<SDirectInstance *>(instance);
    }

    OrStatus directConfigure(OrIntegratorInstance *instance, const OrIntegratorSettings *settings, int *acceptedParameters) {
        configureCalls.fetch_add(1, std::memory_order_relaxed);
        SDirectInstance *self = reinterpret_cast<SDirectInstance *>(instance);
        if (self == nullptr || settings == nullptr)
            return OR_STATUS_BAD_ARGUMENT;
        self->lightSamples = 1;
        for (int i = 0; i < settings->numParameters && acceptedParameters != nullptr; ++i) {
            const OrIntegratorParameter &p = settings->parameters[i];
            acceptedParameters[i] = 0;
            if (p.name != nullptr && std::strcmp(p.name, "lightsamples") == 0 && p.type == TYPE_INTEGER && p.numItems == 1 && p.data != nullptr) {
                const int value = *static_cast<const int *>(p.data);
                if (value >= 1) { // below 1 is not accepted: the host reports it
                    self->lightSamples = value;
                    acceptedParameters[i] = 1;
                }
            }
        }
        return OR_STATUS_OK;
    }

    OrStatus directPrepare(OrIntegratorInstance *, const OrTransportHost *, const OrIntegratorFrame *) {
        prepareCalls.fetch_add(1, std::memory_order_relaxed);
        return OR_STATUS_OK;
    }

    void directFinish(OrIntegratorInstance *, const OrTransportHost *) {
        finishCalls.fetch_add(1, std::memory_order_relaxed);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The estimator
    // ---------------------------------------------------------------------------------------------------------------------------------

    namespace direct {

        // The memory a prepared BSDF keeps, freed when the render call ends
        class Scratch {
            public:
                Scratch() { alloc_.context = this, alloc_.allocate = &Scratch::allocate; }
                ~Scratch() {
                    for (const Block &b : blocks_)
                        ::operator delete(b.p, std::align_val_t(b.align));
                }
                Scratch(const Scratch &) = delete;
                Scratch &operator=(const Scratch &) = delete;
                const OrClosureAllocator *allocator() const { return &alloc_; }

            private:
                struct Block {
                        void *p;
                        size_t align;
                };
                static void *allocate(void *context, size_t size, size_t align) {
                    Scratch *self = static_cast<Scratch *>(context);
                    const size_t a = align < 16 ? 16 : align;
                    void *p = ::operator new(size == 0 ? 1 : size, std::align_val_t(a), std::nothrow);
                    if (p != nullptr)
                        self->blocks_.push_back({p, a});
                    return p;
                }
                OrClosureAllocator alloc_;
                std::vector<Block> blocks_;
        };

        inline bool finite3(const float v[3]) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }
        inline float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

        bool normalize3(const float in[3], float out[3]) {
            if (!finite3(in))
                return false;
            const double l = std::sqrt((double)in[0] * in[0] + (double)in[1] * in[1] + (double)in[2] * in[2]);
            if (!(l > 1e-20))
                return false;
            for (int k = 0; k < 3; ++k)
                out[k] = (float)(in[k] / l);
            return true;
        }

        // A perpendicular to a unit vector: the frame's tangent, which only an anisotropic lobe reads
        void tangentOf(const float n[3], float t[3]) {
            const float a[3] = {std::fabs(n[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(n[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};
            t[0] = a[1] * n[2] - a[2] * n[1];
            t[1] = a[2] * n[0] - a[0] * n[2];
            t[2] = a[0] * n[1] - a[1] * n[0];
            normalize3(t, t);
        }

        // One visibility sample of the work
        struct Point {
                bool valid = false; // a tree, finite geometry, a prepared BSDF
                float wo[3] = {0, 0, 0}, N[3] = {0, 0, 0};
                const OrBsdf *bsdf = nullptr;
                float Lo[3] = {0, 0, 0};
        };

        // The lobe groups __nondiffuse and __nonspecular scale (FR-014): diffuse and oren_nayar against microfacet and reflection
        constexpr uint32_t kDiffuseGroup = OR_BSDF_REFLECTION | OR_BSDF_TRANSMISSION | OR_BSDF_DIFFUSE;
        constexpr uint32_t kSpecularGroup = OR_BSDF_REFLECTION | OR_BSDF_TRANSMISSION | OR_BSDF_GLOSSY | OR_BSDF_SPECULAR;

        // The caller-owned arrays of one OrTransportDirectAnswer: n entries (one per point)
        struct AnswerStore {
                explicit AnswerStore(int n) {
                    const size_t k = (size_t)std::max(n, 1);
                    first.assign(k, 0), count.assign(k, 0), ordinal.assign(k, 0);
                    status.assign(k, 0), lightClass.assign(k, 0), measure.assign(k, 0);
                    flags.assign(k, 0);
                    wi.assign(3 * k, 0.0f), contribution.assign(3 * k, 0.0f), opacity.assign(3 * k, 0.0f);
                    distance.assign(k, 0.0f), pdf.assign(k, 0.0f), pdfSelect.assign(k, 1.0f), nonDiffuse.assign(k, 0.0f), nonSpecular.assign(k, 0.0f);
                    point.assign(k, OrLightPoint());
                    lightKey.assign(k, 0);
                    exclude.assign(k, nullptr);
                    std::memset(&a, 0, sizeof(a));
                    a.capacity = (int32_t)k;
                    a.first = first.data(), a.count = count.data();
                    a.status = status.data(), a.lightClass = lightClass.data(), a.measure = measure.data();
                    a.flags = flags.data();
                    a.wi = wi.data(), a.contribution = contribution.data(), a.opacity = opacity.data();
                    a.distance = distance.data(), a.pdf = pdf.data(), a.pdfSelect = pdfSelect.data();
                    a.point = point.data();
                    a.nonDiffuse = nonDiffuse.data(), a.nonSpecular = nonSpecular.data();
                    a.ordinal = ordinal.data(), a.lightKey = lightKey.data(), a.excludeLight = exclude.data();
                }
                OrTransportDirectAnswer a;

            private:
                std::vector<int32_t> first, count, ordinal;
                std::vector<uint8_t> status, lightClass, measure;
                std::vector<uint32_t> flags;
                std::vector<float> wi, contribution, opacity, distance, pdf, pdfSelect, nonDiffuse, nonSpecular;
                std::vector<OrLightPoint> point;
                std::vector<uint64_t> lightKey;
                std::vector<const void *> exclude;
        };

        struct Estimator {
                const OrTransportServices *sv;
                void *call;
                const OrRenderWork *work;
                int lightSamples;
                OrLightRefBatch ref;
                std::vector<float> refWo; // the reference batch's outgoing directions, which the caller owns
                std::vector<Point> points;
                OrTransportLightList lightList;
                std::vector<OrTransportLight> lightStore;

                OrBsdfQuery query(const Point &p, const float wi[3], uint32_t requested) const {
                    OrBsdfQuery q;
                    std::memset(&q, 0, sizeof(q));
                    q.structSize = sizeof(q);
                    std::memcpy(q.wo, p.wo, sizeof(q.wo));
                    std::memcpy(q.wi, wi, sizeof(q.wi));
                    std::memcpy(q.Ng, p.N, sizeof(q.Ng));
                    q.mode = OR_TRANSPORT_RADIANCE;
                    q.requested = requested;
                    return q;
                }

                // f(wo, wi) with the light's __nondiffuse and __nonspecular applied, the density of the whole BSDF for wi when asked; false when the BSDF gives nothing
                bool evaluate(const Point &p, const float wi[3], float nonDiffuse, float nonSpecular, float f[3], float *pdf) const {
                    const OrBsdfTable *t = sv->bsdf;
                    const float nd = std::isfinite(nonDiffuse) ? std::min(std::max(nonDiffuse, 0.0f), 1.0f) : 0.0f;
                    const float ns = std::isfinite(nonSpecular) ? std::min(std::max(nonSpecular, 0.0f), 1.0f) : 0.0f;
                    OrBsdfEval e;
                    std::memset(&e, 0, sizeof(e));
                    if (nd == 0.0f && ns == 0.0f) {
                        const OrBsdfQuery q = query(p, wi, OR_BSDF_ALL);
                        if (t->evaluate(p.bsdf, &q, &e) != OR_STATUS_OK || (e.flags & OR_BSDF_FAILED))
                            return false;
                        for (int k = 0; k < 3; ++k)
                            f[k] = e.f[k];
                        if (pdf != nullptr)
                            *pdf = e.pdfForward;
                    }
                    else {
                        OrBsdfEval d, s;
                        std::memset(&d, 0, sizeof(d));
                        std::memset(&s, 0, sizeof(s));
                        const OrBsdfQuery qd = query(p, wi, kDiffuseGroup), qs = query(p, wi, kSpecularGroup);
                        if (t->evaluate(p.bsdf, &qd, &d) != OR_STATUS_OK || t->evaluate(p.bsdf, &qs, &s) != OR_STATUS_OK || ((d.flags | s.flags) & OR_BSDF_FAILED))
                            return false;
                        for (int k = 0; k < 3; ++k)
                            f[k] = (1.0f - nd) * d.f[k] + (1.0f - ns) * s.f[k];
                        if (pdf != nullptr) {
                            OrBsdfEval all;
                            std::memset(&all, 0, sizeof(all));
                            const OrBsdfQuery qa = query(p, wi, OR_BSDF_ALL);
                            if (t->pdf(p.bsdf, &qa, &all) != OR_STATUS_OK)
                                return false;
                            *pdf = all.pdfForward;
                        }
                    }
                    return finite3(f) && (pdf == nullptr || std::isfinite(*pdf));
                }

                void notice(const std::string &key, const std::string &text) const { sv->notice(call, key.c_str(), CODE_INCAPABLE, text.c_str()); }

                // The draw of sample `index` of `samples` at `site`: the sub-stream is addressed by (key, site, occurrence) alone, so the sample count enters through the
                // key's pixelSampleIndex (indexBase = pixelSampleIndex * samples, as spec 039's samplesPerCall gives): one pixel's samples form one stratified set
                void draw(const OrSampleKey &key, uint16_t site, uint32_t occurrence, uint32_t samples, uint32_t index, int dims, float *out) const {
                    OrSampleKey k = key;
                    if (k.pixelSampleIndex >= 0)
                        k.pixelSampleIndex = (int32_t)(((uint64_t)(uint32_t)k.pixelSampleIndex * samples) & 0x7fffffffull);
                    sv->draw(call, &k, site, occurrence, index, dims, out);
                }

                // ---- what an entry of an answer says --------------------------------------------------------------------------------------

                struct Term {
                        float wi[3];
                        float L[3];     // radiance (a delta light: the contribution as delivered)
                        float pL;       // solid-angle density; 0 for a delta light
                        float select;   // the selection probability (1)
                        float nonDiffuse, nonSpecular;
                        bool delta;
                };

                // A light's term from entry `e`, or false for an entry that carries no light (no sample, a density that is 0, anything that is not finite)
                static bool decode(const OrTransportDirectAnswer &a, int e, Term &t) {
                    if (a.status[e] != OR_LIGHT_STATUS_OK)
                        return false;
                    if (!normalize3(a.wi + 3 * e, t.wi))
                        return false;
                    const float *C = a.contribution + 3 * e;
                    if (!finite3(C))
                        return false;
                    const float sel = a.pdfSelect != nullptr ? a.pdfSelect[e] : 1.0f;
                    if (!(sel > 0.0f) || !std::isfinite(sel))
                        return false;
                    t.select = sel;
                    t.nonDiffuse = a.nonDiffuse != nullptr ? a.nonDiffuse[e] : 0.0f;
                    t.nonSpecular = a.nonSpecular != nullptr ? a.nonSpecular[e] : 0.0f;
                    const uint8_t measure = a.measure[e];
                    const uint8_t cls = a.lightClass[e];
                    t.delta = measure == OR_LIGHT_MEASURE_DELTA || (a.flags[e] & OR_LIGHT_FLAG_DELTA) != 0 || cls == OR_LIGHT_DELTA_POSITION || cls == OR_LIGHT_DELTA_DIRECTION;
                    if (t.delta) {
                        std::memcpy(t.L, C, sizeof(t.L));
                        t.pL = 0.0f;
                        return true;
                    }
                    const float pdf = a.pdf[e];
                    if (!std::isfinite(pdf) || !(pdf > 0.0f))
                        return false;
                    if (measure == OR_LIGHT_MEASURE_SOLID_ANGLE) {
                        std::memcpy(t.L, C, sizeof(t.L));
                        t.pL = pdf;
                        return true;
                    }
                    if (measure == OR_LIGHT_MEASURE_AREA) {
                        // the density per area of the emitter, converted to solid angle at the receiver: p_A r^2 / |cos_l| (contracts/mis-pdf.md section 1); a bound light's
                        // contribution carries cos_l / r^2 (C-1), so the radiance is C r^2 / |cos_l| and L / p_l equals C / p_A
                        const float d = a.distance[e];
                        const float r2 = d * d;
                        const float cosL = std::fabs(dot3(a.point[e].N, t.wi));
                        if (!std::isfinite(r2) || !(cosL > 0.0f))
                            return false;
                        t.pL = mis::solidAngleFromArea(pdf, r2, cosL);
                        if (!(t.pL > 0.0f))
                            return false;
                        const float scale = (a.flags[e] & OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION) != 0 ? r2 / cosL : 1.0f;
                        for (int k = 0; k < 3; ++k)
                            t.L[k] = C[k] * scale;
                        return finite3(t.L);
                    }
                    return false;
                }

                // The visibility of every entry of the last answer; entries it cannot answer are blocked
                std::vector<OrVisibilityResult> visibility(const OrTransportDirectAnswer &a) const {
                    std::vector<OrVisibilityResult> v((size_t)std::max(a.numEntries, 0));
                    for (OrVisibilityResult &r : v)
                        std::memset(&r, 0, sizeof(r));
                    if (!v.empty() && sv->visibility(call, &ref, &a, OR_VISIBILITY_APPROXIMATE, v.data()) != OR_STATUS_OK)
                        for (OrVisibilityResult &r : v)
                            std::memset(&r, 0, sizeof(r));
                    return v;
                }
                static float transmittance(const OrVisibilityResult &v, int k) {
                    const float t = v.transmittance[k];
                    return std::isfinite(t) ? std::min(std::max(t, 0.0f), 1.0f) : 0.0f;
                }

                // Lo += weight * pi / n * f * L * V * |cos| / p   (the pi of FR-012 multiplies every light term)
                void add(Point &p, const Term &t, const OrVisibilityResult &v, const float f[3], float weight, float cosI, float density, int n) const {
                    if (!(weight > 0.0f) || !(cosI > 0.0f) || !(density > 0.0f) || !std::isfinite(density))
                        return;
                    float add[3];
                    for (int k = 0; k < 3; ++k) {
                        add[k] = (kPi / (float)n) * weight * f[k] * t.L[k] * transmittance(v, k) * cosI / density / t.select;
                        if (!std::isfinite(add[k]))
                            return; // nothing non-finite reaches the film
                    }
                    for (int k = 0; k < 3; ++k)
                        p.Lo[k] += add[k];
                }

                // ---- one eligible light ----------------------------------------------------------------------------------------------------

                void light(const OrTransportLight &l, int index) {
                    const int n = work->n;
                    switch (l.lightClass) {
                        case OR_LIGHT_AMBIENT:
                            notice("direct:ambient", "Integrator \"direct\" skips ambient lights\n");
                            return;
                        case OR_LIGHT_CONE:
                            notice("direct:cone:" + std::to_string(l.key), std::string("Integrator \"direct\": light \"") + (l.kindName != nullptr ? l.kindName : "") + "\" is a solar cone and is not sampled\n");
                            return;
                        case OR_LIGHT_DELTA_POSITION:
                        case OR_LIGHT_DELTA_DIRECTION:
                        case OR_LIGHT_AREA:
                        case OR_LIGHT_INFINITE:
                            break;
                        default: // OR_LIGHT_NOT_WIRED_CLASS: the rsl2 slot, or a kind whose prepare failed
                            notice("direct:rsl2:" + std::to_string(l.key), std::string("Integrator \"direct\": light kind \"") + (l.kindName != nullptr ? l.kindName : "") + "\" is not wired and is skipped\n");
                            return;
                    }
                    const bool deltaLight = l.lightClass == OR_LIGHT_DELTA_POSITION || l.lightClass == OR_LIGHT_DELTA_DIRECTION;
                    const bool companion = !deltaLight && l.hasEvalDirect != 0;
                    if (!deltaLight && !companion)
                        notice(std::string("direct:no-evaldirect:") + (l.kindName != nullptr ? l.kindName : ""),
                               std::string("Integrator \"direct\": light kind \"") + (l.kindName != nullptr ? l.kindName : "") + "\" is sampled without MIS\n");
                    const int samples = deltaLight ? 1 : lightSamples;

                    std::vector<float> u((size_t)n * 3, 0.0f), wiB((size_t)n * 3, 0.0f);
                    std::vector<char> hasB((size_t)n, 0);
                    std::vector<float> pB((size_t)n, 0.0f);
                    std::vector<float> fB((size_t)n * 3, 0.0f);
                    std::vector<char> deltaB((size_t)n, 0);
                    for (int j = 0; j < samples; ++j) {
                        // ---- the light strategy ----
                        if (!deltaLight)
                            for (int i = 0; i < n; ++i)
                                if (points[(size_t)i].valid)
                                    draw(work->keys[i], sampling::kLightDirectSite, openrender::shading::lightkeys::lightKey32(l.key), (uint32_t)samples, (uint32_t)j, 2, &u[2 * (size_t)i]);
                        {
                            AnswerStore store(n);
                            OrTransportDirectAnswer &a = store.a;
                            if (sv->sampleLight(call, &ref, &lightList, index, u.data(), &a) == OR_STATUS_OK) {
                                const std::vector<OrVisibilityResult> vis = visibility(a);
                                for (int i = 0; i < n; ++i) {
                                    Point &p = points[(size_t)i];
                                    if (!p.valid)
                                        continue;
                                    for (int e = a.first[i]; e < a.first[i] + a.count[i]; ++e) {
                                        Term t;
                                        if (!decode(a, e, t))
                                            continue;
                                        float f[3], pb = 0.0f;
                                        if (!evaluate(p, t.wi, t.nonDiffuse, t.nonSpecular, f, t.delta ? nullptr : &pb))
                                            continue;
                                        const float cosI = std::fabs(dot3(t.wi, p.N));
                                        if (t.delta)
                                            add(p, t, vis[(size_t)e], f, 1.0f, cosI, 1.0f, 1);
                                        else {
                                            const float w = companion ? mis::weights(t.pL, false, pb, false).light : 1.0f;
                                            add(p, t, vis[(size_t)e], f, w, cosI, t.pL, samples);
                                        }
                                    }
                                }
                            }
                        }
                        if (!companion)
                            continue;

                        // ---- the BSDF strategy: a sample of the BSDF, asked of the light ----
                        bool any = false;
                        for (int i = 0; i < n; ++i) {
                            hasB[(size_t)i] = 0;
                            deltaB[(size_t)i] = 0;
                            const Point &p = points[(size_t)i];
                            std::memcpy(&wiB[3 * (size_t)i], p.valid ? p.N : points[0].N, 3 * sizeof(float));
                            if (!p.valid)
                                continue;
                            float us[3];
                            draw(work->keys[i], sampling::kDirectBsdfSite, (uint32_t)index, (uint32_t)samples, (uint32_t)j, 3, us);
                            const OrBsdfQuery q = query(p, p.N, OR_BSDF_ALL);
                            OrBsdfSample s;
                            std::memset(&s, 0, sizeof(s));
                            if (sv->bsdf->sample(p.bsdf, &q, us[0], us[1], us[2], &s) != OR_STATUS_OK)
                                continue;
                            if ((s.flags & (OR_BSDF_FAILED | OR_BSDF_NOT_SCATTERER)) != 0 || !(s.pdfForward > 0.0f) || !std::isfinite(s.pdfForward) || !finite3(s.wi))
                                continue;
                            // a delta lobe is never found by light sampling (a sampled direction hits a delta direction with probability 0), so the BSDF strategy is its only one:
                            // weight 1, with the sample's own f (the lobe's reflectance over |cos|, evaluate() reports 0 for a delta direction) and its own density (the lobe pick)
                            const bool delta = (s.flags & OR_BSDF_DELTA) != 0;
                            if (delta && !finite3(s.f))
                                continue;
                            deltaB[(size_t)i] = delta ? 1 : 0;
                            if (delta)
                                std::memcpy(&fB[3 * (size_t)i], s.f, 3 * sizeof(float));
                            hasB[(size_t)i] = 1;
                            pB[(size_t)i] = s.pdfForward;
                            std::memcpy(&wiB[3 * (size_t)i], s.wi, 3 * sizeof(float));
                            any = true;
                        }
                        if (!any)
                            continue;
                        AnswerStore store(n);
                        OrTransportDirectAnswer &a = store.a;
                        if (sv->evalLight(call, &ref, &lightList, index, wiB.data(), &a) != OR_STATUS_OK)
                            continue;
                        const std::vector<OrVisibilityResult> vis = visibility(a);
                        for (int i = 0; i < n; ++i) {
                            if (!hasB[(size_t)i])
                                continue;
                            Point &p = points[(size_t)i];
                            for (int e = a.first[i]; e < a.first[i] + a.count[i]; ++e) {
                                Term t;
                                if (!decode(a, e, t) || t.delta)
                                    continue;
                                float f[3];
                                const bool deltaLobe = deltaB[(size_t)i] != 0;
                                if (deltaLobe) {
                                    // a delta lobe is a specular one: the light's __nonspecular scales it (FR-014)
                                    const float ns = std::isfinite(t.nonSpecular) ? std::min(std::max(t.nonSpecular, 0.0f), 1.0f) : 0.0f;
                                    for (int k = 0; k < 3; ++k)
                                        f[k] = (1.0f - ns) * fB[3 * (size_t)i + (size_t)k];
                                }
                                else if (!evaluate(p, &wiB[3 * (size_t)i], t.nonDiffuse, t.nonSpecular, f, nullptr))
                                    continue;
                                const float cosI = std::fabs(dot3(&wiB[3 * (size_t)i], p.N));
                                const float w = mis::weights(t.pL, false, pB[(size_t)i], deltaLobe).bsdf;
                                add(p, t, vis[(size_t)e], f, w, cosI, pB[(size_t)i], samples);
                            }
                        }
                    }
                }
        };

        // One render call. The scope, when the work asks for it, is open for the whole call.
        OrStatus estimate(const SDirectInstance &self, const OrTransportHost &host, const OrRenderWork &work) {
            const OrTransportServices *sv = host.services;
            const int n = work.n;
            Scratch scratch;
            Estimator est;
            est.sv = sv;
            est.call = host.call;
            est.work = &work;
            est.lightSamples = self.lightSamples;
            std::memset(&est.ref, 0, sizeof(est.ref));
            est.points.assign((size_t)n, Point());

            std::vector<float> emission((size_t)n * 3, 0.0f), holdout((size_t)n, 0.0f);
            bool deltaLobeNoticed = false, partialHoldoutNoticed = false;
            for (int i = 0; i < n; ++i) {
                Point &p = est.points[(size_t)i];
                const OrClosureNode *tree = work.trees[i];
                if (tree == nullptr)
                    continue;
                float I[3];
                if (!normalize3(work.I + 3 * i, I) || !normalize3(work.Ng + 3 * i, p.N))
                    continue;
                for (int k = 0; k < 3; ++k)
                    p.wo[k] = -I[k];
                sv->treeEmission(tree, &emission[3 * (size_t)i]);
                if (!finite3(&emission[3 * (size_t)i]))
                    std::memset(&emission[3 * (size_t)i], 0, 3 * sizeof(float));
                const float h = sv->treeHoldout(tree);
                holdout[(size_t)i] = std::isfinite(h) ? std::min(std::max(h, 0.0f), 1.0f) : 0.0f;
                if (holdout[(size_t)i] > 0.0f && holdout[(size_t)i] < 1.0f && !partialHoldoutNoticed) {
                    partialHoldoutNoticed = true;
                    est.notice("direct:partial-holdout", "Integrator \"direct\": a partial holdout scales the radiance only\n");
                }
                OrShadingFrame frame;
                std::memcpy(frame.N, p.N, sizeof(frame.N));
                tangentOf(p.N, frame.dPdu);
                std::memcpy(frame.I, I, sizeof(frame.I));
                OrBsdf *bsdf = nullptr;
                if (sv->bsdf->prepare(tree, &frame, scratch.allocator(), &bsdf) != OR_STATUS_OK || bsdf == nullptr)
                    continue;
                p.bsdf = bsdf;
                p.valid = true;
                // a delta lobe shows emitters only: the one notice of the frame
                if (!deltaLobeNoticed) {
                    OrBsdfEval e;
                    std::memset(&e, 0, sizeof(e));
                    const OrBsdfQuery q = est.query(p, p.wo, OR_BSDF_ALL);
                    if (sv->bsdf->evaluate(bsdf, &q, &e) == OR_STATUS_OK && (e.flags & OR_BSDF_HAS_DELTA) != 0) {
                        deltaLobeNoticed = true;
                        est.notice("direct:delta-lobe", "Integrator \"direct\": a Bxdf has a delta lobe; it shows emitters only\n");
                    }
                }
                for (int k = 0; k < 3; ++k)
                    p.Lo[k] = emission[3 * (size_t)i + (size_t)k];
            }

            bool anyValid = false;
            for (const Point &p : est.points)
                anyValid = anyValid || p.valid;
            if (anyValid) {
                // the reference batch is the caller's: the work's own points, the geometric normal as the shading normal, wo = -I (the hemisphere about Ns)
                est.refWo.assign((size_t)n * 3, 0.0f);
                for (int i = 0; i < n; ++i)
                    std::memcpy(&est.refWo[3 * (size_t)i], est.points[(size_t)i].wo, 3 * sizeof(float));
                est.ref.n = n;
                est.ref.P = work.P;
                est.ref.Ns = work.Ng;
                est.ref.Ng = work.Ng;
                est.ref.wo = est.refWo.data();
                est.ref.cosAngle = nullptr;
                est.ref.time = work.time;
                est.lightStore.assign(32, OrTransportLight());
                std::memset(&est.lightList, 0, sizeof(est.lightList));
                est.lightList.capacity = (int32_t)est.lightStore.size();
                est.lightList.lights = est.lightStore.data();
                if (sv->eligibleLights(host.call, &est.ref, 0, &est.lightList) != OR_STATUS_OK)
                    return OR_STATUS_ERROR;
                if (est.lightList.numLights > est.lightList.capacity) {
                    est.lightStore.assign((size_t)est.lightList.numLights, OrTransportLight());
                    est.lightList.capacity = (int32_t)est.lightStore.size();
                    est.lightList.lights = est.lightStore.data();
                    if (sv->eligibleLights(host.call, &est.ref, 0, &est.lightList) != OR_STATUS_OK)
                        return OR_STATUS_ERROR;
                }
                const int count = std::min(est.lightList.numLights, est.lightList.capacity);
                for (int li = 0; li < count; ++li)
                    est.light(est.lightStore[(size_t)li], li);
            }

            // radiance = Oi * (1 - holdout) * Lo, opacity = Oi: premultiplied (FR-015)
            std::vector<float> radiance((size_t)n * 3, 0.0f), opacity((size_t)n * 3, 0.0f);
            for (int i = 0; i < n; ++i)
                for (int k = 0; k < 3; ++k) {
                    const float os = work.Os[3 * i + k];
                    opacity[3 * (size_t)i + (size_t)k] = std::isfinite(os) ? os : 0.0f;
                    const float r = os * (1.0f - holdout[(size_t)i]) * est.points[(size_t)i].Lo[k];
                    radiance[3 * (size_t)i + (size_t)k] = std::isfinite(r) && r > 0.0f ? r : 0.0f;
                }
            work.film->writeSamples(work.film->context, 0, n, radiance.data(), opacity.data());
            return OR_STATUS_OK;
        }

        // Closes the scope the work opened, on every exit
        class ScopeGuard {
            public:
                ScopeGuard(const OrTransportHost &host, const OrRenderWork &work) : host_(host), status_(OR_STATUS_OK), open_(false) {
                    if (work.scope == OR_WORK_OPEN_SCOPE) {
                        status_ = host.services->openSamplePoints(host.call, &work);
                        open_ = status_ == OR_STATUS_OK;
                    }
                }
                ~ScopeGuard() {
                    if (open_)
                        host_.services->closeSamplePoints(host_.call);
                }
                ScopeGuard(const ScopeGuard &) = delete;
                ScopeGuard &operator=(const ScopeGuard &) = delete;
                OrStatus status() const { return status_; }

            private:
                const OrTransportHost &host_;
                OrStatus status_;
                bool open_;
        };

    } // namespace direct

    bool workIsUsable(const OrRenderWork *w) {
        return w != nullptr && w->structSize >= sizeof(OrRenderWork) && w->n >= 1 && w->P != nullptr && w->Ng != nullptr && w->I != nullptr && w->time != nullptr && w->keys != nullptr &&
               w->trees != nullptr && w->Os != nullptr && w->film != nullptr && w->film->writeSamples != nullptr;
    }

    bool servicesAreUsable(const OrTransportHost *h) {
        const OrTransportServices *s = h != nullptr ? h->services : nullptr;
        return s != nullptr && s->structSize >= sizeof(OrTransportServices) && s->openSamplePoints != nullptr && s->closeSamplePoints != nullptr &&
               s->eligibleLights != nullptr && s->sampleLight != nullptr && s->evalLight != nullptr && s->visibility != nullptr && s->bsdf != nullptr && s->treeEmission != nullptr &&
               s->treeHoldout != nullptr && s->draw != nullptr && s->notice != nullptr;
    }

    OrStatus directRender(OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work) {
        renderCalls.fetch_add(1, std::memory_order_relaxed);
        if (instance == nullptr || !servicesAreUsable(host) || !workIsUsable(work))
            return OR_STATUS_BAD_ARGUMENT;
        const direct::ScopeGuard scope(*host, *work);
        if (scope.status() != OR_STATUS_OK)
            return scope.status();
        return direct::estimate(*reinterpret_cast<const SDirectInstance *>(instance), *host, *work);
    }

    const OrCapability kRequired[] = {
        {OR_CAP_LIGHT_SAMPLING, OR_CAP_VERSION},
        {OR_CAP_RAY_OCCLUSION, OR_CAP_VERSION},
        {OR_CAP_SURFACE_CLOSURES, OR_CAP_VERSION},
    };

    const OrIntegratorTable kDirect = {
        {sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION},
        "direct",
        nullptr,
        0, // no aliases
        kRequired,
        3,
        nullptr,
        0, // uses nothing else
        directCreate,
        directDestroy,
        directConfigure,
        directPrepare,
        directFinish,
        directRender,
    };

} // namespace

const OrIntegratorTable *orIntegratorTableDirect() {
    return &kDirect;
}

SDirectLifecycleCounts transportDirectLifecycleCounts() {
    return {createCalls.load(std::memory_order_relaxed), configureCalls.load(std::memory_order_relaxed), prepareCalls.load(std::memory_order_relaxed),
            renderCalls.load(std::memory_order_relaxed),    finishCalls.load(std::memory_order_relaxed),    destroyCalls.load(std::memory_order_relaxed)};
}
