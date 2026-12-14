/*
 * Spec 041, Phase 10: what the bound light's emission tests share (contracts/classic-adapter.md "The state an emission run uses", light-service.md "Emission estimators").
 * Header only; included by the programs that run inside a shading call (a consumer hook) or from a hider's rendering loop with no shading call at all.
 *
 *   StateSnapshot, checkSame
 *                    everything an emission run must put back: the current state pointer and its fields (the counts, the tag buffer, the lights, the published pointers, the locals), `inShadow`,
 *                    the draw cursor and its dimension, the length of the free state list and the thread arena's top. A snapshot with no current state holds only the context's own fields.
 *   makeQuery        n samples' worth of draws, shutter fractions and subpath keys (lightkeys::subpathRoot(frame, seed, index).full), from a fixed-seed generator
 *   ask              sampleEmission, then pdfEmission and evalEmission at the samples' own points and directions (when every sample is a sample), with everything kept
 *   sameAnswer       two asks, bit for bit, field by field
 */
#ifndef TESTS_LIGHTS_EMISSION_TEST_SUPPORT_H
#define TESTS_LIGHTS_EMISSION_TEST_SUPPORT_H

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "boundTestSupport.h"
#include "libshader/lights/lightKeys.h"

namespace lighttest::emission {

    using namespace lighttest::bound;

    // ---- what a run must put back ---------------------------------------------------------------------------------------------------

    struct StateSnapshot {
            const CShadingState *state = nullptr;
            int numVertices = 0, numUvertices = 0, numVvertices = 0, numRealVertices = 0, numActive = 0, numPassive = 0;
            int lightsExecuted = 0, ambientLightsExecuted = 0, lightCategory = 0, volumeSegment = 0, lightingSuppressed = 0;
            EShadingDim shadingDim = SHADING_0D;
            const void *varying = nullptr, *Ns = nullptr, *costheta = nullptr, *lights = nullptr, *alights = nullptr, *currentLight = nullptr, *currentGather = nullptr, *freeLights = nullptr;
            const void *lightingTags = nullptr, *tags = nullptr, *lightSideN = nullptr, *shutterFraction = nullptr, *currentAttributes = nullptr, *currentSurface = nullptr;
            const void *currentShaderInstance = nullptr, *currentLightInstance = nullptr, *pointKeys = nullptr, *callSiteOccurrence = nullptr;
            const void *locals[NUM_ACCESSORS] = {nullptr};
            uint64_t batchKey = 0, currentShaderKey = 0;
            std::vector<int> tagValues; // the first numVertices tags
            std::vector<float> psValues; // the first numVertices Ps (3 floats each)
            // the context's own fields
            bool inShadow = false;
            uint64_t cursorSeed = 0;
            uint32_t cursorBase = 0, cursorDim = 0;
            int freeStates = 0;
            const char *arenaMemory = nullptr;
            int arenaAvailable = 0;
    };

