/*
 * Spec 042, Phase 8 (T131), label direct_mis: multiple importance sampling end to end (contracts/mis-pdf.md sections 1 to 3; FR-034, FR-035, FR-014; SC-008; US7). Every section runs on each
 * of the three camera hiders (the second argument), through the whole stack: a real session, the hider, the services, the light service and the direct integrator.
 *
 *   MisAgreement           SC-008: a glossy Bxdf "plastic" plane (Kd 0, Ks 1, roughness 0.05) under a 1 x 1 quad light, rendered over 30 seeds as
 *                            A  the bound light (AreaLightSource: the boundarea kind, MIS: both strategies),
 *                            B  the same quad as the `rect` kind through the seam with the evalDirect slot removed (light sampling at weight 1, one notice): the light-only estimator,
 *                            C  the same quad as the `rect` kind through the seam as registered (MIS).
 *                          The rule is fixed in validation.md before the first measurement: the per-frame statistic is the mean of the 64 pixels' red; for X in {A, C} against B,
 *                          d = mean_X - mean_B, sigma_d = sqrt((s_X^2 + s_B^2) / 30); the check is |d| <= 4 sigma_d, 4 sigma_d <= 2% of mean_B, and s_X^2 < s_B^2 (the MIS variance is lower).
 *                          A diffuse plane under the seam `rect` is first compared with the closed form of a centred rectangle (the diagnostic of the convention of the two kinds).
 *   Mis                    the bound light on the camera hiders: the diffuse bound quad and the flagged-plate shadow rule against their closed forms over 30 seeds (BoundQuad rows with the
 *                          MIS companion active), a flagged plate over every direction to the quad gives exactly 0 (the BSDF-sampled direction obeys the bound-light shadow rule), and a
 *                          services recorder (a spy integrator) on the glossy bound-light scene: at every sample the converted `boundarea` density is the analytic one and equals the
 *                          density `evalLight` answers for the same direction, the BSDF's density at a BSDF-sampled direction equals the sample's own, and the weights are the power
 *                          heuristic of the two densities, some strictly between 0 and 1
 *   DeltaLobe              a Bxdf "dielectric" at roughness 0 under the bound light: the delta lobe takes weight 1 for BSDF sampling, so the mirror shows the emitter at pi F I exactly
 *                          (transmitColor 0: one lobe), and with both lobes the mean over 30 seeds is pi F I; the sampled direction is traced only to find the emitter (a lit card across
 *                          the mirror direction changes nothing); one notice per frame
 *   NoEvalDirectNotice     two seam kinds without the evalDirect slot give one notice each per frame (named for the kind), the kind with the slot none
 *
 * Usage: test_mis_end_to_end <MisAgreement|Mis|DeltaLobe|NoEvalDirectNotice> <reyes|zbuffer|raytrace>. Predictions, tolerances and measurements: validation.md, Phase 8.
 */
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "directHarness.h"
#include "libshader/closures/closureAbi.h"
#include "libshader/lights/lightAbi.h"
#include "lightRegistry.h"
#include "lightSeam.h"
#include "mcSeeds.h"
#include "misContract.h"
#include "phase3Support.h"
#include "transport/integratorAbi.hpp"
#include "transport/transportServices.h"

using namespace directtest;
namespace mis = openrender::shading::mis;
using openrender::shading::SeamLight;

namespace {

    constexpr int kSize = 8;
    constexpr double kWindow = 0.05, kKd = 0.8, kI = 10.0, kHeight = 2.0;
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kDeltaRelTolerance = 1e-4; // the exact (single lobe) mirror, fixed before the first run

    std::string seedLine(uint32_t seed) { return "Option \"sampling\" \"int seed\" [" + std::to_string(seed) + "]\n"; }

    double expectedMean(const std::function<double(double, double)> &form) {
        double sum = 0;
        for (int py = 0; py < kSize; ++py)
            for (int px = 0; px < kSize; ++px)
                sum += pixelMean(px, py, kSize, kWindow, form);
        return sum / (kSize * kSize);
    }
    double meanOf(const SessionResult &r, int channel = 0) { return blockMean(r, 0, 0, kSize, kSize, channel); }

    // ---- the seam: a `rect` quad at the 1 x 1 quad of the scenes, with the evalDirect slot or without it ---------------------------------------------------

    struct ParamList {
            std::vector<std::vector<float>> store;
            std::vector<OrLightParam> list;
            ParamList &add(const char *name, int type, std::initializer_list<float> v) {
                store.emplace_back(v);
                list.push_back(OrLightParam{name, type, (int)v.size(), store.back().data()});
                return *this;
            }
    };

    // a copy of a registered kind's table under another name, without evalDirect when asked: the instance is the registered kind's own
    struct KindCopy {
            OrLightKindTable table;
            KindCopy(const char *base, const char *name, bool withEvalDirect) {
                table = *openrender::shading::findLightKind(base);
                table.name = name;
                if (!withEvalDirect)
                    table.evalDirect = nullptr;
            }
    };

