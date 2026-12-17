/**
 * Project: openRender
 *
 * File: lightService.cpp
 *
 * Description:
 *   The light service (spec 041, lightService.h). Pure over the registered kinds: the service calls a kind's entry points with the whole batch and keeps the entries of the
 *   points that chose that kind. It draws no random number: selection takes the caller's number (direct) or a keyed draw of the subpath root the caller names (emission,
 *   sampling-keys.md).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "lightService.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "common/algebra.h"
#include "ray.h"
#include "libshader/shading/areaLightControls.h"
#include "libshader/shading/lightCategory.h"
#include "libshader/shading/shaderRefs.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/traceCalls.h"
#include "classicLight.h"
#include "lightKeys.h"
#include "lightRegistry.h"

namespace openrender::shading {

    namespace {

        bool sampleableClass(uint8_t c) {
            return c == OR_LIGHT_DELTA_POSITION || c == OR_LIGHT_DELTA_DIRECTION || c == OR_LIGHT_AREA || c == OR_LIGHT_INFINITE;
        }

        bool isClassicKind(const OrLightKindTable *k) {
            return k != nullptr && (k == classicLightTable() || k == boundAreaLightTable());
        }

        // The output arrays of one kind call, sized for n points with one entry each
        struct DirectScratch {
                std::vector<uint8_t> status, lightClass, measure;
                std::vector<uint32_t> flags;
                std::vector<float> wi, contribution, opacity, distance, pdf, nonDiffuse, nonSpecular;
                std::vector<OrLightPoint> point;
                std::vector<int> ordinal, category, first, count;
                OrDirectSamples s;
                explicit DirectScratch(int n) {
                    const size_t k = (size_t)std::max(n, 0);
                    status.assign(k, OR_LIGHT_STATUS_UNSUPPORTED);
                    lightClass.assign(k, OR_LIGHT_NOT_WIRED_CLASS);
                    measure.assign(k, OR_LIGHT_MEASURE_NONE);
                    flags.assign(k, 0);
                    wi.assign(3 * k, 0.0f);
                    contribution.assign(3 * k, 0.0f);
                    opacity.assign(3 * k, 1.0f);
                    distance.assign(k, 0.0f);
                    pdf.assign(k, 0.0f);
                    nonDiffuse.assign(k, 0.0f);
                    nonSpecular.assign(k, 0.0f);
                    point.assign(k, OrLightPoint{});
                    ordinal.assign(k, 0);
                    category.assign(k, 0);
                    first.assign(k, -1);
                    count.assign(k, 0);
                    std::memset(&s, 0, sizeof(s));
                    s.status = status.data();
                    s.lightClass = lightClass.data();
                    s.measure = measure.data();
                    s.flags = flags.data();
                    s.wi = wi.data();
                    s.contribution = contribution.data();
                    s.opacity = opacity.data();
                    s.distance = distance.data();
                    s.pdf = pdf.data();
                    s.point = point.data();
                    s.ordinal = ordinal.data();
                    s.category = category.data();
                    s.nonDiffuse = nonDiffuse.data();
                    s.nonSpecular = nonSpecular.data();
                    s.first = first.data();
                    s.count = count.data();
                    s.capacity = (int)k;
                }
        };

        // 64-bit FNV-1a over a batch's inputs to a classic run: n, then the bytes of P, Ns, cosAngle and time, a NULL Ns, cosAngle or time as a buffer of zeros (what the run uses)
        uint64_t fingerprintOf(const OrLightRefBatch &ref) {
            uint64_t h = 1469598103934665603ull;
            auto mixBytes = [&](const void *data, size_t bytes) {
                const unsigned char *b = static_cast<const unsigned char *>(data);
                for (size_t i = 0; i < bytes; ++i) {
                    h ^= b[i];
                    h *= 1099511628211ull;
                }
            };
            const int n = std::max(ref.n, 0);
            const std::vector<float> zeros(3 * (size_t)n, 0.0f);
            mixBytes(&ref.n, sizeof(ref.n));
            if (ref.P != nullptr)
                mixBytes(ref.P, 3 * (size_t)n * sizeof(float));
            mixBytes(ref.Ns != nullptr ? ref.Ns : zeros.data(), 3 * (size_t)n * sizeof(float));
            mixBytes(ref.cosAngle != nullptr ? ref.cosAngle : zeros.data(), (size_t)n * sizeof(float));
            mixBytes(ref.time != nullptr ? ref.time : zeros.data(), (size_t)n * sizeof(float));
            return h;
        }


        // n points and `entries` entries (the per-entry arrays); the points' first and count are the caller's (one entry each by default)
        void sizeAnswerEntries(OrDirectAnswer &a, int n, size_t k) {
            const size_t np = (size_t)std::max(n, 0);
            a.numPoints = n;
            a.first.assign(np, 0);
            a.count.assign(np, 0);
            a.status.assign(k, OR_LIGHT_STATUS_NO_SAMPLE);
            a.lightClass.assign(k, OR_LIGHT_NOT_WIRED_CLASS);
            a.measure.assign(k, OR_LIGHT_MEASURE_NONE);
            a.flags.assign(k, 0);
            a.light.assign(k, OrLightHandle{});
            a.wi.assign(3 * k, 0.0f);
            a.contribution.assign(3 * k, 0.0f);
            a.opacity.assign(3 * k, 1.0f);
            a.distance.assign(k, 0.0f);
            a.pdf.assign(k, 0.0f);
            a.pdfSelect.assign(k, 0.0f);
            a.point.assign(k, OrLightPoint{});
            a.ordinal.assign(k, 0);
            a.category.assign(k, 0);
            a.nonDiffuse.assign(k, 0.0f);
            a.nonSpecular.assign(k, 0.0f);
        }

        void sizeAnswer(OrDirectAnswer &a, int n) {
            const size_t k = (size_t)std::max(n, 0);
            sizeAnswerEntries(a, n, k);
            for (size_t p = 0; p < k; ++p) {
                a.first[p] = (int)p;
                a.count[p] = 1;
            }
        }

        // entry q of the answer: the ClassicEntry of the run, with its handle, ordinal and the selection probability
        void putClassicEntry(OrDirectAnswer &a, size_t q, const ClassicEntry &e, int ordinal, const OrLightHandle &h, float pdfSelect) {
            a.status[q] = e.status;
            a.lightClass[q] = e.lightClass;
            a.measure[q] = e.measure;
            a.flags[q] = e.flags;
            a.light[q] = h;
            for (int k = 0; k < 3; ++k) {
                a.wi[3 * q + k] = e.wi[k];
                a.contribution[3 * q + k] = e.contribution[k];
                a.opacity[3 * q + k] = e.opacity[k];
            }
            a.distance[q] = e.distance;
            a.pdf[q] = e.pdf;
            a.pdfSelect[q] = pdfSelect;
            a.point[q] = e.point;
            a.ordinal[q] = ordinal;
            a.category[q] = e.category;
            a.nonDiffuse[q] = e.nonDiffuse;
            a.nonSpecular[q] = e.nonSpecular;
        }

        // The entry of point p of the answer: what the scratch holds for it, or a NO_SAMPLE if the kind wrote no single entry
        void copyEntry(OrDirectAnswer &a, int p, const DirectScratch &s, const OrLightHandle &h, float pdfSelect) {
            const size_t q = (size_t)p;
            a.light[q] = h;
            a.pdfSelect[q] = pdfSelect;
            if (s.count[q] != 1 || s.first[q] < 0 || s.first[q] >= s.s.capacity) {
                a.status[q] = OR_LIGHT_STATUS_NO_SAMPLE;
                a.measure[q] = OR_LIGHT_MEASURE_NONE;
                return;
            }
            const size_t e = (size_t)s.first[q];
            a.status[q] = s.status[e];
            a.lightClass[q] = s.lightClass[e];
            a.measure[q] = s.measure[e];
            a.flags[q] = s.flags[e];
            for (int k = 0; k < 3; ++k) {
                a.wi[3 * q + k] = s.wi[3 * e + k];
                a.contribution[3 * q + k] = s.contribution[3 * e + k];
                a.opacity[3 * q + k] = s.opacity[3 * e + k];
            }
            a.distance[q] = s.distance[e];
            a.pdf[q] = s.pdf[e];
            a.point[q] = s.point[e];
            a.ordinal[q] = s.ordinal[e];
            a.category[q] = s.category[e];
            a.nonDiffuse[q] = s.nonDiffuse[e];
            a.nonSpecular[q] = s.nonSpecular[e];
        }

        // A status with nothing else: no sample, zero contribution, no density (light-abi.md rule 3)
        void setStatus(OrDirectAnswer &a, int p, uint8_t status, uint8_t lightClass, const OrLightHandle &h, float pdfSelect) {
            const size_t q = (size_t)p;
            a.status[q] = status;
            a.lightClass[q] = lightClass;
            a.measure[q] = OR_LIGHT_MEASURE_NONE;
            a.light[q] = h;
            a.pdfSelect[q] = pdfSelect;
            a.pdf[q] = 0.0f;
        }

    } // namespace

    CLightService::~CLightService() {
        for (auto &kv : classicWrappers_)
            classicLightTable()->destroy(kv.second);
        for (auto &kv : boundWrappers_)
            boundAreaLightTable()->destroy(kv.second);
    }

    OrLightHost *CLightService::hostOf() { return reinterpret_cast<OrLightHost *>(&owner_); }

    OrLightInstance *CLightService::boundWrapper(CShaderInstance *light) {
        auto it = boundWrappers_.find(light);
        if (it != boundWrappers_.end())
            return it->second;
        OrLightInstance *w = makeBoundAreaInstance(light);
        if (w != nullptr)
            boundWrappers_[light] = w;
        return w;
    }

    OrLightInstance *CLightService::classicWrapper(CShaderInstance *light) {
        auto it = classicWrappers_.find(light);
        if (it != classicWrappers_.end())
            return it->second;
        OrLightInstance *w = makeClassicInstance(light);
        if (w != nullptr)
            classicWrappers_[light] = w;
        return w;
    }

    bool CLightService::noState() const {
        return owner_.currentShadingState == nullptr || owner_.currentShadingState->currentAttributes == nullptr;
    }

    std::optional<OrLightRefBatch> CLightService::referenceFromState(float angle) {
        if (noState())
            return std::nullopt;
        const CShadingState *ss = owner_.currentShadingState;
        const size_t n = (size_t)std::max(ss->numVertices, 0);
        refCos_.assign(n, std::cos(angle));
        OrLightRefBatch ref;
        std::memset(&ref, 0, sizeof(ref));
        ref.n = ss->numVertices;
        // P and N are the state's own (VARIABLE_P, VARIABLE_N), valid before any light has run: Ps and Ns are written only by iterateLights()
        ref.P = ss->varying[VARIABLE_P];
        ref.Ns = ss->varying[VARIABLE_N];
        ref.cosAngle = refCos_.data();
        // the shutter FRACTIONS (GitHub #278), not varying[VARIABLE_TIME], which complete() has range-corrected to the shutter interval; a state that has none
        // (nothing completed it) is shaded at the shutter-open time, fraction 0
        if (ss->shutterFraction != nullptr)
            ref.time = ss->shutterFraction;
        else {
            refTime_.assign(n, 0.0f);
            ref.time = refTime_.data();
        }
        return ref;
    }

    EligibleLights CLightService::eligibleLights(const OrLightRefBatch &ref, int category) {
        EligibleLights out;
        // the current attributes' lights, in RIB order, filtered by the category with the rule iterateLights applies. A light without SHADERFLAGS_NONAMBIENT is AMBIENT, decided from the
        // flags (never run). A classic light is run ONCE here over `ref` (classic-adapter.md: the entries it leaves decide its class, and sampleLight answers from the same run, so the
        // light's draws are the ones illuminance's run makes); a light bound by AreaLightSource is not classic (Phase 9: not wired here yet)
        if (!noState()) {
            for (const CActiveLight *l = owner_.currentShadingState->currentAttributes->lightSources; l != nullptr; l = l->next) {
                CShaderInstance *inst = lightInstanceOf(*l);
                if (inst == nullptr || !libshader::lightMatchesCategory(inst, category))
                    continue;
                EligibleLight e;
                e.handle = OrLightHandle{(int)out.lights.size(), classicLightTable()};
                e.key = inst->instanceKey;
                e.seam = false;
                AreaLightInfo areaInfo;
                if ((inst->flags & SHADERFLAGS_NONAMBIENT) != 0 && owner_.areaLightSampler() != nullptr)
                    areaInfo = owner_.areaLightSampler()->areaLight(owner_, inst);
                if (areaInfo.bound) {
                    // a light made by AreaLightSource (Phase 9): the receiver among its own emitters does not see it, nor a receiver whose controls say off, nor a light with no emitting
                    // area; the others are `boundarea`, class AREA. (Spec 057's one-time report was made by the first areaLight() call: it is not repeated per call.)
                    const CAttributes *receiver = owner_.currentShadingState->currentAttributes;
                    const AreaLightControls controls = resolveAreaLightControls(receiver->areaLightSamples, static_cast<AreaLightMode>(static_cast<uint8_t>(receiver->areaLightMode)), areaInfo);
                    if (receiver->areaLight == static_cast<const CShaderGroupRefTarget *>(inst) || controls.mode == AreaLightMode::Off || !(areaInfo.totalArea > 0.0) || controls.samples <= 0)
                        continue;
                    e.handle = OrLightHandle{(int)out.lights.size(), boundAreaLightTable()};
                    e.lightClass = (uint8_t)OR_LIGHT_AREA;
                    e.instance = boundWrapper(inst);
                }
                else if ((inst->flags & SHADERFLAGS_NONAMBIENT) == 0) {
                    e.lightClass = (uint8_t)OR_LIGHT_AMBIENT;
                    e.instance = classicWrapper(inst);
                    auto run = std::make_shared<ClassicRun>();
                    run->available = true;
                    run->ambient = true;
                    run->n = ref.n;
                    run->lightClass = OR_LIGHT_AMBIENT;
                    e.run = run;
                    out.fingerprinted = true;
                }
                else {
                    e.instance = classicWrapper(inst);
                    auto run = std::make_shared<ClassicRun>(runClassic(owner_, e.instance, ref));
                    e.lightClass = run->available ? run->lightClass : (uint8_t)OR_LIGHT_NOT_WIRED_CLASS;
                    e.run = run;
                    out.fingerprinted = true;
                }
                out.lights.push_back(e);
            }
            if (out.fingerprinted)
                out.fingerprint = fingerprintOf(ref);
        }
        // the frame's seam lights, after them, at every reference point
        const LightFrame *frame = owner_.lightFrame();
        if (frame != nullptr) {
            const int n = std::max(ref.n, 1);
            std::vector<float> P(3 * (size_t)n, 0.0f), Ns(3 * (size_t)n, 0.0f), time((size_t)n, 0.0f);
            OrLightRefBatch probe = ref;
            if (ref.n < 1) { // classify wants at least one point
                probe.n = 1;
                probe.P = P.data();
                probe.Ns = Ns.data();
                probe.time = time.data();
                probe.Ng = probe.wo = nullptr;
                probe.cosAngle = nullptr;
            }
            std::vector<uint8_t> cls((size_t)n);
            for (int i = 0; i < frame->numSeamLights; ++i) {
                const SeamLight &s = frame->seamLights[i];
                EligibleLight e;
                e.handle = OrLightHandle{(int)out.lights.size(), s.kind};
                e.key = s.key;
                e.seam = true;
                e.instance = s.instance;
                if (s.kind == nullptr || s.instance == nullptr)
                    e.lightClass = OR_LIGHT_NOT_WIRED_CLASS;
                else {
                    std::fill(cls.begin(), cls.end(), (uint8_t)OR_LIGHT_NOT_WIRED_CLASS);
                    s.kind->classify(s.instance, hostOf(), &probe, cls.data());
                    e.lightClass = cls[0];
                }
                out.lights.push_back(e);
            }
        }
        return out;
    }

    void CLightService::selectLight(const OrLightRefBatch &ref, const EligibleLights &el, const float *u, const float *weights, OrLightHandle *light, float *pdfSelect) {
        const int total = (int)el.lights.size();
        std::vector<int> sampleable;
        for (int i = 0; i < total; ++i)
            if (sampleableClass(el.lights[(size_t)i].lightClass))
                sampleable.push_back(i);
        const int m = (int)sampleable.size();
        double sum = 0.0;
        if (weights != nullptr)
            for (int i : sampleable)
                if (weights[i] > 0.0f)
                    sum += (double)weights[i];
        for (int p = 0; p < ref.n; ++p) {
            light[p] = OrLightHandle{};
            pdfSelect[p] = 0.0f;
            const double up = std::isfinite(u[p]) ? (double)u[p] : 0.0;
            if (weights == nullptr) {
                if (m == 0)
                    continue;
                const int k = std::clamp((int)std::floor(up * m), 0, m - 1);
                const EligibleLight &e = el.lights[(size_t)sampleable[(size_t)k]];
                light[p] = e.handle;
                pdfSelect[p] = (float)(1.0 / (double)m);
            }
            else {
                if (!(sum > 0.0))
                    continue;
                const double target = std::clamp(up, 0.0, 1.0) * sum;
                double cum = 0.0;
                int chosen = -1, lastPositive = -1;
                for (int i : sampleable) {
                    const double w = weights[i] > 0.0f ? (double)weights[i] : 0.0;
                    if (w <= 0.0)
                        continue;
                    lastPositive = i;
                    cum += w;
                    if (target < cum) {
                        chosen = i;
                        break;
                    }
                }
                if (chosen < 0)
                    chosen = lastPositive; // u = 1 (or rounding): the last light with a weight
                light[p] = el.lights[(size_t)chosen].handle;
                pdfSelect[p] = (float)((double)weights[chosen] / sum);
            }
        }
    }

    namespace {

        // One light, the whole batch: what the kind (or the service, for a state the kind cannot answer in) writes for every point, into a scratch
        void runDirect(OrLightHost *host, const bool noState, const OrLightRefBatch &ref, const EligibleLight &light, const float *u, int uStride, DirectScratch &s) {
            const OrLightKindTable *kind = light.handle.kind;
            std::vector<float> u2((size_t)ref.n * 2);
            for (int p = 0; p < ref.n; ++p) {
                u2[2 * (size_t)p] = u[uStride * p];
                u2[2 * (size_t)p + 1] = u[uStride * p + 1];
            }
            auto fill = [&](uint8_t status, uint8_t cls) {
                for (int p = 0; p < ref.n; ++p) {
                    s.status[(size_t)p] = status;
                    s.lightClass[(size_t)p] = cls;
                    s.measure[(size_t)p] = OR_LIGHT_MEASURE_NONE;
                    s.first[(size_t)p] = p;
                    s.count[(size_t)p] = 1;
                }
            };
            if (kind == nullptr) {
                fill(OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_NOT_WIRED_CLASS);
                return;
            }
            if (isClassicKind(kind)) { // these kinds run over the current shading state
                if (noState) {
                    fill(OR_LIGHT_STATUS_UNAVAILABLE, light.lightClass);
                    return;
                }
                kind->sampleDirect(light.instance, host, &ref, u2.data(), &s.s);
                return;
            }
            if (light.instance == nullptr) { // the slot exists and nothing is behind it (rsl2)
                fill(OR_LIGHT_STATUS_NOT_WIRED, OR_LIGHT_NOT_WIRED_CLASS);
                return;
            }
            if (light.lightClass == OR_LIGHT_AMBIENT || light.lightClass == OR_LIGHT_CONE) {
                fill(OR_LIGHT_STATUS_UNSUPPORTED, light.lightClass);
                return;
            }
            if (light.lightClass == OR_LIGHT_NOT_WIRED_CLASS) { // a kind whose prepare failed: never evaluated (light-abi.md rule 7)
                fill(OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS);
                return;
            }
            kind->sampleDirect(light.instance, host, &ref, u2.data(), &s.s);
        }

    } // namespace

    // The answer of a classic light (classic-adapter.md "Samples of a classic light"): one entry per execution of its illuminate or solar construct, at every point, in execution
    // order (`ordinal`); nothing but the status where the batch is not the state's or there is no state (UNAVAILABLE); one NO_SAMPLE of class AMBIENT for an ambient light, which is
    // never run; and no entry at all for a light whose constructs culled every point. The run is the one eligibleLights made (a seam light of the classic kind runs here).
    OrDirectAnswer CLightService::classicAnswer(const OrLightRefBatch &ref, const EligibleLight &light) {
        OrDirectAnswer a;
        std::shared_ptr<const ClassicRun> run = light.run;
        if (!run && light.instance != nullptr && !noState())
            run = std::make_shared<ClassicRun>(runClassic(owner_, light.instance, ref));
        if (noState() || !run || !run->available || run->n != ref.n) {
            sizeAnswer(a, ref.n);
            for (int p = 0; p < ref.n; ++p) {
                setStatus(a, p, OR_LIGHT_STATUS_UNAVAILABLE, light.lightClass, light.handle, 1.0f);
            }
            return a;
        }
        if (run->ambient) {
            sizeAnswer(a, ref.n);
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_AMBIENT, light.handle, 1.0f);
            return a;
        }
        const size_t num = (size_t)run->numEntries, n = (size_t)std::max(ref.n, 0);
        sizeAnswerEntries(a, ref.n, n * num);
        for (size_t p = 0; p < n; ++p) {
            a.first[p] = (int)(p * num);
            a.count[p] = (int)num;
            for (size_t j = 0; j < num; ++j)
                putClassicEntry(a, p * num + j, run->at((int)j, (int)p), (int)j, light.handle, 1.0f);
        }
        return a;
    }

    OrDirectAnswer CLightService::sampleLightImpl(const OrLightRefBatch &ref, const EligibleLights &el, OrLightHandle handle, const float *u) {
        OrDirectAnswer a;
        sizeAnswer(a, ref.n);
        if (handle.kind == nullptr || handle.index < 0 || handle.index >= (int)el.lights.size()) {
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_NOT_WIRED_CLASS, OrLightHandle{}, 0.0f);
            return a;
        }
        if (el.fingerprinted && fingerprintOf(ref) != el.fingerprint) { // another batch than the list was made for
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS, handle, 1.0f);
            return a;
        }
        const EligibleLight &light = el.lights[(size_t)handle.index];
        if (light.handle.kind == classicLightTable())
            return classicAnswer(ref, light);
        DirectScratch s(ref.n);
        runDirect(hostOf(), noState(), ref, light, u, 2, s);
        for (int p = 0; p < ref.n; ++p)
            copyEntry(a, p, s, light.handle, 1.0f);
        return a;
    }

    OrDirectAnswer CLightService::sampleDirectImpl(const OrLightRefBatch &ref, const EligibleLights &el, const float *u, const float *weights) {
        OrDirectAnswer a;
        sizeAnswer(a, ref.n);
        if (el.fingerprinted && fingerprintOf(ref) != el.fingerprint) { // another batch than the list was made for: nothing is sampled from it
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS, OrLightHandle{}, 0.0f);
            return a;
        }
        std::vector<OrLightHandle> chosen((size_t)ref.n);
        std::vector<float> ps((size_t)ref.n), us((size_t)ref.n);
        for (int p = 0; p < ref.n; ++p)
            us[(size_t)p] = u[3 * p + 2];
        selectLight(ref, el, us.data(), weights, chosen.data(), ps.data());
        std::vector<bool> done((size_t)ref.n, false);
        for (int p = 0; p < ref.n; ++p) {
            if (chosen[(size_t)p].kind == nullptr) { // nothing sampleable, or every weight 0
                setStatus(a, p, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_NOT_WIRED_CLASS, OrLightHandle{}, 0.0f);
                done[(size_t)p] = true;
            }
        }
        const bool none = noState();
        for (int p = 0; p < ref.n; ++p) {
            if (done[(size_t)p])
                continue;
            const int idx = chosen[(size_t)p].index;
            if (chosen[(size_t)p].kind == classicLightTable()) {
                // a classic light: one of its entries per point, chosen by u[0] (1 / numEntries each, folded into pdfSelect so contribution / pdfSelect stays unbiased)
                const EligibleLight &cl = el.lights[(size_t)idx];
                const OrDirectAnswer whole = classicAnswer(ref, cl);
                for (int q = p; q < ref.n; ++q)
                    if (!done[(size_t)q] && chosen[(size_t)q].index == idx) {
                        done[(size_t)q] = true;
                        const int num = whole.count[(size_t)q];
                        const size_t base = (size_t)whole.first[(size_t)q];
                        if (num <= 0) { // every construct culled this point: nothing to sample
                            setStatus(a, q, OR_LIGHT_STATUS_NO_SAMPLE, cl.lightClass, chosen[(size_t)q], ps[(size_t)q]);
                            continue;
                        }
                        const float u0 = std::isfinite(u[3 * q]) ? u[3 * q] : 0.0f;
                        const int j = std::clamp((int)std::floor((double)u0 * num), 0, num - 1);
                        const size_t e = base + (size_t)j, t = (size_t)q;
                        a.light[t] = chosen[t];
                        a.pdfSelect[t] = ps[t] / (float)num;
                        a.status[t] = whole.status[e];
                        a.lightClass[t] = whole.lightClass[e];
                        a.measure[t] = whole.measure[e];
                        a.flags[t] = whole.flags[e];
                        for (int k = 0; k < 3; ++k) {
                            a.wi[3 * t + k] = whole.wi[3 * e + k];
                            a.contribution[3 * t + k] = whole.contribution[3 * e + k];
                            a.opacity[3 * t + k] = whole.opacity[3 * e + k];
                        }
                        a.distance[t] = whole.distance[e];
                        a.pdf[t] = whole.pdf[e];
                        a.point[t] = whole.point[e];
                        a.ordinal[t] = whole.ordinal[e];
                        a.category[t] = whole.category[e];
                        a.nonDiffuse[t] = whole.nonDiffuse[e];
                        a.nonSpecular[t] = whole.nonSpecular[e];
                    }
                continue;
            }
            DirectScratch s(ref.n);
            runDirect(hostOf(), none, ref, el.lights[(size_t)idx], u, 3, s);
            for (int q = p; q < ref.n; ++q)
                if (!done[(size_t)q] && chosen[(size_t)q].index == idx) {
                    copyEntry(a, q, s, chosen[(size_t)q], ps[(size_t)q]);
                    done[(size_t)q] = true;
                }
        }
        return a;
    }

    namespace {

        // visibility() needs, per entry, the identity the probe excludes and the light's key: they are taken from the list the answer was made against
        void annotate(OrDirectAnswer &a, const EligibleLights &el) {
            const size_t e = a.status.size();
            a.excludeLight.assign(e, nullptr);
            a.lightKey.assign(e, 0);
            for (size_t i = 0; i < e; ++i) {
                const OrLightHandle &h = a.light[i];
                if (h.kind == nullptr || h.index < 0 || h.index >= (int)el.lights.size())
                    continue;
                const EligibleLight &l = el.lights[(size_t)h.index];
                a.lightKey[i] = l.key;
                if (h.kind == boundAreaLightTable())
                    a.excludeLight[i] = boundAreaShaderOf(l.instance);
                else if (h.kind == meshLightTable())
                    a.excludeLight[i] = meshEmittersOf(l.instance);
            }
        }

    } // namespace

    OrDirectAnswer CLightService::sampleLight(const OrLightRefBatch &ref, const EligibleLights &el, OrLightHandle handle, const float *u) {
        OrDirectAnswer a = sampleLightImpl(ref, el, handle, u);
        annotate(a, el);
        return a;
    }

    OrDirectAnswer CLightService::evalLight(const OrLightRefBatch &ref, const EligibleLights &el, OrLightHandle handle, const float *wi) {
        OrDirectAnswer a;
        sizeAnswer(a, ref.n);
        if (handle.kind == nullptr || handle.index < 0 || handle.index >= (int)el.lights.size()) {
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_NOT_WIRED_CLASS, OrLightHandle{}, 0.0f);
            return a;
        }
        if (el.fingerprinted && fingerprintOf(ref) != el.fingerprint) { // another batch than the list was made for
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS, handle, 1.0f);
            return a;
        }
        const EligibleLight &light = el.lights[(size_t)handle.index];
        const OrLightKindTable *kind = light.handle.kind;
        auto fill = [&](uint8_t status, uint8_t cls) {
            for (int p = 0; p < ref.n; ++p)
                setStatus(a, p, status, cls, light.handle, 1.0f);
        };
        if (!lightKindHasEvalDirect(kind))
            fill(OR_LIGHT_STATUS_UNSUPPORTED, light.lightClass); // a delta kind: it has no density along a direction
        else if (light.instance == nullptr)
            fill(OR_LIGHT_STATUS_NOT_WIRED, OR_LIGHT_NOT_WIRED_CLASS);
        else if (light.lightClass == OR_LIGHT_AMBIENT || light.lightClass == OR_LIGHT_CONE)
            fill(OR_LIGHT_STATUS_UNSUPPORTED, light.lightClass);
        else if (light.lightClass == OR_LIGHT_NOT_WIRED_CLASS)
            fill(OR_LIGHT_STATUS_UNAVAILABLE, OR_LIGHT_NOT_WIRED_CLASS);
        else if (isClassicKind(kind) && noState())
            fill(OR_LIGHT_STATUS_UNAVAILABLE, light.lightClass); // a bound light runs its shader over the current shading state
        else {
            DirectScratch s(ref.n);
            kind->evalDirect(light.instance, hostOf(), &ref, wi, &s.s);
            for (int p = 0; p < ref.n; ++p)
                copyEntry(a, p, s, light.handle, 1.0f);
        }
        annotate(a, el);
        return a;
    }

    OrDirectAnswer CLightService::sampleDirect(const OrLightRefBatch &ref, const EligibleLights &el, const float *u, const float *weights) {
        OrDirectAnswer a = sampleDirectImpl(ref, el, u, weights);
        annotate(a, el);
        return a;
    }

    void CLightService::pdfDirect(const OrLightRefBatch &ref, const EligibleLights &el, const OrLightHandle *light, const OrLightPoint *points, const float *wi, float *pdf,
                                  uint8_t *measure, float *pdfSelect) {
        int m = 0;
        for (const EligibleLight &e : el.lights)
            if (sampleableClass(e.lightClass))
                ++m;
        std::vector<bool> done((size_t)ref.n, false);
        std::vector<float> kp((size_t)ref.n);
        std::vector<uint8_t> km((size_t)ref.n);
        for (int p = 0; p < ref.n; ++p) {
            pdf[p] = 0.0f;
            measure[p] = OR_LIGHT_MEASURE_NONE;
            pdfSelect[p] = 0.0f;
        }
        for (int p = 0; p < ref.n; ++p) {
            if (done[(size_t)p])
                continue;
            const OrLightHandle h = light[p];
            if (h.kind == nullptr || h.index < 0 || h.index >= (int)el.lights.size()) {
                done[(size_t)p] = true;
                continue;
            }
            const EligibleLight &e = el.lights[(size_t)h.index];
            const bool runnable = e.instance != nullptr && sampleableClass(e.lightClass) && h.kind != classicLightTable();
            if (runnable) {
                std::fill(kp.begin(), kp.end(), 0.0f);
                std::fill(km.begin(), km.end(), (uint8_t)OR_LIGHT_MEASURE_NONE);
                h.kind->pdfDirect(e.instance, hostOf(), &ref, points, wi, kp.data(), km.data());
            }
            for (int q = p; q < ref.n; ++q)
                if (!done[(size_t)q] && light[q].index == h.index && light[q].kind == h.kind) {
                    done[(size_t)q] = true;
                    if (!runnable)
                        continue;
                    pdf[q] = kp[(size_t)q];
                    measure[q] = km[(size_t)q];
                    pdfSelect[q] = m > 0 ? (float)(1.0 / (double)m) : 0.0f;
                }
        }
    }

    // ---- emission ---------------------------------------------------------------------------------------------------------------

    namespace {

        // The subpath root a sample's key names (sampling-keys.md: the emission query's `keys` are the roots' `full`)
        sampling::SampleKey rootOfKey(uint64_t full) {
            sampling::SampleKey k;
            k.full = full;
            k.path = full;
            k.pixelSampleIndex = -1;
            k.kind = static_cast<uint8_t>(sampling::SampleKind::Cell);
            return k;
        }

    } // namespace

    // The emitting lights of the frame in order: the frame's own bound lights that emit (class `boundarea`, the service's wrapper of the shader instance), then the seam lights. A classic
    // light is not in the set (FR-016), nor is a bound light whose controls are `off` or that has no emitting area, which the photon pass skips too.
    std::vector<EmissionLight> CLightService::emissionLights(const LightFrame *frame) {
        std::vector<EmissionLight> out;
        if (frame == nullptr)
            return out;
        IAreaLightSampler *sampler = owner_.areaLightSampler();
        for (int i = 0; i < frame->numLights && sampler != nullptr; ++i) {
            const CShaderInstance *inst = frame->lights[i];
            if (inst == nullptr || (inst->flags & SHADERFLAGS_NONAMBIENT) == 0)
                continue;
            const AreaLightInfo info = sampler->areaLight(owner_, inst);
            if (!info.bound || !(info.totalArea > 0.0) || resolveAreaLightControls(0, AreaLightMode::Unset, info).mode == AreaLightMode::Off)
                continue;
            OrLightInstance *w = boundWrapper(const_cast<CShaderInstance *>(inst));
            if (w != nullptr)
                out.push_back(EmissionLight{OrLightHandle{i, boundAreaLightTable()}, boundAreaLightTable(), w});
        }
        for (int i = 0; i < frame->numSeamLights; ++i) {
            const SeamLight &s = frame->seamLights[i];
            if (s.kind == nullptr || s.instance == nullptr || isClassicKind(s.kind))
                continue;
            out.push_back(EmissionLight{OrLightHandle{frame->numLights + i, s.kind}, s.kind, s.instance});
        }
        return out;
    }

    // The kind and instance a handle returned by sampleEmission names; false for a handle that names none
    bool CLightService::emissionOf(const LightFrame *frame, const OrLightHandle &h, const OrLightKindTable **kind, OrLightInstance **instance) {
        if (frame == nullptr || h.kind == nullptr || h.index < 0)
            return false;
        if (h.index < frame->numLights) {
            if (h.kind != boundAreaLightTable() || frame->lights[h.index] == nullptr)
                return false;
            OrLightInstance *w = boundWrapper(const_cast<CShaderInstance *>(frame->lights[h.index]));
            if (w == nullptr)
                return false;
            *kind = h.kind;
            *instance = w;
            return true;
        }
        const int i = h.index - frame->numLights;
        if (i >= frame->numSeamLights)
            return false;
        const SeamLight &s = frame->seamLights[i];
        if (s.kind != h.kind || s.instance == nullptr || isClassicKind(s.kind))
            return false;
        *kind = s.kind;
        *instance = s.instance;
        return true;
    }

    OrEmissionAnswer CLightService::sampleEmission(int n, const float *u, const float *time, const uint64_t *keys) {
        OrEmissionAnswer a;
        const size_t k = (size_t)std::max(n, 0);
        a.n = n;
        a.status.assign(k, OR_LIGHT_STATUS_UNAVAILABLE);
        a.positionMeasure.assign(k, OR_LIGHT_MEASURE_NONE);
        a.directionMeasure.assign(k, OR_LIGHT_MEASURE_NONE);
        a.flags.assign(k, 0);
        a.light.assign(k, OrLightHandle{});
        a.origin.assign(3 * k, 0.0f);
        a.direction.assign(3 * k, 0.0f);
        a.Le.assign(3 * k, 0.0f);
        a.pdfPosition.assign(k, 0.0f);
        a.pdfDirection.assign(k, 0.0f);
        a.pdfSelect.assign(k, 0.0f);
        a.point.assign(k, OrLightPoint{});
        const LightFrame *frame = owner_.lightFrame();
        if (frame == nullptr)
            return a;
        // the frame's own lights cannot be classified without the context's area-light sampler (which of them is bound, and how large): UNAVAILABLE, not an empty set
        if (frame->numLights > 0 && owner_.areaLightSampler() == nullptr)
            return a;
        const std::vector<EmissionLight> set = emissionLights(frame);
        const int m = (int)set.size();
        if (m == 0) {
            std::fill(a.status.begin(), a.status.end(), (uint8_t)OR_LIGHT_STATUS_NO_SAMPLE);
            return a;
        }
        const sampling::Backend backend = owner_.samplingConfig().backend;
        std::vector<std::vector<size_t>> picked((size_t)m);
        for (size_t i = 0; i < k; ++i) {
            const float sel = sampling::drawAt1D(backend, sampling::substream(rootOfKey(keys[i]), 0, sampling::kLightSubpathSite, 0, 0, 1), 0, 0);
            picked[(size_t)std::clamp((int)std::floor((double)sel * m), 0, m - 1)].push_back(i);
        }
        for (int light = 0; light < m; ++light) {
            const std::vector<size_t> &idx = picked[(size_t)light];
            if (idx.empty())
                continue;
            // the samples this light was drawn for, alone: a sample's answer never depends on its neighbours
            const size_t c = idx.size();
            std::vector<float> cu(4 * c), ct(c);
            std::vector<uint64_t> ck(c);
            for (size_t j = 0; j < c; ++j) {
                std::memcpy(&cu[4 * j], u + 4 * idx[j], 4 * sizeof(float));
                ct[j] = time[idx[j]];
                ck[j] = keys[idx[j]];
            }
            std::vector<uint8_t> status(c, (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED), pm(c, (uint8_t)OR_LIGHT_MEASURE_NONE), dm(c, (uint8_t)OR_LIGHT_MEASURE_NONE);
            std::vector<uint32_t> flags(c, 0u);
            std::vector<float> origin(3 * c, 0.0f), direction(3 * c, 0.0f), Le(3 * c, 0.0f), pp(c, 0.0f), pd(c, 0.0f);
            std::vector<OrLightPoint> point(c);
            std::memset(point.data(), 0, c * sizeof(OrLightPoint));
            OrEmissionSamples out;
            std::memset(&out, 0, sizeof(out));
            out.status = status.data();
            out.positionMeasure = pm.data();
            out.directionMeasure = dm.data();
            out.flags = flags.data();
            out.origin = origin.data();
            out.direction = direction.data();
            out.Le = Le.data();
            out.pdfPosition = pp.data();
            out.pdfDirection = pd.data();
            out.point = point.data();
            const EmissionLight &e = set[(size_t)light];
            e.kind->sampleEmission(e.instance, hostOf(), (int)c, cu.data(), ct.data(), ck.data(), &out);
            for (size_t j = 0; j < c; ++j) {
                const size_t i = idx[j];
                a.status[i] = status[j];
                a.positionMeasure[i] = pm[j];
                a.directionMeasure[i] = dm[j];
                a.flags[i] = flags[j];
                a.light[i] = e.handle;
                for (int q = 0; q < 3; ++q) {
                    a.origin[3 * i + q] = origin[3 * j + q];
                    a.direction[3 * i + q] = direction[3 * j + q];
                    a.Le[3 * i + q] = Le[3 * j + q];
                }
                a.pdfPosition[i] = pp[j];
                a.pdfDirection[i] = pd[j];
                a.pdfSelect[i] = (float)(1.0 / (double)m);
                a.point[i] = point[j];
            }
        }
        return a;
    }

    void CLightService::pdfEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, OrEmissionPdfs *out) {
        const LightFrame *frame = owner_.lightFrame();
        const size_t k = (size_t)std::max(n, 0);
        std::vector<bool> done(k, false);
        for (size_t i = 0; i < k; ++i) {
            out->pdfPosition[i] = 0.0f;
            out->pdfDirection[i] = 0.0f;
            out->positionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->directionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->status[i] = frame == nullptr ? OR_LIGHT_STATUS_UNAVAILABLE : OR_LIGHT_STATUS_NO_SAMPLE;
            if (light[i].kind == classicLightTable()) { // a classic light cannot emit (FR-016, US4-3): UNSUPPORTED, never a zero that reads as "no light"
                out->status[i] = OR_LIGHT_STATUS_UNSUPPORTED;
                done[i] = true;
            }
        }
        for (size_t i = 0; i < k; ++i) {
            if (done[i])
                continue;
            const OrLightKindTable *kind = nullptr;
            OrLightInstance *instance = nullptr;
            const bool known = emissionOf(frame, light[i], &kind, &instance);
            // the points of this light, alone
            std::vector<size_t> idx;
            for (size_t q = i; q < k; ++q)
                if (!done[q] && light[q].index == light[i].index && light[q].kind == light[i].kind) {
                    idx.push_back(q);
                    done[q] = true;
                }
            if (!known)
                continue;
            const size_t c = idx.size();
            std::vector<OrLightPoint> cp(c);
            std::vector<float> cd(3 * c), pp(c, 0.0f), pd(c, 0.0f);
            std::vector<uint8_t> st(c, (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED);
            for (size_t j = 0; j < c; ++j) {
                cp[j] = points[idx[j]];
                std::memcpy(&cd[3 * j], dir + 3 * idx[j], 3 * sizeof(float));
            }
            kind->pdfEmission(instance, hostOf(), (int)c, cp.data(), cd.data(), pp.data(), pd.data(), st.data());
            for (size_t j = 0; j < c; ++j) {
                const size_t q = idx[j];
                out->status[q] = st[j];
                out->pdfPosition[q] = pp[j];
                out->pdfDirection[q] = pd[j];
                // a delta position or direction has density 0 and a measure of its own
                out->positionMeasure[q] = st[j] != OR_LIGHT_STATUS_OK ? (uint8_t)OR_LIGHT_MEASURE_NONE : (pp[j] == 0.0f ? (uint8_t)OR_LIGHT_MEASURE_DELTA : (uint8_t)OR_LIGHT_MEASURE_AREA);
                out->directionMeasure[q] = st[j] != OR_LIGHT_STATUS_OK ? (uint8_t)OR_LIGHT_MEASURE_NONE : (pd[j] == 0.0f ? (uint8_t)OR_LIGHT_MEASURE_DELTA : (uint8_t)OR_LIGHT_MEASURE_SOLID_ANGLE);
            }
        }
    }

    void CLightService::evalEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le,
                                     uint8_t *status) {
        const LightFrame *frame = owner_.lightFrame();
        const size_t k = (size_t)std::max(n, 0);
        std::vector<bool> done(k, false);
        for (size_t i = 0; i < k; ++i) {
            status[i] = frame == nullptr ? OR_LIGHT_STATUS_UNAVAILABLE : OR_LIGHT_STATUS_NO_SAMPLE;
            Le[3 * i] = Le[3 * i + 1] = Le[3 * i + 2] = 0.0f;
            if (light[i].kind == classicLightTable()) { // as pdfEmission
                status[i] = OR_LIGHT_STATUS_UNSUPPORTED;
                done[i] = true;
            }
        }
        for (size_t i = 0; i < k; ++i) {
            if (done[i])
                continue;
            const OrLightKindTable *kind = nullptr;
            OrLightInstance *instance = nullptr;
            const bool known = emissionOf(frame, light[i], &kind, &instance);
            std::vector<size_t> idx;
            for (size_t q = i; q < k; ++q)
                if (!done[q] && light[q].index == light[i].index && light[q].kind == light[i].kind) {
                    idx.push_back(q);
                    done[q] = true;
                }
            if (!known)
                continue;
            const size_t c = idx.size();
            std::vector<OrLightPoint> cp(c);
            std::vector<float> cd(3 * c), ct(c), le(3 * c, 0.0f);
            std::vector<uint64_t> ck(c);
            std::vector<uint8_t> st(c, (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED);
            for (size_t j = 0; j < c; ++j) {
                cp[j] = points[idx[j]];
                std::memcpy(&cd[3 * j], dir + 3 * idx[j], 3 * sizeof(float));
                ct[j] = time[idx[j]];
                ck[j] = keys[idx[j]];
            }
            kind->evalEmission(instance, hostOf(), (int)c, cp.data(), cd.data(), ct.data(), ck.data(), le.data(), st.data());
            for (size_t j = 0; j < c; ++j) {
                status[idx[j]] = st[j];
                for (int q = 0; q < 3; ++q)
                    Le[3 * idx[j] + q] = le[3 * j + q];
            }
        }
    }

    // Visibility (contracts/visibility.md). One result per entry. The rows, in order: an entry with no contribution (not a sample, or class AMBIENT, CONE or NOT_WIRED) is exact and 0; an entry whose
    // light traces its own visibility, a context with no tracer, a context at the trace depth limit, and a context whose limit cannot be read (the services do not answer MaxRayDepth, or there are none: a probe the hider refuses at the limit would answer "unblocked" and could not be told from a clear one) are APPROXIMATE with transmittance 1 (valid only against an APPROXIMATE request); every
    // other entry is probed by libshader::occluded from the reference point to the light point (the world bound's exit along wi for DELTA_DIRECTION and INFINITE) and is EXACT, 0 if blocked, else 1.
    // No result is EXACT unless a probe that ignores no occluder produced it or the entry has no contribution.
    void CLightService::visibility(const OrLightRefBatch &ref, const OrDirectAnswer &answer, OrVisibilityQuality requested, OrVisibilityResult *out) {
        const size_t entries = answer.status.size();
        auto set = [&](size_t e, float transmittance, uint8_t quality) {
            for (int c = 0; c < OR_LIGHT_MAX_CHANNELS; ++c)
                out[e].transmittance[c] = transmittance;
            out[e].quality = quality;
            out[e].valid = (quality == OR_VISIBILITY_EXACT || requested == OR_VISIBILITY_APPROXIMATE) ? 1 : 0;
        };
        std::vector<int> pointOf(entries, -1);
        for (int p = 0; p < answer.numPoints && (size_t)p < answer.first.size(); ++p)
            for (int e = answer.first[(size_t)p]; e < answer.first[(size_t)p] + answer.count[(size_t)p]; ++e)
                if (e >= 0 && (size_t)e < entries)
                    pointOf[(size_t)e] = p;

        // the context's own limits, read once: a tracer to probe with, and whether the context is at the maximum ray depth (CHider::occluded itself reports "unblocked" there, so an EXACT
        // answer taken from it would be silently wrong): the limit is read through the services and compared with the context's depth BEFORE probing; a limit it cannot read is treated like the limit itself (the renderer's services always answer, so a production context is never in that state)
        CRendererServices *svc = owner_.getServices();
        const bool haveTracer = owner_.tracer() != nullptr || (svc != nullptr && svc->tracer() != nullptr);
        bool atLimit = false, limitKnown = false;
        if (svc != nullptr) {
            AttributeValue maxDepth;
            svc->getAttribute(AttributeRequest{AttributeScope::Option, ObjectHandle{}, "MaxRayDepth", QueryType::Float}, maxDepth);
            if (maxDepth.status == EQueryStatus::Found && maxDepth.data != nullptr && maxDepth.count >= 1) {
                limitKnown = true;
                atLimit = owner_.rayDepth() >= (int)(static_cast<const float *>(maxDepth.data)[0] + 0.5f);
            }
        }
        const LightFrame *frame = owner_.lightFrame();
        const CShadingState *ss = owner_.currentShadingState;
        const float bias = (ss != nullptr && ss->currentAttributes != nullptr) ? ss->currentAttributes->bias : 0.0f;

        for (size_t e = 0; e < entries; ++e) {
            const uint8_t cls = answer.lightClass[e];
            if (answer.status[e] != OR_LIGHT_STATUS_OK || cls == OR_LIGHT_AMBIENT || cls == OR_LIGHT_CONE || cls == OR_LIGHT_NOT_WIRED_CLASS || pointOf[e] < 0) {
                set(e, 0.0f, OR_VISIBILITY_EXACT); // nothing to let through
                continue;
            }
            if ((answer.flags[e] & OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY) != 0 || !haveTracer || atLimit || !limitKnown) {
                set(e, 1.0f, OR_VISIBILITY_APPROXIMATE);
                continue;
            }
            const int p = pointOf[e];
            float from[3], to[3];
            for (int k = 0; k < 3; ++k)
                from[k] = ref.P[3 * p + k];
            if (cls == OR_LIGHT_DELTA_DIRECTION || cls == OR_LIGHT_INFINITE) {
                // the exit of the world bound along wi (spec 056's rule for a ray with no finite end); with no frame there is no bound to end the ray at
                if (frame == nullptr) {
                    set(e, 1.0f, OR_VISIBILITY_APPROXIMATE);
                    continue;
                }
                double tNear = 0.0, tFar = 1e300;
                bool inside = true;
                for (int k = 0; k < 3 && inside; ++k) {
                    const double o = from[k], d = answer.wi[3 * e + (size_t)k];
                    if (frame->worldMin[k] > frame->worldMax[k]) {
                        inside = false;
                    }
                    else if (d == 0.0) {
                        inside = o >= frame->worldMin[k] && o <= frame->worldMax[k];
                    }
                    else {
                        double t0 = (frame->worldMin[k] - o) / d, t1 = (frame->worldMax[k] - o) / d;
                        if (t0 > t1)
                            std::swap(t0, t1);
                        tNear = std::max(tNear, t0);
                        tFar = std::min(tFar, t1);
                    }
                }
                const double exitT = inside && tFar >= 0.0 && std::isfinite(tFar) ? tFar : 0.0;
                for (int k = 0; k < 3; ++k)
                    to[k] = (float)((double)from[k] + exitT * (double)answer.wi[3 * e + (size_t)k]);
            }
            else {
                for (int k = 0; k < 3; ++k)
                    to[k] = answer.point[e].P[k];
            }
            CRay ray;
            double len = 0.0;
            for (int k = 0; k < 3; ++k) {
                ray.from[k] = from[k];
                ray.dir[k] = to[k] - from[k];
                len += (double)ray.dir[k] * ray.dir[k];
            }
            const float dist = (float)std::sqrt(len);
            if (!(dist > bias && dist > C_EPSILON)) { // the points touch: nothing between them
                set(e, 1.0f, OR_VISIBILITY_EXACT);
                continue;
            }
            for (int k = 0; k < 3; ++k)
                ray.dir[k] /= dist;
            ray.time = ref.time != nullptr ? ref.time[p] : 0.0f;
            ray.flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;
            ray.t = dist - bias;
            ray.tmin = bias;
            ray.da = ray.db = 0.0f;
            ray.depth = static_cast<uint16_t>(owner_.rayDepth() + 1);
            const uint64_t lightKey = e < answer.lightKey.size() ? answer.lightKey[e] : 0;
            sampling::SampleKey pointKey{};
            if (ss != nullptr && ss->pointKeys != nullptr && p < ss->numVertices)
                pointKey = ss->pointKeys[p];
            ray.key = sampling::childKey(pointKey, ray.depth, sampling::kLightVisibilitySite, lightkeys::lightKey32(lightKey), (uint32_t)(e < answer.ordinal.size() ? answer.ordinal[e] : 0));
            ray.cameraImportance = false;
            ray.object = nullptr;
            ray.child = nullptr;
            const CShaderGroupRefTarget *exclude = e < answer.excludeLight.size() ? answer.excludeLight[e] : nullptr;
            const bool blocked = libshader::occluded(owner_, &ray, exclude);
            set(e, blocked ? 0.0f : 1.0f, OR_VISIBILITY_EXACT);
        }
    }

} // namespace openrender::shading