    // `contents`: also copy the tag buffer and Ps of the state's points. Only for the state of a shading call in progress: a dormant state's counts are whatever its last user left (or nothing),
    // and its buffers are not to be read
    inline StateSnapshot snapshotOf(CShadingContext &ctx, bool contents = true) {
        StateSnapshot s;
        s.inShadow = ctx.inShadowRay();
        s.cursorSeed = ctx.boundDraws().seedHash;
        s.cursorBase = ctx.boundDraws().indexBase;
        s.cursorDim = ctx.boundDrawDimension();
        s.freeStates = ctx.freeStateCount();
        TMemCheckpoint cp;
        memSave(cp, ctx.threadMemory);
        s.arenaMemory = cp.memory;
        s.arenaAvailable = cp.availableSize;
        const CShadingState *ss = ctx.currentShadingState;
        s.state = ss;
        if (ss == nullptr)
            return s;
        s.numVertices = ss->numVertices;
        s.numUvertices = ss->numUvertices;
        s.numVvertices = ss->numVvertices;
        s.numRealVertices = ss->numRealVertices;
        s.numActive = ss->numActive;
        s.numPassive = ss->numPassive;
        s.lightsExecuted = ss->lightsExecuted;
        s.ambientLightsExecuted = ss->ambientLightsExecuted;
        s.lightCategory = ss->lightCategory;
        s.volumeSegment = ss->volumeSegment;
        s.lightingSuppressed = ss->lightingSuppressed;
        s.shadingDim = ss->shadingDim;
        s.varying = ss->varying;
        s.Ns = ss->Ns;
        s.costheta = ss->costheta;
        s.lights = ss->lights;
        s.alights = ss->alights;
        s.currentLight = ss->currentLight;
        s.currentGather = ss->currentGather;
        s.freeLights = ss->freeLights;
        s.lightingTags = ss->lightingTags;
        s.tags = ss->tags;
        s.lightSideN = ss->lightSideN;
        s.shutterFraction = ss->shutterFraction;
        s.currentAttributes = ss->currentAttributes;
        s.currentSurface = ss->currentSurface;
        s.currentShaderInstance = ss->currentShaderInstance;
        s.currentLightInstance = ss->currentLightInstance;
        s.pointKeys = ss->pointKeys;
        s.callSiteOccurrence = ss->callSiteOccurrence;
        for (int a = 0; a < NUM_ACCESSORS; ++a)
            s.locals[a] = ss->locals[a];
        s.batchKey = ss->batchKey;
        s.currentShaderKey = ss->currentShaderKey;
        if (!contents)
            return s;
        if (ss->tags != nullptr && ss->numVertices > 0)
            s.tagValues.assign(ss->tags, ss->tags + ss->numVertices);
        if (ss->varying != nullptr && ss->varying[VARIABLE_PS] != nullptr && ss->numVertices > 0)
            s.psValues.assign(ss->varying[VARIABLE_PS], ss->varying[VARIABLE_PS] + 3 * (size_t)ss->numVertices);
        return s;
    }

    // Reports one failure per field that changed; returns the number of fields that did
    inline int checkSame(const char *what, const StateSnapshot &a, const StateSnapshot &b) {
        int bad = 0;
        auto field = [&](bool same, const char *name) {
            if (!same) {
                ++bad;
                fail(__FILE__, __LINE__, std::string(what) + ": " + name + " changed");
            }
        };
#define LT_SAME(f) field(a.f == b.f, #f)
        LT_SAME(state);
        LT_SAME(numVertices);
        LT_SAME(numUvertices);
        LT_SAME(numVvertices);
        LT_SAME(numRealVertices);
        LT_SAME(numActive);
        LT_SAME(numPassive);
        LT_SAME(lightsExecuted);
        LT_SAME(ambientLightsExecuted);
        LT_SAME(lightCategory);
        LT_SAME(volumeSegment);
        LT_SAME(lightingSuppressed);
        LT_SAME(shadingDim);
        LT_SAME(varying);
        LT_SAME(Ns);
        LT_SAME(costheta);
        LT_SAME(lights);
        LT_SAME(alights);
        LT_SAME(currentLight);
        LT_SAME(currentGather);
        LT_SAME(freeLights);
        LT_SAME(lightingTags);
        LT_SAME(tags);
        LT_SAME(lightSideN);
        LT_SAME(shutterFraction);
        LT_SAME(currentAttributes);
        LT_SAME(currentSurface);
        LT_SAME(currentShaderInstance);
        LT_SAME(currentLightInstance);
        LT_SAME(pointKeys);
        LT_SAME(callSiteOccurrence);
        LT_SAME(batchKey);
        LT_SAME(currentShaderKey);
        LT_SAME(tagValues);
        LT_SAME(inShadow);
        LT_SAME(cursorSeed);
        LT_SAME(cursorBase);
        LT_SAME(cursorDim);
        LT_SAME(freeStates);
        LT_SAME(arenaMemory);
        LT_SAME(arenaAvailable);
#undef LT_SAME
        for (int k = 0; k < NUM_ACCESSORS; ++k)
            field(a.locals[k] == b.locals[k], "a locals[] entry");
        field(a.psValues.size() == b.psValues.size() && (a.psValues.empty() || std::memcmp(a.psValues.data(), b.psValues.data(), a.psValues.size() * sizeof(float)) == 0), "the values of Ps");
        return bad;
    }

