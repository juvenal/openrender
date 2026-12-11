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

#include "libshader/shading/areaLightControls.h"
#include "libshader/shading/lightCategory.h"
#include "libshader/shading/shaderRefs.h"
#include "libshader/shading/shading.h"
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

    OrDirectAnswer CLightService::sampleLight(const OrLightRefBatch &ref, const EligibleLights &el, OrLightHandle handle, const float *u) {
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

    OrDirectAnswer CLightService::sampleDirect(const OrLightRefBatch &ref, const EligibleLights &el, const float *u, const float *weights) {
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

        // The emission set of the frame: the seam lights that can emit. The classic and bound kinds join in Phase 10 (their entry points answer UNSUPPORTED today); the
        // frame's own `lights` are those kinds' instances.
        struct EmissionLight {
                OrLightHandle handle;
                const SeamLight *seam;
        };

        std::vector<EmissionLight> emissionSet(const LightFrame *frame) {
            std::vector<EmissionLight> out;
            if (frame == nullptr)
                return out;
            for (int i = 0; i < frame->numSeamLights; ++i) {
                const SeamLight &s = frame->seamLights[i];
                if (s.kind == nullptr || s.instance == nullptr || isClassicKind(s.kind))
                    continue;
                out.push_back(EmissionLight{OrLightHandle{frame->numLights + i, s.kind}, &s});
            }
            return out;
        }

        const SeamLight *seamOfHandle(const LightFrame *frame, const OrLightHandle &h) {
            if (frame == nullptr || h.kind == nullptr)
                return nullptr;
            const int i = h.index - frame->numLights;
            if (i < 0 || i >= frame->numSeamLights)
                return nullptr;
            const SeamLight *s = &frame->seamLights[i];
            return (s->kind == h.kind && s->instance != nullptr) ? s : nullptr;
        }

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
        const std::vector<EmissionLight> set = emissionSet(frame);
        const int m = (int)set.size();
        if (m == 0) {
            std::fill(a.status.begin(), a.status.end(), (uint8_t)OR_LIGHT_STATUS_NO_SAMPLE);
            return a;
        }
        const sampling::Backend backend = owner_.samplingConfig().backend;
        std::vector<int> pick(k);
        for (size_t i = 0; i < k; ++i) {
            const float sel = sampling::get1D(backend, sampling::substream(rootOfKey(keys[i]), 0, sampling::kLightSubpathSite, 0, 0, 1), 0, 0);
            pick[i] = std::clamp((int)std::floor((double)sel * m), 0, m - 1);
        }
        std::vector<uint8_t> status(k), pm(k), dm(k);
        std::vector<uint32_t> flags(k);
        std::vector<float> origin(3 * k), direction(3 * k), Le(3 * k), pp(k), pd(k);
        std::vector<OrLightPoint> point(k);
        for (int light = 0; light < m; ++light) {
            bool any = false;
            for (size_t i = 0; i < k; ++i)
                any = any || pick[i] == light;
            if (!any)
                continue;
            std::fill(status.begin(), status.end(), (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED);
            std::fill(pm.begin(), pm.end(), (uint8_t)OR_LIGHT_MEASURE_NONE);
            std::fill(dm.begin(), dm.end(), (uint8_t)OR_LIGHT_MEASURE_NONE);
            std::fill(flags.begin(), flags.end(), 0u);
            std::fill(origin.begin(), origin.end(), 0.0f);
            std::fill(direction.begin(), direction.end(), 0.0f);
            std::fill(Le.begin(), Le.end(), 0.0f);
            std::fill(pp.begin(), pp.end(), 0.0f);
            std::fill(pd.begin(), pd.end(), 0.0f);
            std::fill(point.begin(), point.end(), OrLightPoint{});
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
            const SeamLight &s = *set[(size_t)light].seam;
            s.kind->sampleEmission(s.instance, nullptr, n, u, time, keys, &out);
            for (size_t i = 0; i < k; ++i) {
                if (pick[i] != light)
                    continue;
                a.status[i] = status[i];
                a.positionMeasure[i] = pm[i];
                a.directionMeasure[i] = dm[i];
                a.flags[i] = flags[i];
                a.light[i] = set[(size_t)light].handle;
                for (int c = 0; c < 3; ++c) {
                    a.origin[3 * i + c] = origin[3 * i + c];
                    a.direction[3 * i + c] = direction[3 * i + c];
                    a.Le[3 * i + c] = Le[3 * i + c];
                }
                a.pdfPosition[i] = pp[i];
                a.pdfDirection[i] = pd[i];
                a.pdfSelect[i] = (float)(1.0 / (double)m);
                a.point[i] = point[i];
            }
        }
        return a;
    }

    void CLightService::pdfEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, OrEmissionPdfs *out) {
        const LightFrame *frame = owner_.lightFrame();
        const size_t k = (size_t)std::max(n, 0);
        std::vector<bool> done(k, false);
        std::vector<float> pp(k), pd(k);
        std::vector<uint8_t> st(k);
        for (size_t i = 0; i < k; ++i) {
            out->pdfPosition[i] = 0.0f;
            out->pdfDirection[i] = 0.0f;
            out->positionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->directionMeasure[i] = OR_LIGHT_MEASURE_NONE;
            out->status[i] = frame == nullptr ? OR_LIGHT_STATUS_UNAVAILABLE : OR_LIGHT_STATUS_NO_SAMPLE;
        }
        for (size_t i = 0; i < k; ++i) {
            if (light[i].kind == classicLightTable()) { // a classic light cannot emit (FR-016, US4-3): UNSUPPORTED, never a zero that reads as "no light"
                out->status[i] = OR_LIGHT_STATUS_UNSUPPORTED;
                done[i] = true;
            }
        }
        for (size_t i = 0; i < k; ++i) {
            if (done[i])
                continue;
            const SeamLight *s = seamOfHandle(frame, light[i]);
            if (s == nullptr) {
                done[i] = true;
                continue;
            }
            std::fill(pp.begin(), pp.end(), 0.0f);
            std::fill(pd.begin(), pd.end(), 0.0f);
            std::fill(st.begin(), st.end(), (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED);
            s->kind->pdfEmission(s->instance, nullptr, n, points, dir, pp.data(), pd.data(), st.data());
            for (size_t q = i; q < k; ++q)
                if (!done[q] && light[q].index == light[i].index && light[q].kind == light[i].kind) {
                    done[q] = true;
                    out->status[q] = st[q];
                    out->pdfPosition[q] = pp[q];
                    out->pdfDirection[q] = pd[q];
                    // a delta position or direction has density 0 and a measure of its own
                    out->positionMeasure[q] = st[q] != OR_LIGHT_STATUS_OK ? (uint8_t)OR_LIGHT_MEASURE_NONE : (pp[q] == 0.0f ? (uint8_t)OR_LIGHT_MEASURE_DELTA : (uint8_t)OR_LIGHT_MEASURE_AREA);
                    out->directionMeasure[q] =
                        st[q] != OR_LIGHT_STATUS_OK ? (uint8_t)OR_LIGHT_MEASURE_NONE : (pd[q] == 0.0f ? (uint8_t)OR_LIGHT_MEASURE_DELTA : (uint8_t)OR_LIGHT_MEASURE_SOLID_ANGLE);
                }
        }
    }

    void CLightService::evalEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le,
                                     uint8_t *status) {
        const LightFrame *frame = owner_.lightFrame();
        const size_t k = (size_t)std::max(n, 0);
        std::vector<bool> done(k, false);
        std::vector<float> le(3 * k);
        std::vector<uint8_t> st(k);
        for (size_t i = 0; i < k; ++i) {
            status[i] = frame == nullptr ? OR_LIGHT_STATUS_UNAVAILABLE : OR_LIGHT_STATUS_NO_SAMPLE;
            Le[3 * i] = Le[3 * i + 1] = Le[3 * i + 2] = 0.0f;
        }
        for (size_t i = 0; i < k; ++i) {
            if (light[i].kind == classicLightTable()) { // as pdfEmission
                status[i] = OR_LIGHT_STATUS_UNSUPPORTED;
                done[i] = true;
            }
        }
        for (size_t i = 0; i < k; ++i) {
            if (done[i])
                continue;
            const SeamLight *s = seamOfHandle(frame, light[i]);
            if (s == nullptr) {
                done[i] = true;
                continue;
            }
            std::fill(le.begin(), le.end(), 0.0f);
            std::fill(st.begin(), st.end(), (uint8_t)OR_LIGHT_STATUS_UNSUPPORTED);
            s->kind->evalEmission(s->instance, nullptr, n, points, dir, time, keys, le.data(), st.data());
            for (size_t q = i; q < k; ++q)
                if (!done[q] && light[q].index == light[i].index && light[q].kind == light[i].kind) {
                    done[q] = true;
                    status[q] = st[q];
                    for (int c = 0; c < 3; ++c)
                        Le[3 * q + c] = le[3 * q + c];
                }
        }
    }

} // namespace openrender::shading