    class CProvider : public openrender::shading::ISeamLightProvider {
        public:
            std::vector<SeamLight> lights;
            int seamLights(const SeamLight **out) override {
                *out = lights.data();
                return (int)lights.size();
            }
    };

    // The seam lights of one session: set the provider on entry, clear it and destroy the instances on exit
    class SeamScope {
        public:
            SeamScope() = default;
            SeamScope(const SeamScope &) = delete;
            SeamScope &operator=(const SeamScope &) = delete;
            // a `rect` quad (camera space: P0 (-0.5, -0.5, -1), edges along x and y, so its normal is +z, toward the receiver plane at z = 1) of the table `kind`
            bool addQuad(const OrLightKindTable *kind, uint64_t key, float intensity = 10.0f) {
                ParamList p;
                p.add("intensity", OR_LIGHT_PARAM_FLOAT, {intensity}).add("P0", OR_LIGHT_PARAM_POINT, {-0.5f, -0.5f, -1.0f});
                p.add("edge1", OR_LIGHT_PARAM_VECTOR, {1.0f, 0.0f, 0.0f}).add("edge2", OR_LIGHT_PARAM_VECTOR, {0.0f, 1.0f, 0.0f});
                SeamLight l{kind, kind->create((int)p.list.size(), p.list.data()), key};
                provider_.lights.push_back(l);
                return l.instance != nullptr;
            }
            void install() { openrender::shading::setSeamLightProvider(&provider_); }
            ~SeamScope() {
                openrender::shading::setSeamLightProvider(nullptr);
                for (size_t i = provider_.lights.size(); i-- > 0;)
                    openrender::shading::destroySeamLight(provider_.lights[i]);
            }

        private:
            CProvider provider_;
    };

    Rendered renderWithSeam(const char *scene, uint32_t seed, SeamScope &seam) {
        seam.install();
        const Rendered r = renderScene(scene, rayOptions(), seedLine(seed));
        openrender::shading::setSeamLightProvider(nullptr);
        return r;
    }

    // ---- the services recorder: a spy integrator that runs the real render over wrapped services ------------------------------------------------------------

    struct Recorder {
            std::mutex lock;
            long sampleCalls = 0, evalCalls = 0, visibilityCalls = 0, noticeCalls = 0;
            std::set<std::string> noticeKeys; // the distinct keys the integrator asked the service to report (the service reports each once per frame)
            long lightEntries = 0, evalEntries = 0;     // entries with status OK that were checked
            long densityBad = 0, crossBad = 0, bsdfBad = 0, weightBad = 0;
            long bsdfSamples = 0, bsdfCheckedSamples = 0;
            long weightsChecked = 0, weightsMixed = 0;  // weights strictly between 0.02 and 0.98
            double worstDensity = 0, worstCross = 0, worstBsdf = 0, worstWeight = 0;
            void reset() {
                std::lock_guard<std::mutex> l(lock);
                sampleCalls = evalCalls = visibilityCalls = noticeCalls = 0;
                noticeKeys.clear();
                lightEntries = evalEntries = densityBad = crossBad = bsdfBad = weightBad = 0;
                bsdfSamples = bsdfCheckedSamples = weightsChecked = weightsMixed = 0;
                worstDensity = worstCross = worstBsdf = worstWeight = 0;
            }
    };
    Recorder &rec() {
        static Recorder r;
        return r;
    }

    // the geometry of the glossy and delta scenes: the receiver plane z = 1, the quad 1 x 1 at z = -1, area 1
    constexpr double kQuadHalf = 0.5, kQuadArea = 1.0, kQuadZ = -1.0;

    thread_local const OrTransportServices *t_real = nullptr;
    thread_local const OrRenderWork *t_work = nullptr;
    thread_local const OrBsdfTable *t_realBsdf = nullptr;

    // a scratch allocator for the BSDFs the recorder prepares (freed when the render call returns)
    struct SpyScratch {
            OrClosureAllocator alloc;
            std::vector<std::pair<void *, size_t>> blocks;
            std::vector<const OrBsdf *> bsdf;
            SpyScratch() {
                alloc.context = this;
                alloc.allocate = [](void *c, size_t size, size_t align) -> void * {
                    SpyScratch *s = static_cast<SpyScratch *>(c);
                    const size_t a = align < 16 ? 16 : align;
                    void *p = ::operator new(size == 0 ? 1 : size, std::align_val_t(a), std::nothrow);
                    if (p != nullptr)
                        s->blocks.push_back({p, a});
                    return p;
                };
            }
            ~SpyScratch() {
                for (auto &b : blocks)
                    ::operator delete(b.first, std::align_val_t(b.second));
            }
    };
    thread_local SpyScratch *t_scratch = nullptr;

    void norm3(const float *in, float *out) {
        const double l = std::sqrt((double)in[0] * in[0] + (double)in[1] * in[1] + (double)in[2] * in[2]);
        for (int k = 0; k < 3; ++k)
            out[k] = l > 0 ? (float)(in[k] / l) : 0.0f;
    }

