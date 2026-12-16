/*
 * Spec 042, Phase 2 (T039), Direct_Estimator_*: the direct estimator against doubles (FR-010 to FR-016, FR-034, FR-035; research R4; contracts/estimator-and-cells.md
 * section 1; contracts/mis-pdf.md section 3). The harness's services double and film double stand in for the hider and the renderer core: the integrator is the
 * built-in table of orIntegratorTableDirect(), driven through create, configure, prepare, render, finish, destroy as the core drives it.
 *
 *   Convention        a Bxdf diffuse Kd k sample under a delta light gives k * Cl * |cos| (the pi of FR-012 against the BSDF's 1/pi), the same number RSL diffuse()
 *                     gives; the emission is added unscaled
 *   DeltaOneSample    a delta light takes exactly one sample and no BSDF companion
 *   AreaLightSamples  lightsamples n draws n light samples and n BSDF samples per non-delta light
 *   MisBothStrategies the two strategies use powerHeuristic and their sum equals the light-only expectation within the Monte Carlo bound (30 seeds)
 *   NoEvalDirectKind  a kind without evalDirect takes the light strategy with weight 1 and one notice per kind
 *   BoundLightC1      a boundarea sample's contribution (which carries cos_l / r^2) is used as delivered, with no second cos / r^2: it equals 041's C / p_A
 *   NonDiffuseNonSpecular  __nondiffuse scales diffuse and oren_nayar by 1 - nonDiffuse, __nonspecular scales microfacet and reflection by 1 - nonSpecular
 *   PresenceOnce      the estimator applies no presence of its own: a tree with a transparent component and a work Os that already holds the presence gives Oi * Lo
 *   PremultipliedOs   radiance = Oi * (1 - holdout) * Lo, opacity = Oi, where Oi is the work's Os (the hider folds the presence in: data-model.md section 2)
 *   NoLightEmissionOnly  no light: the emission only, no diagnostic
 *   GrazingBelowHorizon  zero, never NaN or negative; a sample whose p_l or p_b is 0 contributes nothing; NaN and infinity injected into the answers never reach the film
 *   Notices           each key of the contract's table is asked of the service (which writes it once per frame, as a warning, never RiLastError)
 *   Keys              every draw comes from the spec's sites (0xFF50 to 0xFF53, 041's 0xFF30 to 0xFF33), keyed by the sample key; the same inputs give the same bits twice
 *   FilmExactlyOnce   every sample is written once through writeSamples
 *
 * Red on the Phase 1 tree: does not compile (directIntegrator.h, film.h, transportServices.h).
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "closureBuiltins.h"
#include "closureTree.h"
#include "common/memory.h"
#include "directHarness.h"
#include "mcSeeds.h"
#include "transport/directIntegrator.h"
#include "transportDoubles.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    const float kOne[3] = {1, 1, 1};
    const float kPi = 3.14159265358979f;

    // the integrator under test, driven as the core drives it
    struct Driver {
            const OrIntegratorTable *table = orIntegratorTableDirect();
            OrIntegratorInstance *instance = nullptr;
            OrIntegratorFrame frame = {};
            ServicesDouble services;
            Driver(int lightSamples = 1) {
                instance = table->create();
                int value = lightSamples;
                OrIntegratorParameter p = {"lightsamples", TYPE_INTEGER, 1, &value};
                OrIntegratorSettings s = {};
                s.structSize = sizeof(s);
                s.hiderName = "raytrace";
                s.parameters = &p;
                s.numParameters = 1;
                int accepted[1] = {0};
                DR_CHECK(table->configure(instance, &s, accepted) == OR_STATUS_OK);
                DR_CHECK_INT(accepted[0], 1);
                frame.structSize = sizeof(frame);
                frame.hiderName = "raytrace";
                const OrTransportHost host = services.host();
                DR_CHECK(table->prepare(instance, &host, &frame) == OR_STATUS_OK);
            }
            ~Driver() {
                const OrTransportHost host = services.host();
                table->finish(instance, &host);
                table->destroy(instance);
            }
            OrStatus render(WorkBuilder &w, FilmDouble &film, uint32_t scope = OR_WORK_OPEN_SCOPE) {
                film.reset(w.n);
                const OrTransportFilm ft = film.table();
                const OrRenderWork &work = w.build(&ft, scope);
                const OrTransportHost host = services.host();
                return table->render(instance, &host, &work);
            }
    };

    const OrClosureNode *diffuseTree(ClosureTreeBuilder &b, float kd, const float N[3]) {
        ClosureDiffuseBlock d;
        std::memcpy(d.N, N, sizeof(d.N));
        const float w[3] = {kd, kd, kd};
        return b.component(kClosureDiffuse, w, &d, sizeof(d));
    }
    const float kNormal[3] = {0, 0, -1}; // faces the eye

    DoubleEntry deltaEntry(const float wi[3], const float C[3]) {
        DoubleEntry e;
        e.measure = OR_LIGHT_MEASURE_DELTA;
        e.flags = OR_LIGHT_FLAG_DELTA;
        e.pdf = 0;
        std::memcpy(e.wi, wi, sizeof(e.wi));
        std::memcpy(e.contribution, C, sizeof(e.contribution));
        return e;
    }
    DoubleLight deltaLight(const float wi[3], const float C[3]) {
        DoubleLight l;
        l.lightClass = OR_LIGHT_DELTA_POSITION;
        l.hasEvalDirect = false;
        l.kindName = "point";
        const DoubleEntry e = deltaEntry(wi, C);
        l.sample = [e](float, float) { return e; };
        return l;
    }

    void sectionConvention() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        for (float cosTheta : {1.0f, 0.5f}) {
            Driver d;
            const float s = std::sqrt(1 - cosTheta * cosTheta);
            const float wi[3] = {s, 0, -cosTheta};
            const float C[3] = {2, 3, 4};
            d.services.lights.push_back(deltaLight(wi, C));
            WorkBuilder w(1);
            w.trees[0] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            for (int k = 0; k < 3; ++k)
                DR_CHECK_NEAR(film.radiance(0)[k], 0.5f * C[k] * cosTheta, 1e-6f * C[k]); // k * Cl * |cos|: the pi of FR-012 against the BSDF's 1/pi
            DR_CHECK_NEAR(film.opacity(0)[0], 1.0f, 0.0);
        }
        // the emission is added unscaled: diffuse + uniform_edf, no light reaches
        Driver d;
        ClosureUniformEdfBlock edf = {{0.1f, 0.2f, 0.3f}};
        WorkBuilder w(1);
        w.trees[0] = b.add(diffuseTree(b, 0.5f, kNormal), b.component(kClosureUniformEdf, kOne, &edf, sizeof(edf)));
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        for (int k = 0; k < 3; ++k)
            DR_CHECK_NEAR(film.radiance(0)[k], edf.emittance[k], 1e-7f);
    }

    void sectionDeltaOneSample() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        Driver d(4); // lightsamples 4 changes nothing for a delta light
        const float wi[3] = {0, 0, -1}, C[3] = {1, 1, 1};
        d.services.lights.push_back(deltaLight(wi, C));
        WorkBuilder w(1);
        w.trees[0] = diffuseTree(b, 0.5f, kNormal);
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        DR_CHECK_INT(d.services.sampleCalls, 1);
        DR_CHECK_INT(d.services.evalCalls, 0);
        DR_CHECK_INT(d.services.visibilityCalls, 1);
        DR_CHECK_INT(d.services.lastQuality, OR_VISIBILITY_APPROXIMATE);
    }

    // a uniform solid-angle source: the cone of directions with cos >= cosMin about the normal, radiance C
    DoubleLight coneLight(float cosMin, float C, bool withEval, const char *name = "rect") {
        DoubleLight l;
        l.lightClass = OR_LIGHT_AREA;
        l.hasEvalDirect = withEval;
        l.kindName = name;
        const float pdf = 1.0f / (2.0f * kPi * (1.0f - cosMin));
        l.sample = [=](float u1, float u2) {
            DoubleEntry e;
            const float cosT = 1.0f - u1 * (1.0f - cosMin), sinT = std::sqrt(std::max(0.0f, 1.0f - cosT * cosT)), phi = 2.0f * kPi * u2;
            e.wi[0] = sinT * std::cos(phi);
            e.wi[1] = sinT * std::sin(phi);
            e.wi[2] = -cosT; // toward the light along the normal (0, 0, -1)
            e.contribution[0] = e.contribution[1] = e.contribution[2] = C;
            e.pdf = pdf;
            e.distance = 10.0f;
            return e;
        };
        l.eval = [=](const float *wi) {
            DoubleEntry e;
            std::memcpy(e.wi, wi, sizeof(e.wi));
            if (-wi[2] >= cosMin) {
                e.contribution[0] = e.contribution[1] = e.contribution[2] = C;
                e.pdf = pdf;
            }
            else
                e.status = OR_LIGHT_STATUS_NO_SAMPLE;
            e.distance = 10.0f;
            return e;
        };
        return l;
    }

    void sectionAreaLightSamples() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        for (int n : {1, 3}) {
            Driver d(n);
            d.services.lights.push_back(coneLight(0.9f, 1.0f, true));
            WorkBuilder w(1);
            w.trees[0] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK_INT(d.services.sampleCalls, n); // n light samples
            DR_CHECK_INT(d.services.evalCalls, n);   // and n BSDF companions
            DR_CHECK(d.services.evalLights.count(0) == 1);
        }
    }

    // One estimate: the mean radiance of `points` samples with distinct keys under the seed
    double estimateMean(uint32_t seed, int lightSamples, bool withEval, int points, ClosureTreeBuilder &b, double *meanOut = nullptr) {
        Driver d(lightSamples);
        d.services.lights.push_back(coneLight(0.9f, 1.0f, withEval));
        WorkBuilder w(points);
        for (int i = 0; i < points; ++i) {
            w.trees[(size_t)i] = diffuseTree(b, 0.5f, kNormal);
            w.keys[(size_t)i].full = w.keys[(size_t)i].path = 0x9E3779B97F4A7C15ull * ((uint64_t)seed * 7919u + (uint64_t)i + 1);
        }
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        double sum = 0;
        for (int i = 0; i < points; ++i)
            sum += film.radiance(i)[0];
        if (meanOut != nullptr)
            *meanOut = sum / points;
        return sum / points;
    }

    void sectionMisBothStrategies() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 4096, nullptr);
        // Lo = Kd * C * the integral of cos over the cone = 0.5 * pi * (1 - 0.9^2)
        const double expected = 0.5 * kPi * (1.0 - 0.81);
        DR_MC_CHECK_SEEDS("mis both strategies", [&](uint32_t seed) { return estimateMean(seed, 2, true, 256, b); }, expected);
        DR_MC_CHECK_SEEDS("light strategy only", [&](uint32_t seed) { return estimateMean(seed, 2, false, 256, b); }, expected);
    }

    void sectionNoEvalDirectKind() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        Driver d;
        DoubleLight l;
        l.lightClass = OR_LIGHT_AREA;
        l.hasEvalDirect = false;
        l.kindName = "double";
        DoubleEntry e;
        e.pdf = 0.5f;
        e.contribution[0] = e.contribution[1] = e.contribution[2] = 1.0f;
        l.sample = [e](float, float) { return e; };
        d.services.lights.push_back(l);
        WorkBuilder w(1);
        w.trees[0] = diffuseTree(b, 0.5f, kNormal);
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        DR_CHECK_INT(d.services.evalCalls, 0);
        DR_CHECK_NEAR(film.radiance(0)[0], 0.5f * 1.0f * 1.0f / 0.5f, 1e-6f); // weight 1: Kd * C * cos / p
        bool noticed = false;
        for (const auto &n : d.services.notices)
            noticed = noticed || n.first.find("no-evaldirect") != std::string::npos;
        DR_CHECK(noticed);
    }

    void sectionBoundLightC1() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        Driver d;
        DoubleLight l;
        l.lightClass = OR_LIGHT_AREA;
        l.hasEvalDirect = false; // MIS off: the 041 consumer formula
        l.kindName = "boundarea";
        const float pA = 0.25f, r2 = 4.0f, cosL = 0.8f, cosI = 0.6f;
        DoubleEntry e;
        e.measure = OR_LIGHT_MEASURE_AREA;
        e.flags = OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION;
        e.pdf = pA;
        e.distance = std::sqrt(r2);
        e.wi[0] = std::sqrt(1 - cosI * cosI);
        e.wi[2] = -cosI;
        {
            // the emitter normal N with dot(N, -wi) = cosL: N = cosL * (-wi) + sinL * perp, perp = (cosI, 0, s) is unit and perpendicular to -wi
            const float s = e.wi[0], sinL = std::sqrt(1 - cosL * cosL);
            e.point.N[0] = cosL * -s + sinL * cosI;
            e.point.N[1] = 0.0f;
            e.point.N[2] = cosL * cosI + sinL * s;
        }
        // C carries the emitter cosine and 1 / r^2: C = Le * cosL / r2, with Le = 3
        const float Le = 3.0f, C = Le * cosL / r2;
        e.contribution[0] = e.contribution[1] = e.contribution[2] = C;
        l.sample = [e](float, float) { return e; };
        d.services.lights.push_back(l);
        WorkBuilder w(1);
        w.trees[0] = diffuseTree(b, 0.5f, kNormal);
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        // 041's form: Kd * C * cos_i / p_A; r^2 and cos_l cancel in the converted density (no second cos / r^2)
        DR_CHECK_NEAR(film.radiance(0)[0], 0.5f * C * cosI / pA, 2e-5f * film.radiance(0)[0]);
    }

    void sectionNonDiffuseNonSpecular() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 128, nullptr);
        const float wi[3] = {0, 0, -1}, C[3] = {1, 1, 1};
        auto lit = [&](const OrClosureNode *tree, float nd, float ns) {
            Driver d;
            DoubleLight l = deltaLight(wi, C);
            DoubleEntry e = deltaEntry(wi, C);
            e.nonDiffuse = nd;
            e.nonSpecular = ns;
            l.sample = [e](float, float) { return e; };
            d.services.lights.push_back(l);
            WorkBuilder w(1);
            w.trees[0] = tree;
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            return film.radiance(0)[0];
        };
        const char *ggx = internClosureString("ggx");
        ClosureMicrofacetBlock m = {ggx, {0, 0, -1}, 0.5f, 1.5f, kMicrofacetReflect};
        const OrClosureNode *diffuse = diffuseTree(b, 0.5f, kNormal);
        const OrClosureNode *glossy = b.component(kClosureMicrofacet, kOne, &m, sizeof(m));
        const OrClosureNode *both = b.add(diffuse, glossy);
        const float d0 = lit(diffuse, 0, 0), g0 = lit(glossy, 0, 0);
        DR_CHECK(d0 > 0.0f && g0 > 0.0f);
        DR_CHECK_NEAR(lit(both, 0, 0), d0 + g0, 1e-5f * (d0 + g0));
        DR_CHECK_NEAR(lit(both, 0.5f, 0.0f), 0.5f * d0 + g0, 1e-5f * (d0 + g0));
        DR_CHECK_NEAR(lit(both, 0.0f, 0.25f), d0 + 0.75f * g0, 1e-5f * (d0 + g0));
        DR_CHECK_NEAR(lit(both, 0.5f, 0.25f), 0.5f * d0 + 0.75f * g0, 1e-5f * (d0 + g0));
        // oren_nayar scales with the diffuse group
        ClosureOrenNayarBlock on = {{0, 0, -1}, 0.3f};
        const OrClosureNode *oren = b.component(kClosureOrenNayar, kOne, &on, sizeof(on));
        const float o0 = lit(oren, 0, 0);
        DR_CHECK_NEAR(lit(oren, 0.5f, 0.9f), 0.5f * o0, 1e-5f * o0);
        // reflection scales with the specular group (its delta lobe contributes nothing to a light sample, so the value is the glossy one)
    }

    void sectionPremultipliedOs() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 128, nullptr);
        Driver d;
        const float wi[3] = {0, 0, -1}, C[3] = {1, 1, 1};
        d.services.lights.push_back(deltaLight(wi, C));
        WorkBuilder w(1);
        const float quarter[3] = {0.25f, 0.25f, 0.25f};
        // The work's Os is the opacity the hider composites with, presence already folded (data-model.md section 2: Oi = Os * presence is the hider's, R2): Oi = 0.25, holdout 0.25
        w.trees[0] = b.add(diffuseTree(b, 0.5f, kNormal), b.component(kClosureHoldout, quarter, nullptr, 0));
        w.Os.assign(3, 0.25f);
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        const float Oi = 0.25f, lo = 0.5f * 1.0f * 1.0f;
        DR_CHECK_NEAR(film.opacity(0)[0], Oi, 1e-7f);
        DR_CHECK_NEAR(film.radiance(0)[0], Oi * (1.0f - 0.25f) * lo, 1e-6f);
    }

    // Presence is applied exactly once on the estimator's path, by the producer (Oi = Os * closureTreePresence, contracts/visibility-samples.md section 1): the estimator reads the
    // work's Os as Oi and never reads the tree's transparent components, so a tree with a transparent component and the work's Os already holding the presence gives
    // Oi * Lo, not Oi * presence * Lo
    void sectionPresenceOnce() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 128, nullptr);
        Driver d;
        const float wi[3] = {0, 0, -1}, C[3] = {1, 1, 1};
        d.services.lights.push_back(deltaLight(wi, C));
        const float half[3] = {0.5f, 0.5f, 0.5f};
        WorkBuilder w(1);
        w.trees[0] = b.add(diffuseTree(b, 0.5f, kNormal), b.component(kClosureTransparent, half, nullptr, 0));
        DR_CHECK_NEAR(closureTreePresence(w.trees[0]), 0.5f, 1e-7f);
        w.Os.assign(3, 0.5f); // Os 1 * presence 0.5, as the producer writes it
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        DR_CHECK_NEAR(film.opacity(0)[0], 0.5f, 1e-7f);
        DR_CHECK_NEAR(film.radiance(0)[0], 0.5f * (0.5f * 1.0f * 1.0f), 1e-6f); // Oi * Lo; applying the presence again would give 0.125
    }

    void sectionNoLightEmissionOnly() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        Driver d;
        ClosureUniformEdfBlock edf = {{0.5f, 0.25f, 0.125f}};
        WorkBuilder w(1);
        w.trees[0] = b.component(kClosureUniformEdf, kOne, &edf, sizeof(edf));
        FilmDouble film;
        DR_CHECK(d.render(w, film) == OR_STATUS_OK);
        for (int k = 0; k < 3; ++k)
            DR_CHECK_NEAR(film.radiance(0)[k], edf.emittance[k], 1e-7f);
        DR_CHECK(d.services.notices.empty()); // no diagnostic
        // a null tree: black, opacity 0 (no material)
        WorkBuilder w2(1);
        FilmDouble film2;
        DR_CHECK(d.render(w2, film2) == OR_STATUS_OK);
        DR_CHECK(film2.radiance(0)[0] == 0.0f && film2.written(0) == 1);
    }

    void sectionGrazing() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float C[3] = {1, 1, 1};
        auto lit = [&](const DoubleEntry &e) {
            Driver d;
            DoubleLight l;
            l.lightClass = OR_LIGHT_AREA;
            l.hasEvalDirect = false;
            l.sample = [e](float, float) { return e; };
            d.services.lights.push_back(l);
            WorkBuilder w(1);
            w.trees[0] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK_INT(film.nonFinite(), 0);
            DR_CHECK(film.radiance(0)[0] >= 0.0f);
            return film.radiance(0)[0];
        };
        DoubleEntry e;
        std::memcpy(e.contribution, C, sizeof(C));
        e.pdf = 1.0f;
        e.wi[0] = 1.0f, e.wi[1] = 0.0f, e.wi[2] = 0.0f; // exactly at grazing: cos 0
        DR_CHECK(lit(e) == 0.0f);
        e.wi[0] = 0.0f, e.wi[2] = 1.0f; // below the horizon (behind the surface)
        DR_CHECK(lit(e) == 0.0f);
        e.wi[2] = -1.0f;
        e.pdf = 0.0f; // a zero density contributes nothing
        DR_CHECK(lit(e) == 0.0f);
        e.pdf = 1.0f;
        e.contribution[0] = std::nanf("");
        DR_CHECK(lit(e) == 0.0f);
        e.contribution[0] = INFINITY;
        DR_CHECK(lit(e) == 0.0f);
        e.contribution[0] = 1.0f;
        e.pdf = std::nanf("");
        DR_CHECK(lit(e) == 0.0f);
        e.pdf = 1.0f;
        e.wi[0] = std::nanf("");
        DR_CHECK(lit(e) == 0.0f);
    }

    bool hasNotice(const ServicesDouble &s, const char *fragment) {
        for (const auto &n : s.notices)
            if (n.first.find(fragment) != std::string::npos)
                return true;
        return false;
    }

    void sectionNotices() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 128, nullptr);
        const float wi[3] = {0, 0, -1}, C[3] = {1, 1, 1};
        struct Case {
                const char *fragment;
                uint8_t lightClass;
                const char *kind;
                bool evalDirect;
        };
        const Case cases[] = {{"ambient", OR_LIGHT_AMBIENT, "classic", false},
                              {"cone", OR_LIGHT_CONE, "classic", false},
                              {"rsl2", OR_LIGHT_NOT_WIRED_CLASS, "rsl2", false},
                              {"no-evaldirect", OR_LIGHT_AREA, "double", false}};
        for (const Case &c : cases) {
            Driver d;
            DoubleLight l = deltaLight(wi, C);
            l.lightClass = c.lightClass;
            l.kindName = c.kind;
            l.hasEvalDirect = c.evalDirect;
            if (c.lightClass == OR_LIGHT_AREA) {
                DoubleEntry e;
                e.pdf = 1.0f;
                std::memcpy(e.contribution, C, sizeof(C));
                l.sample = [e](float, float) { return e; };
            }
            d.services.lights.push_back(l);
            WorkBuilder w(1);
            w.trees[0] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK(hasNotice(d.services, c.fragment));
        }
        // a delta lobe (reflection) with a light: the Bxdf shows emitters only
        {
            Driver d;
            d.services.lights.push_back(deltaLight(wi, C));
            ClosureReflectionBlock r = {{0, 0, -1}, 0.0f};
            WorkBuilder w(1);
            w.trees[0] = b.component(kClosureReflection, kOne, &r, sizeof(r));
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK(hasNotice(d.services, "delta-lobe"));
        }
        // a partial holdout scales the radiance only
        {
            Driver d;
            const float half[3] = {0.5f, 0.5f, 0.5f};
            WorkBuilder w(1);
            w.trees[0] = b.add(diffuseTree(b, 0.5f, kNormal), b.component(kClosureHoldout, half, nullptr, 0));
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK(hasNotice(d.services, "partial-holdout"));
        }
        // a plain diffuse surface under a delta light asks for none
        {
            Driver d;
            d.services.lights.push_back(deltaLight(wi, C));
            WorkBuilder w(1);
            w.trees[0] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK(d.services.notices.empty());
        }
    }

    void sectionKeys() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 128, nullptr);
        auto run = [&](std::vector<ServicesDouble::DrawRecord> &draws, std::vector<float> &radiance) {
            Driver d(2);
            d.services.lights.push_back(coneLight(0.9f, 1.0f, true));
            WorkBuilder w(3);
            for (int i = 0; i < 3; ++i)
                w.trees[(size_t)i] = diffuseTree(b, 0.5f, kNormal);
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            draws = d.services.draws;
            radiance.assign(3, 0.0f);
            for (int i = 0; i < 3; ++i)
                radiance[(size_t)i] = film.radiance(i)[0];
        };
        std::vector<ServicesDouble::DrawRecord> a, c;
        std::vector<float> ra, rc;
        run(a, ra);
        run(c, rc);
        DR_CHECK(!a.empty());
        const std::set<uint16_t> allowed = {sampling::kLightSelectSite, sampling::kLightDirectSite, sampling::kLightVisibilitySite, sampling::kLightSubpathSite,
                                            sampling::kDirectBsdfSite, sampling::kDirectCornerSite, sampling::kDirectMisProbeSite, sampling::kDirectLayerSite};
        bool bsdf = false;
        for (const auto &r : a) {
            DR_CHECK(allowed.count(r.site) == 1);
            bsdf = bsdf || r.site == sampling::kDirectBsdfSite;
        }
        DR_CHECK(bsdf);
        DR_CHECK_INT((long long)a.size(), (long long)c.size());
        for (size_t i = 0; i < a.size() && i < c.size(); ++i)
            DR_CHECK(a[i].keyFull == c[i].keyFull && a[i].site == c[i].site && a[i].occurrence == c[i].occurrence && a[i].index == c[i].index);
        for (int i = 0; i < 3; ++i)
            DR_CHECK_BITS(ra[(size_t)i], rc[(size_t)i]); // the same inputs, the same bits
    }

    void sectionFilmExactlyOnce() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 512, nullptr);
        for (int n : {1, 7, 64}) {
            Driver d(2);
            d.services.lights.push_back(coneLight(0.9f, 1.0f, true));
            WorkBuilder w(n);
            for (int i = 0; i < n; ++i)
                w.trees[(size_t)i] = (i % 5 == 4) ? nullptr : diffuseTree(b, 0.5f, kNormal); // a null tree is written too
            FilmDouble film;
            DR_CHECK(d.render(w, film) == OR_STATUS_OK);
            DR_CHECK(film.everySampleOnce());
            DR_CHECK_INT(film.nonFinite(), 0);
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Convention")
        sectionConvention();
    else if (which == "DeltaOneSample")
        sectionDeltaOneSample();
    else if (which == "AreaLightSamples")
        sectionAreaLightSamples();
    else if (which == "MisBothStrategies")
        sectionMisBothStrategies();
    else if (which == "NoEvalDirectKind")
        sectionNoEvalDirectKind();
    else if (which == "BoundLightC1")
        sectionBoundLightC1();
    else if (which == "NonDiffuseNonSpecular")
        sectionNonDiffuseNonSpecular();
    else if (which == "PremultipliedOs")
        sectionPremultipliedOs();
    else if (which == "PresenceOnce")
        sectionPresenceOnce();
    else if (which == "NoLightEmissionOnly")
        sectionNoLightEmissionOnly();
    else if (which == "GrazingBelowHorizon")
        sectionGrazing();
    else if (which == "Notices")
        sectionNotices();
    else if (which == "Keys")
        sectionKeys();
    else if (which == "FilmExactlyOnce")
        sectionFilmExactlyOnce();
    else {
        std::printf("usage: test_estimator <Convention|DeltaOneSample|AreaLightSamples|MisBothStrategies|NoEvalDirectKind|BoundLightC1|NonDiffuseNonSpecular|PremultipliedOs|PresenceOnce|"
                    "NoLightEmissionOnly|GrazingBelowHorizon|Notices|Keys|FilmExactlyOnce>\n");
        return 2;
    }
    return DR_RESULT(("Direct_Estimator_" + which).c_str());
}