    // Puts the context in a state where a restore that forgets something shows: a bound draw sub-stream and a draw dimension that are not the defaults (a state that has one)
    inline void disturbDraws(CShadingContext &ctx) {
        if (ctx.currentShadingState == nullptr)
            return;
        uint32_t counts[64] = {0}; // bindDraws counts the occurrences per vertex (vertex 0 here)
        ctx.bindDraws(0, counts, 3u, 4u);
        TextureOpt opt = ctx.textureOptions();
        opt.stream.dim = 5;
        ctx.commitTextureDraws(opt);
    }

    // ---- the queries ----------------------------------------------------------------------------------------------------------------

    struct Query {
            int n = 0;
            std::vector<float> u, time;
            std::vector<uint64_t> keys;
    };

    // n samples: four draws each from the generator `seed`, shutter fractions in [0, 1), and the subpath keys of indices first .. first + n - 1
    inline Query makeQuery(const openrender::shading::LightFrame &frame, int n, uint64_t seed, uint32_t first = 0) {
        Query q;
        q.n = n;
        Pcg rng(seed);
        q.u.resize(4 * (size_t)n);
        for (float &v : q.u)
            v = rng.next();
        q.time.resize((size_t)n);
        for (int i = 0; i < n; ++i)
            q.time[(size_t)i] = (float)(i % 8) / 8.0f;
        q.keys.resize((size_t)n);
        for (int i = 0; i < n; ++i)
            q.keys[(size_t)i] = openrender::shading::lightkeys::subpathRoot(frame.frame, frame.seed, first + (uint32_t)i).full;
        return q;
    }

    struct Asked {
            openrender::shading::OrEmissionAnswer a;
            bool allOk = false;
            std::vector<float> pdfPosition, pdfDirection, evalLe;
            std::vector<uint8_t> pdfPm, pdfDm, pdfStatus, evalStatus;
    };

    // sampleEmission over the query; when every sample is a sample, pdfEmission and evalEmission at each sample's own point, direction and light
    inline Asked ask(CLightService &svc, const Query &q) {
        Asked r;
        r.a = svc.sampleEmission(q.n, q.u.data(), q.time.data(), q.keys.data());
        r.allOk = q.n > 0;
        for (int i = 0; i < q.n; ++i)
            r.allOk = r.allOk && r.a.status[(size_t)i] == OR_LIGHT_STATUS_OK;
        if (!r.allOk)
            return r;
        const size_t n = (size_t)q.n;
        r.pdfPosition.assign(n, 0.0f);
        r.pdfDirection.assign(n, 0.0f);
        r.pdfPm.assign(n, 0);
        r.pdfDm.assign(n, 0);
        r.pdfStatus.assign(n, 0xFF);
        openrender::shading::OrEmissionPdfs out;
        out.pdfPosition = r.pdfPosition.data();
        out.pdfDirection = r.pdfDirection.data();
        out.positionMeasure = r.pdfPm.data();
        out.directionMeasure = r.pdfDm.data();
        out.status = r.pdfStatus.data();
        svc.pdfEmission(q.n, r.a.light.data(), r.a.point.data(), r.a.direction.data(), &out);
        r.evalLe.assign(3 * n, 0.0f);
        r.evalStatus.assign(n, 0xFF);
        svc.evalEmission(q.n, r.a.light.data(), r.a.point.data(), r.a.direction.data(), q.time.data(), q.keys.data(), r.evalLe.data(), r.evalStatus.data());
        return r;
    }

    // The query of the one sample i of q: its draws, its time and its key
    inline Query slice(const Query &q, int i) {
        Query o;
        o.n = 1;
        o.u.assign(q.u.begin() + 4 * (size_t)i, q.u.begin() + 4 * (size_t)i + 4);
        o.time.assign(1, q.time[(size_t)i]);
        o.keys.assign(1, q.keys[(size_t)i]);
        return o;
    }

    template <class T>
    inline bool sameBytes(const std::vector<T> &a, const std::vector<T> &b) {
        return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
    }