    // The prepared BSDF of point i of the work (the frame the integrator builds: N = Ng, tangent, I); null when the point has none
    const OrBsdf *bsdfOf(int i) {
        SpyScratch &s = *t_scratch;
        if ((int)s.bsdf.size() <= i)
            s.bsdf.resize((size_t)t_work->n, nullptr);
        if (s.bsdf[(size_t)i] == nullptr && t_work->trees[i] != nullptr) {
            OrShadingFrame frame;
            norm3(t_work->Ng + 3 * i, frame.N);
            const float a[3] = {std::fabs(frame.N[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(frame.N[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};
            const float t[3] = {a[1] * frame.N[2] - a[2] * frame.N[1], a[2] * frame.N[0] - a[0] * frame.N[2], a[0] * frame.N[1] - a[1] * frame.N[0]};
            norm3(t, frame.dPdu);
            norm3(t_work->I + 3 * i, frame.I);
            OrBsdf *b = nullptr;
            if (t_realBsdf->prepare(t_work->trees[i], &frame, &s.alloc, &b) == OR_STATUS_OK)
                s.bsdf[(size_t)i] = b;
        }
        return s.bsdf[(size_t)i];
    }

    OrBsdfQuery queryOf(int i, const float wi[3]) {
        OrBsdfQuery q;
        std::memset(&q, 0, sizeof(q));
        q.structSize = sizeof(q);
        float I[3];
        norm3(t_work->I + 3 * i, I);
        for (int k = 0; k < 3; ++k)
            q.wo[k] = -I[k];
        std::memcpy(q.wi, wi, sizeof(q.wi));
        norm3(t_work->Ng + 3 * i, q.Ng);
        q.mode = OR_TRANSPORT_RADIANCE;
        q.requested = OR_BSDF_ALL;
        return q;
    }

    // An answer's arrays, owned by the recorder
    struct Answer {
            std::vector<int32_t> first, count, ordinal;
            std::vector<uint8_t> status, lightClass, measure;
            std::vector<uint32_t> flags;
            std::vector<float> wi, contribution, opacity, distance, pdf, pdfSelect, nonDiffuse, nonSpecular;
            std::vector<OrLightPoint> point;
            std::vector<uint64_t> lightKey;
            std::vector<const void *> exclude;
            OrTransportDirectAnswer a;
            explicit Answer(int n) {
                const size_t k = (size_t)std::max(n, 1);
                first.assign(k, 0), count.assign(k, 0), ordinal.assign(k, 0), status.assign(k, 0), lightClass.assign(k, 0), measure.assign(k, 0), flags.assign(k, 0);
                wi.assign(3 * k, 0), contribution.assign(3 * k, 0), opacity.assign(3 * k, 0), distance.assign(k, 0), pdf.assign(k, 0), pdfSelect.assign(k, 1);
                nonDiffuse.assign(k, 0), nonSpecular.assign(k, 0), point.assign(k, OrLightPoint()), lightKey.assign(k, 0), exclude.assign(k, nullptr);
                std::memset(&a, 0, sizeof(a));
                a.capacity = (int32_t)k;
                a.first = first.data(), a.count = count.data(), a.status = status.data(), a.lightClass = lightClass.data(), a.measure = measure.data(), a.flags = flags.data();
                a.wi = wi.data(), a.contribution = contribution.data(), a.opacity = opacity.data(), a.distance = distance.data(), a.pdf = pdf.data(), a.pdfSelect = pdfSelect.data();
                a.point = point.data(), a.nonDiffuse = nonDiffuse.data(), a.nonSpecular = nonSpecular.data(), a.ordinal = ordinal.data(), a.lightKey = lightKey.data();
                a.excludeLight = exclude.data();
            }
    };

    // The solid-angle density of entry e of an answer for a point (the converted one, as contracts/mis-pdf.md section 1 states it); 0 when the entry carries none
    double convertedDensity(const OrTransportDirectAnswer &a, int e) {
        if (a.status[e] != OR_LIGHT_STATUS_OK)
            return 0.0;
        if (a.measure[e] == OR_LIGHT_MEASURE_SOLID_ANGLE)
            return a.pdf[e];
        if (a.measure[e] == OR_LIGHT_MEASURE_AREA) {
            const double cosL = std::fabs((double)a.point[e].N[0] * a.wi[3 * e] + (double)a.point[e].N[1] * a.wi[3 * e + 1] + (double)a.point[e].N[2] * a.wi[3 * e + 2]);
            return cosL > 0 ? (double)a.pdf[e] * (double)a.distance[e] * a.distance[e] / cosL : 0.0;
        }
        return 0.0;
    }

    double rel(double a, double b) { return std::fabs(a - b) / std::max(std::fabs(b), 1e-30); }

    // Checks the entries of one answer (sampled or evaluated) of the bound quad light against the analytic density and the other strategy's view of the same direction
    void checkAnswer(const OrRenderWork &w, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const OrTransportDirectAnswer &a, bool evaluated) {
        Recorder &R = rec();
        for (int i = 0; i < a.numPoints && i < w.n; ++i)
            for (int e = a.first[i]; e < a.first[i] + a.count[i]; ++e) {
                if (a.status[e] != OR_LIGHT_STATUS_OK || a.measure[e] != OR_LIGHT_MEASURE_AREA)
                    continue;
                const double p = convertedDensity(a, e);
                // the analytic density: the hit point Q on the quad's plane, pdf_A = 1 / area, p = d^2 / (area |wi.z|)
                const double dist = a.distance[e];
                double Q[3];
                for (int k = 0; k < 3; ++k)
                    Q[k] = (double)w.P[3 * i + k] + dist * a.wi[3 * e + k];
                const double wz = std::fabs((double)a.wi[3 * e + 2]);
                const double analytic = wz > 0 ? dist * dist / (kQuadArea * wz) : 0.0;
                const bool onQuad = std::fabs(Q[2] - kQuadZ) <= 1e-3 && std::fabs(Q[0]) <= kQuadHalf + 1e-4 && std::fabs(Q[1]) <= kQuadHalf + 1e-4;
                const double dens = std::max(rel(p, analytic), std::fabs((double)a.pdf[e] - 1.0 / kQuadArea));
                // the BSDF's density of this direction, and the weights both strategies would give it (the power heuristic of the two densities)
                const OrBsdf *b = bsdfOf(i);
                double pb = 0;
                if (b != nullptr) {
                    const OrBsdfQuery q = queryOf(i, a.wi + 3 * e);
                    OrBsdfEval ev;
                    std::memset(&ev, 0, sizeof(ev));
                    if (t_realBsdf->pdf(b, &q, &ev) == OR_STATUS_OK)
                        pb = ev.pdfForward;
                }
                std::lock_guard<std::mutex> l(R.lock);
                (evaluated ? R.evalEntries : R.lightEntries)++;
                R.worstDensity = std::max(R.worstDensity, dens);
                if (!onQuad || !(dens <= 1e-4))
                    R.densityBad++;
                if (p > 0 && pb > 0) {
                    const mis::Weights wt = mis::weights((float)p, false, (float)pb, false);
                    const double wl = p * p / (p * p + pb * pb), wb = pb * pb / (p * p + pb * pb);
                    const double dw = std::max(std::fabs(wt.light - wl), std::fabs(wt.bsdf - wb));
                    R.weightsChecked++;
                    R.worstWeight = std::max(R.worstWeight, dw);
                    if (!(dw <= 1e-4))
                        R.weightBad++;
                    if (wt.light > 0.02f && wt.light < 0.98f)
                        R.weightsMixed++;
                }
                (void)ref, (void)list, (void)light;
            }
    }

    OrStatus spySampleLight(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *u, OrTransportDirectAnswer *out) {
        const OrStatus st = t_real->sampleLight(call, ref, list, light, u, out);
        {
            std::lock_guard<std::mutex> l(rec().lock);
            rec().sampleCalls++;
        }
        if (st != OR_STATUS_OK || t_work == nullptr)
            return st;
        checkAnswer(*t_work, ref, list, light, *out, false);
        // the other strategy's view of the same directions: evalLight along each sampled direction gives the same converted density
        Answer other(ref->n);
        std::vector<float> wi((size_t)ref->n * 3, 0.0f);
        for (int i = 0; i < out->numPoints && i < ref->n; ++i)
            if (out->count[i] > 0)
                std::memcpy(&wi[3 * (size_t)i], out->wi + 3 * out->first[i], 3 * sizeof(float));
        if (t_real->evalLight(call, ref, list, light, wi.data(), &other.a) == OR_STATUS_OK) {
            Recorder &R = rec();
            for (int i = 0; i < out->numPoints && i < ref->n; ++i) {
                if (out->count[i] < 1 || other.a.count[i] < 1)
                    continue;
                const int e = out->first[i], f = other.a.first[i];
                if (out->status[e] != OR_LIGHT_STATUS_OK || out->measure[e] != OR_LIGHT_MEASURE_AREA)
                    continue;
                const double d = rel(convertedDensity(other.a, f), convertedDensity(*out, e));
                std::lock_guard<std::mutex> l(R.lock);
                R.worstCross = std::max(R.worstCross, d);
                if (other.a.status[f] != OR_LIGHT_STATUS_OK || !(d <= 1e-4))
                    R.crossBad++;
            }
        }
        return st;
    }

    OrStatus spyEvalLight(void *call, const OrLightRefBatch *ref, const OrTransportLightList *list, int light, const float *wi, OrTransportDirectAnswer *out) {
        const OrStatus st = t_real->evalLight(call, ref, list, light, wi, out);
        {
            std::lock_guard<std::mutex> l(rec().lock);
            rec().evalCalls++;
        }
        if (st == OR_STATUS_OK && t_work != nullptr)
            checkAnswer(*t_work, ref, list, light, *out, true);
        return st;
    }

    OrStatus spyVisibility(void *call, const OrLightRefBatch *ref, const OrTransportDirectAnswer *answer, int quality, OrVisibilityResult *out) {
        {
            std::lock_guard<std::mutex> l(rec().lock);
            rec().visibilityCalls++;
        }
        return t_real->visibility(call, ref, answer, quality, out);
    }

    void spyNotice(void *call, const char *key, int code, const char *message) {
        {
            std::lock_guard<std::mutex> l(rec().lock);
            rec().noticeCalls++;
            rec().noticeKeys.insert(key != nullptr ? key : "");
        }
        t_real->notice(call, key, code, message);
    }

    // the BSDF table's sample, checked against the table's own density of the sampled direction
    OrStatus spyBsdfSample(const OrBsdf *b, const OrBsdfQuery *q, float u1, float u2, float uLobe, OrBsdfSample *out) {
        const OrStatus st = t_realBsdf->sample(b, q, u1, u2, uLobe, out);
        if (st != OR_STATUS_OK)
            return st;
        Recorder &R = rec();
        std::lock_guard<std::mutex> l(R.lock);
        R.bsdfSamples++;
        if ((out->flags & (OR_BSDF_FAILED | OR_BSDF_NOT_SCATTERER | OR_BSDF_DELTA)) != 0 || !(out->pdfForward > 0.0f))
            return st;
        OrBsdfQuery q2 = *q;
        std::memcpy(q2.wi, out->wi, sizeof(q2.wi));
        OrBsdfEval ev;
        std::memset(&ev, 0, sizeof(ev));
        if (t_realBsdf->pdf(b, &q2, &ev) != OR_STATUS_OK)
            return st;
        R.bsdfCheckedSamples++;
        const double d = rel(ev.pdfForward, out->pdfForward);
        R.worstBsdf = std::max(R.worstBsdf, d);
        if (!(d <= 1e-4))
            R.bsdfBad++;
        return st;
    }

    OrStatus spyRender(OrIntegratorInstance *instance, const OrTransportHost *host, const OrRenderWork *work) {
        if (host == nullptr || host->services == nullptr || work == nullptr)
            return orIntegratorTableDirect()->render(instance, host, work);
        SpyScratch scratch;
        OrTransportServices wrapped = *host->services;
        OrBsdfTable wrappedBsdf = *host->services->bsdf;
        wrappedBsdf.sample = spyBsdfSample;
        wrapped.sampleLight = spySampleLight;
        wrapped.evalLight = spyEvalLight;
        wrapped.visibility = spyVisibility;
        wrapped.notice = spyNotice;
        wrapped.bsdf = &wrappedBsdf;
        OrTransportHost h = *host;
        h.services = &wrapped;
        t_real = host->services;
        t_realBsdf = host->services->bsdf;
        t_work = work;
        t_scratch = &scratch;
        const OrStatus st = orIntegratorTableDirect()->render(instance, &h, work);
        t_scratch = nullptr;
        t_work = nullptr;
        t_real = nullptr;
        t_realBsdf = nullptr;
        return st;
    }

    const OrIntegratorTable *spyTable() {
        static OrIntegratorTable table = *orIntegratorTableDirect();
        table.name = "direct-mis-spy";
        table.render = spyRender;
        return &table;
    }

} // namespace
OR_REGISTER_INTEGRATOR(spyTable)

namespace {

    Rendered renderSpy(const std::string &scene, SessionOptions options, const std::string &prepend = std::string()) {
        std::string text = readSceneFile(scene);
        Rendered r;
        const std::string from = "Integrator \"direct\"", to = "Integrator \"direct-mis-spy\"";
        const size_t at = text.find(from);
        if (text.empty() || at == std::string::npos) {
            std::printf("FAIL: the scene %s cannot be read or names no Integrator \"direct\"\n", scene.c_str());
            r.result.errors = 1;
            return r;
        }
        text.replace(at, from.size(), to);
        options.rib = prepend + text;
        options.scene = nullptr;
        if (options.hider == "raytrace" && options.cameraHits.empty())
            options.cameraHits = "cells";
        const int before = renderCount();
        r.result = runSession(options);
        r.renders = renderCount() - before;
        return r;
    }

    // ---- MisAgreement ----------------------------------------------------------------------------------------------------------------------------------

    struct Moments {
            double mean = 0, var = 0;
    };
    Moments momentsOf(const std::vector<double> &v) {
        Moments m;
        for (double x : v)
            m.mean += x;
        m.mean /= (double)v.size();
        for (double x : v)
            m.var += (x - m.mean) * (x - m.mean);
        m.var /= (double)(v.size() - 1);
        return m;
    }

    // The rule fixed in validation.md before the first measurement: |d| <= 4 sigma_d, 4 sigma_d <= 2% of the light-only mean, MIS variance lower
    void checkAgreement(const char *what, const std::vector<double> &mi, const std::vector<double> &lo) {
        const Moments a = momentsOf(mi), b = momentsOf(lo);
        const double n = (double)mi.size();
        const double d = a.mean - b.mean, sigmaD = std::sqrt((a.var + b.var) / n), bound = 4.0 * sigmaD, cap = 0.02 * std::fabs(b.mean);
        std::printf("  MisAgreement %s: N=%d mean_MIS=%.6f mean_light=%.6f d=%.3e sigma_d=%.3e 4sigma_d=%.3e (cap %.3e) s_MIS=%.4e s_light=%.4e variance ratio %.4f |d|/sigma_d=%.3f %s\n", what,
                    (int)n, a.mean, b.mean, d, sigmaD, bound, cap, std::sqrt(a.var), std::sqrt(b.var), a.var / b.var, std::fabs(d) / sigmaD,
                    (std::fabs(d) <= bound && bound <= cap && a.var < b.var) ? "ok" : "FAIL");
        DR_CHECK(std::fabs(d) <= bound);
        DR_CHECK(bound <= cap);
        DR_CHECK(a.var < b.var);
    }

    void sectionMisAgreement() {
        // the diagnostic of the seam arm: the `rect` kind without evalDirect over a diffuse plane against the closed form of a centred 1 x 1 rectangle at height 2
        {
            KindCopy noEval("rect", "rect_noeval", false);
            const double expected = expectedMean([](double x, double y) { return quadPlane(x, y, kKd, kI, kHeight, kQuadHalf, kQuadHalf); });
            std::printf("MisAgreement: the seam rect over a diffuse plane, closed form mean %.6f\n", expected);
            bool first = true;
            DR_MC_CHECK_SEEDS("the seam rect (light-only) over a diffuse plane, mean pixel", [&](uint32_t seed) {
                SeamScope seam;
                DR_CHECK(seam.addQuad(&noEval.table, 0x1001));
                const Rendered r = renderWithSeam("dr-mis-seam-diffuse.rib", seed, seam);
                if (first) {
                    first = false;
                    checkRendered("MisAgreement diagnostic", r, kSize * kSize);
                    DR_CHECK_INT(countWarnings(r.result, "is sampled without MIS"), 1);
                }
                return meanOf(r.result);
            }, expected);
        }

        KindCopy noEval("rect", "rect_noeval", false), withEval("rect", "rect", true);
        std::vector<double> mis, light, seamMis;
        for (int i = 0; i < kSeedCount; ++i) {
            const uint32_t seed = seedOf(i);
            const Rendered a = renderScene("dr-mis-bound.rib", rayOptions(), seedLine(seed));
            SeamScope loSeam;
            DR_CHECK(loSeam.addQuad(&noEval.table, 0x1002));
            const Rendered b = renderWithSeam("dr-mis-seam.rib", seed, loSeam);
            SeamScope miSeam;
            DR_CHECK(miSeam.addQuad(&withEval.table, 0x1003));
            const Rendered c = renderWithSeam("dr-mis-seam.rib", seed, miSeam);
            if (i == 0) {
                checkRendered("MisAgreement A (bound light, MIS)", a, kSize * kSize);
                checkRendered("MisAgreement B (rect, light only)", b, kSize * kSize);
                checkRendered("MisAgreement C (rect, MIS)", c, kSize * kSize);
                DR_CHECK_INT(countWarnings(b.result, "is sampled without MIS"), 1);
                DR_CHECK_INT(countWarnings(c.result, "is sampled without MIS"), 0);
                DR_CHECK_INT(countWarnings(a.result, "is sampled without MIS"), 0);
            }
            mis.push_back(meanOf(a.result));
            light.push_back(meanOf(b.result));
            seamMis.push_back(meanOf(c.result));
        }
        checkAgreement("bound light (MIS) against rect light-only", mis, light);
        checkAgreement("rect (MIS) against rect light-only", seamMis, light);
    }

    // ---- Mis -------------------------------------------------------------------------------------------------------------------------------------------

    void sectionMis() {
        // the bound light's closed forms with the BSDF companion active (the light strategy alone was Phase 3's)
        {
            bool first = true;
            const double expected = expectedMean([](double x, double y) { return quadPlane(x, y, kKd, kI, kHeight, 1.0, 1.0); });
            std::printf("Mis: the diffuse bound quad, closed form mean %.6f\n", expected);
            DR_MC_CHECK_SEEDS("MIS: the bound quad over a diffuse plane, mean pixel", [&](uint32_t seed) {
                const Rendered r = renderScene("dr-plane-quad.rib", rayOptions(), seedLine(seed));
                if (first) {
                    first = false;
                    checkRendered("Mis diffuse bound quad", r, kSize * kSize);
                }
                return meanOf(r.result);
            }, expected);
        }
        {
            bool first = true;
            const double expected = expectedMean([](double x, double y) { return quadPlaneOccluded(x, y, kKd, kI, kHeight, 1.0, 1.0, 0.125, 0.25); });
            std::printf("Mis: the flagged plate, closed form mean %.6f\n", expected);
            DR_MC_CHECK_SEEDS("MIS: the flagged plate's soft shadow, mean pixel", [&](uint32_t seed) {
                const Rendered r = renderScene("dr-quad-occ-flagged.rib", rayOptions(), seedLine(seed));
                if (first) {
                    first = false;
                    checkRendered("Mis flagged plate", r, kSize * kSize);
                }
                return meanOf(r.result);
            }, expected);
        }
        // a flagged plate across every direction to the quad: both strategies see the plate, the radiance is exactly 0 (a glossy plane: the BSDF strategy carries most of the weight)
        {
            const Rendered lit = renderScene("dr-mis-bound.rib", rayOptions(), seedLine(seedOf(0)));
            const Rendered blocked = renderScene("dr-mis-bound-blocked.rib", rayOptions(), seedLine(seedOf(0)));
            const bool ok = checkRendered("Mis glossy bound quad (no plate)", lit, kSize * kSize);
            DR_CHECK_INT(blocked.result.errors, 0);
            DR_CHECK(blocked.renders > 0);
            DR_CHECK_INT(litPixels(blocked.result), 0);
            double worst = 0;
            for (int c = 0; c < 3; ++c)
                for (int y = 0; y < kSize; ++y)
                    for (int x = 0; x < kSize; ++x)
                        worst = std::max(worst, (double)std::fabs(pixelAt(blocked.result, x, y, c)));
            std::printf("Mis: a flagged plate across the quad: largest pixel %.3e (unblocked glossy mean %.6f)\n", worst, ok ? meanOf(lit.result) : 0.0);
            DR_CHECK(worst == 0.0);
        }
        // the services recorder
        {
            rec().reset();
            const Rendered r = renderSpy("dr-mis-bound.rib", rayOptions(), seedLine(seedOf(0)));
            checkRendered("Mis recorder", r, kSize * kSize);
            Recorder &R = rec();
            std::printf("Mis recorder: %ld sampleLight and %ld evalLight calls, %ld light entries and %ld eval entries checked; worst density deviation %.3e, worst cross-strategy deviation %.3e, "
                        "worst weight deviation %.3e over %ld weights (%ld strictly between 0.02 and 0.98); %ld BSDF samples (%ld checked against the density), worst %.3e\n",
                        R.sampleCalls, R.evalCalls, R.lightEntries, R.evalEntries, R.worstDensity, R.worstCross, R.worstWeight, R.weightsChecked, R.weightsMixed, R.bsdfSamples,
                        R.bsdfCheckedSamples, R.worstBsdf);
            DR_CHECK(R.sampleCalls > 0 && R.evalCalls > 0);
            DR_CHECK(R.lightEntries > 1000 && R.evalEntries > 100); // the body ran: both strategies met the bound light
            DR_CHECK_INT((int)R.densityBad, 0);
            DR_CHECK_INT((int)R.crossBad, 0);
            DR_CHECK_INT((int)R.weightBad, 0);
            DR_CHECK_INT((int)R.bsdfBad, 0);
            DR_CHECK(R.bsdfCheckedSamples > 100);
            DR_CHECK(R.weightsMixed > 50); // the weights are not all 0 or 1: the overlap of the two densities is what the test looks at
        }
    }

    // ---- DeltaLobe -------------------------------------------------------------------------------------------------------------------------------------

    void sectionDeltaLobe() {
        const double F = 0.04; // Fresnel at normal incidence for ior 1.5, ((1.5 - 1) / (1.5 + 1))^2
        const double expected = kPi * F * kI;
        const Rendered r = renderScene("dr-mis-delta.rib", rayOptions(), seedLine(seedOf(0)));
        const Rendered card = renderScene("dr-mis-delta-card.rib", rayOptions(), seedLine(seedOf(0)));
        const bool ok = checkRendered("DeltaLobe mirror", r, kSize * kSize);
        const bool okCard = checkRendered("DeltaLobe mirror with a card", card, kSize * kSize);
        if (ok) {
            double worst = 0;
            for (int y = 0; y < kSize; ++y)
                for (int x = 0; x < kSize; ++x)
                    for (int c = 0; c < 3; ++c)
                        worst = std::max(worst, std::fabs((double)pixelAt(r.result, x, y, c) - expected) / expected);
            std::printf("DeltaLobe: the mirror shows pi F I = %.7f; largest relative deviation %.3e (limit %.1e), mean %.7f\n", expected, worst, kDeltaRelTolerance, meanOf(r.result));
            DR_CHECK(worst <= kDeltaRelTolerance);
            // one notice per frame: the delta lobe shows emitters only
            DR_CHECK_INT(countWarnings(r.result, "has a delta lobe"), 1);
        }
        // the sampled direction is traced only to find the emitter: a lit, camera-invisible card across the mirror direction changes nothing
        if (ok && okCard)
            DR_CHECK(DR_CHECK_IMAGES("a lit card across the mirror direction does not show", r.result, card.result, kSize * kSize, 0.0));
        // with both lobes every seed's frame mean is pi F(1, 3) I: the lobe pick is a stratified draw (spec 039), so the 30 frame means differ by float rounding only and
        // mcStats' 5 sigma / sqrt(N) is degenerate here; the rule is the one-lobe row's relative limit per seed (a post-measurement change the maintainer approved on 2026-12-16, validation.md T134)
        {
            const double mean = kPi * 0.25 * kI;
            std::printf("DeltaLobe: dielectric ior 3, both lobes: pi F I = %.6f\n", mean);
            double worstSeed = 0;
            for (int i = 0; i < directtest::kSeedCount; ++i) {
                const Rendered d = renderScene("dr-mis-dielectric.rib", rayOptions(), seedLine(seedOf(i)));
                if (i == 0)
                    checkRendered("DeltaLobe dielectric", d, kSize * kSize);
                worstSeed = std::max(worstSeed, std::fabs(meanOf(d.result) - mean) / mean);
            }
            std::printf("DeltaLobe: the dielectric (both lobes), %d seeds: largest relative deviation of a frame mean %.3e (limit %.1e)\n", directtest::kSeedCount, worstSeed, kDeltaRelTolerance);
            DR_CHECK(worstSeed <= kDeltaRelTolerance);
        }
        // the recorder's counts: the integrator asked the light along the BSDF direction and probed each entry it kept; it traced nothing else (the services table has no ray function)
        {
            rec().reset();
            const Rendered s = renderSpy("dr-mis-delta.rib", rayOptions(), seedLine(seedOf(0)));
            checkRendered("DeltaLobe recorder", s, kSize * kSize);
            Recorder &R = rec();
            std::printf("DeltaLobe recorder: %ld sampleLight, %ld evalLight, %ld visibility calls, %ld notice calls with %zu distinct key(s)\n", R.sampleCalls, R.evalCalls, R.visibilityCalls, R.noticeCalls,
                        R.noticeKeys.size());
            DR_CHECK(R.evalCalls > 0);
            DR_CHECK(R.visibilityCalls <= R.sampleCalls + R.evalCalls);
            // the integrator's notice keys: the delta lobe's, and the default ambient light's (the scenes light nothing else), and no "without MIS" key (the bound light has the slot);
            // the service reports each once per frame (the warning count above)
            for (const std::string &k : R.noticeKeys)
                DR_CHECK(k == "direct:delta-lobe" || k == "direct:ambient");
            DR_CHECK(R.noticeKeys.count("direct:delta-lobe") == 1);
        }
    }

    // ---- NoEvalDirectNotice ----------------------------------------------------------------------------------------------------------------------------

    void sectionNoEvalDirectNotice() {
        KindCopy a("rect", "rect_noeval_a", false), b("rect", "rect_noeval_b", false), control("rect", "rect", true);
        SeamScope seam;
        DR_CHECK(seam.addQuad(&a.table, 0x1011, 5.0f));
        DR_CHECK(seam.addQuad(&b.table, 0x1012, 5.0f));
        DR_CHECK(seam.addQuad(&control.table, 0x1013, 5.0f));
        const Rendered r = renderWithSeam("dr-mis-seam.rib", seedOf(0), seam);
        checkRendered("NoEvalDirectNotice", r, kSize * kSize);
        const int total = countWarnings(r.result, "is sampled without MIS");
        const int na = countWarnings(r.result, "light kind \"rect_noeval_a\" is sampled without MIS");
        const int nb = countWarnings(r.result, "light kind \"rect_noeval_b\" is sampled without MIS");
        const int nc = countWarnings(r.result, "light kind \"rect\" is sampled without MIS");
        std::printf("NoEvalDirectNotice: %d notice(s) in all: rect_noeval_a %d, rect_noeval_b %d, rect (with the slot) %d\n", total, na, nb, nc);
        DR_CHECK_INT(total, 2);
        DR_CHECK_INT(na, 1);
        DR_CHECK_INT(nb, 1);
        DR_CHECK_INT(nc, 0);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string hider = argc > 2 ? argv[2] : "";
    if (!selectHider(hider)) {
        std::printf("usage: test_mis_end_to_end <MisAgreement|Mis|DeltaLobe|NoEvalDirectNotice> <reyes|zbuffer|raytrace>\n");
        return 2;
    }
    if (which == "MisAgreement")
        sectionMisAgreement();
    else if (which == "Mis")
        sectionMis();
    else if (which == "DeltaLobe")
        sectionDeltaLobe();
    else if (which == "NoEvalDirectNotice")
        sectionNoEvalDirectNotice();
    else {
        std::printf("usage: test_mis_end_to_end <MisAgreement|Mis|DeltaLobe|NoEvalDirectNotice> <reyes|zbuffer|raytrace>\n");
        return 2;
    }
    return DR_RESULT(("Direct_" + which + "_" + hider).c_str());
}