    // Two asks equal bit for bit in every field the caller can read (the light handles by index and kind); reports one failure per field that differs
    inline int sameAnswer(const char *what, const Asked &x, const Asked &y) {
        int bad = 0;
        auto field = [&](bool same, const char *name) {
            if (!same) {
                ++bad;
                fail(__FILE__, __LINE__, std::string(what) + ": " + name + " differs");
            }
        };
        field(x.a.n == y.a.n, "n");
        field(sameBytes(x.a.status, y.a.status), "status");
        field(sameBytes(x.a.positionMeasure, y.a.positionMeasure), "positionMeasure");
        field(sameBytes(x.a.directionMeasure, y.a.directionMeasure), "directionMeasure");
        field(sameBytes(x.a.flags, y.a.flags), "flags");
        bool handles = x.a.light.size() == y.a.light.size();
        for (size_t i = 0; handles && i < x.a.light.size(); ++i)
            handles = x.a.light[i].index == y.a.light[i].index && x.a.light[i].kind == y.a.light[i].kind;
        field(handles, "light");
        field(sameBytes(x.a.origin, y.a.origin), "origin");
        field(sameBytes(x.a.direction, y.a.direction), "direction");
        field(sameBytes(x.a.Le, y.a.Le), "Le");
        field(sameBytes(x.a.pdfPosition, y.a.pdfPosition), "pdfPosition");
        field(sameBytes(x.a.pdfDirection, y.a.pdfDirection), "pdfDirection");
        field(sameBytes(x.a.pdfSelect, y.a.pdfSelect), "pdfSelect");
        field(x.a.point.size() == y.a.point.size() && (x.a.point.empty() || std::memcmp(x.a.point.data(), y.a.point.data(), x.a.point.size() * sizeof(OrLightPoint)) == 0), "point");
        field(x.allOk == y.allOk, "allOk");
        field(sameBytes(x.pdfPosition, y.pdfPosition), "pdfEmission's pdfPosition");
        field(sameBytes(x.pdfDirection, y.pdfDirection), "pdfEmission's pdfDirection");
        field(sameBytes(x.evalLe, y.evalLe), "evalEmission's Le");
        field(sameBytes(x.evalStatus, y.evalStatus), "evalEmission's status");
        return bad;
    }

    // Row i of x against row j of y, bit for bit: what the caller reads of one sample (the light handle, the measures, the flags, the point, the directions, Le and the densities), and, when both
    // asks were all samples, what pdfEmission and evalEmission answered for it. A sample's answer must not depend on the other samples of its query. Returns the number of fields that differ.
    inline int sameRow(const char *what, const Asked &x, int i, const Asked &y, int j) {
        int bad = 0;
        auto field = [&](bool same, const char *name) {
            if (!same) {
                ++bad;
                fail(__FILE__, __LINE__, std::string(what) + ": " + name + " differs");
            }
        };
        const size_t a = (size_t)i, b = (size_t)j;
        auto bits3 = [&](const std::vector<float> &u, const std::vector<float> &v) { return std::memcmp(&u[3 * a], &v[3 * b], 3 * sizeof(float)) == 0; };
        field(x.a.status[a] == y.a.status[b], "status");
        field(x.a.positionMeasure[a] == y.a.positionMeasure[b] && x.a.directionMeasure[a] == y.a.directionMeasure[b], "measures");
        field(x.a.flags[a] == y.a.flags[b], "flags");
        field(x.a.light[a].index == y.a.light[b].index && x.a.light[a].kind == y.a.light[b].kind, "light");
        field(bits3(x.a.origin, y.a.origin), "origin");
        field(bits3(x.a.direction, y.a.direction), "direction");
        field(bits3(x.a.Le, y.a.Le), "Le");
        field(bitsOf(x.a.pdfPosition[a]) == bitsOf(y.a.pdfPosition[b]) && bitsOf(x.a.pdfDirection[a]) == bitsOf(y.a.pdfDirection[b]) && bitsOf(x.a.pdfSelect[a]) == bitsOf(y.a.pdfSelect[b]),
              "densities");
        field(std::memcmp(&x.a.point[a], &y.a.point[b], sizeof(OrLightPoint)) == 0, "point");
        if (x.allOk && y.allOk) {
            field(bitsOf(x.pdfPosition[a]) == bitsOf(y.pdfPosition[b]) && bitsOf(x.pdfDirection[a]) == bitsOf(y.pdfDirection[b]), "pdfEmission");
            field(bits3(x.evalLe, y.evalLe) && x.evalStatus[a] == y.evalStatus[b], "evalEmission");
        }
        return bad;
    }

} // namespace lighttest::emission

#endif
