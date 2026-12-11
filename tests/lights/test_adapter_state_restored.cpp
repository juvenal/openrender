/*
 * Spec 041, Phase 8 (T090), LightAdapter_StateRestored (labels light_service, shading): research R8, classic-adapter.md "serviceRunClassicLight" step 5. A call of the service's
 * classic adapter leaves the shading state it ran in as it found it, byte for byte: every field of LightRunScope (the pointers and the scalars by value, the L, Cl, Ol, Ps, Ns and
 * lighting-tag buffers and the state's tags by content, the published counts), AND the contents of the lighting cache, the entries of `lights` and of `freeLights`
 * (lightTags, savedState[0], [1], savedOl, distant, cone, instance), so a service run that recycled the caller's cached nodes is caught, not only one that moved the list pointers.
 *
 * One shading call (the first batch of a reyes grid: many points) of tests/lights/scenes/lt-adapter-state.rib (four lights: category lights "catA" and "catB", a cone solar and a
 * point light), in two states:
 *   A  fresh: nothing has run (lightsExecuted FALSE, no entries)            - catches a restore that skips lightsExecuted, lightCategory or the tags pointer
 *   B  populated: iterateLights over every light, then again with the category of "catA", so the cache holds ONE entry (a recycled node) and `freeLights` holds the other three
 *      nodes, lightCategory is non-zero and differs from the service's own (0)  - catches a run that recycles the caller's cached or free nodes
 * In each, the hook snapshots, asks the service for every light of the scene (sampleLight for each eligible one: the adapter must have RUN, so at least one answer is a sample with
 * status OK: a service that answers UNSUPPORTED restores nothing and would pass vacuously), snapshots again and compares. After state B the cache is also USED: the public
 * iterateLights with the same category must take the cached path (the list head unchanged, the entries equal), which is what an atmosphere's illuminance after the call sees.
 *
 * ss->shutterFraction is part of the snapshot (pointer and the n fractions): a run over a batch with other fractions (ref.time, a RefCopy at 0.5) swaps the state's pointer for the run
 * and must put it back.
 *
 * The thread arena: 250 further calls of the adapter (4 lights each) leave `threadMemory` (page, free pointer and free size) exactly as it was: the entries a run saves live in the arena
 * only until the run's result is destroyed (classic-adapter.md "Phase 8 decisions"), so thousands of samples in one shading call do not grow it.
 *
 * Red on the Phase 6 tree: the classic samples are UNSUPPORTED, so the "the adapter ran" check fails (the state comparison alone would pass).
 */
#include <cstdio>
#include <cstring>
#include <mutex>

#include "boundTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;
using namespace lighttest::bound;

namespace {

    struct EntrySnap {
            const CShadedLight *node = nullptr;
            const CShaderInstance *instance = nullptr;
            bool distant = false, cone = false;
            std::vector<int> tags;
            std::vector<float> L, Cl, Ol;
    };

    struct Snap {
            const float *costheta;
            const float *shutterFraction;
            std::vector<float> shutterFractionContent;
            int lightsExecuted, lightCategory;
            const CShadedLight *lights, *freeLights;
            const float *lightSideN;
            const CShaderInstance *currentShaderInstance, *currentLightInstance;
            void *lightLocals;
            const int *tagsPointer;
            int numActive, numPassive;
            std::vector<float> Ps, Ns, L, Cl, Ol;
            std::vector<int> lightingTags, tagsContent;
            std::vector<EntrySnap> cached, freed;
    };

    std::vector<EntrySnap> snapList(const CShadedLight *head, int n) {
        std::vector<EntrySnap> out;
        for (const CShadedLight *e = head; e != nullptr; e = e->next) {
            EntrySnap s;
            s.node = e;
            s.instance = e->instance;
            s.distant = e->distant;
            s.cone = e->cone;
            if (e->lightTags != nullptr)
                s.tags.assign(e->lightTags, e->lightTags + n);
            if (e->savedState != nullptr && e->savedState[0] != nullptr)
                s.L.assign(e->savedState[0], e->savedState[0] + 3 * (size_t)n);
            if (e->savedState != nullptr && e->savedState[1] != nullptr)
                s.Cl.assign(e->savedState[1], e->savedState[1] + 3 * (size_t)n);
            if (e->savedOl != nullptr)
                s.Ol.assign(e->savedOl, e->savedOl + 3 * (size_t)n);
            out.push_back(std::move(s));
        }
        return out;
    }

    Snap snapshot(CShadingState *ss) {
        const int n = ss->numVertices;
        const size_t n3 = 3 * (size_t)n;
        Snap s;
        s.costheta = ss->costheta;
        s.shutterFraction = ss->shutterFraction;
        if (ss->shutterFraction != nullptr)
            s.shutterFractionContent.assign(ss->shutterFraction, ss->shutterFraction + n);
        s.lightsExecuted = ss->lightsExecuted;
        s.lightCategory = ss->lightCategory;
        s.lights = ss->lights;
        s.freeLights = ss->freeLights;
        s.lightSideN = ss->lightSideN;
        s.currentShaderInstance = ss->currentShaderInstance;
        s.currentLightInstance = ss->currentLightInstance;
        s.lightLocals = ss->locals[ACCESSOR_LIGHTSOURCE];
        s.tagsPointer = ss->tags;
        s.numActive = ss->numActive;
        s.numPassive = ss->numPassive;
        s.Ps.assign(ss->varying[VARIABLE_PS], ss->varying[VARIABLE_PS] + n3);
        s.Ns.assign(ss->Ns, ss->Ns + n3);
        s.L.assign(ss->varying[VARIABLE_L], ss->varying[VARIABLE_L] + n3);
        s.Cl.assign(ss->varying[VARIABLE_CL], ss->varying[VARIABLE_CL] + n3);
        s.Ol.assign(ss->varying[VARIABLE_OL], ss->varying[VARIABLE_OL] + n3);
        s.lightingTags.assign(ss->lightingTags, ss->lightingTags + n);
        s.tagsContent.assign(ss->tags, ss->tags + n);
        s.cached = snapList(ss->lights, n);
        s.freed = snapList(ss->freeLights, n);
        return s;
    }

    bool sameBytes(const void *a, const void *b, size_t bytes) { return bytes == 0 || std::memcmp(a, b, bytes) == 0; }
    template <typename T>
    bool sameVec(const std::vector<T> &a, const std::vector<T> &b) {
        return a.size() == b.size() && sameBytes(a.data(), b.data(), a.size() * sizeof(T));
    }

    std::string listDifferences(const std::vector<EntrySnap> &x, const std::vector<EntrySnap> &y, const char *name) {
        std::string d;
        if (x.size() != y.size())
            return std::string(" ") + name + " length";
        for (size_t i = 0; i < x.size(); ++i) {
            const bool same = x[i].node == y[i].node && x[i].instance == y[i].instance && x[i].distant == y[i].distant && x[i].cone == y[i].cone && sameVec(x[i].tags, y[i].tags) &&
                              sameVec(x[i].L, y[i].L) && sameVec(x[i].Cl, y[i].Cl) && sameVec(x[i].Ol, y[i].Ol);
            if (!same)
                d += std::string(" ") + name + "[" + std::to_string(i) + "] contents";
        }
        return d;
    }

    // every difference between two snapshots, by name
    std::string differences(const Snap &a, const Snap &b) {
        std::string d;
        auto note = [&](bool same, const char *what) {
            if (!same)
                d += std::string(" ") + what;
        };
        note(a.costheta == b.costheta, "costheta");
        note(a.shutterFraction == b.shutterFraction && sameVec(a.shutterFractionContent, b.shutterFractionContent), "shutterFraction");
        note(a.lightsExecuted == b.lightsExecuted, "lightsExecuted");
        note(a.lightCategory == b.lightCategory, "lightCategory");
        note(a.lights == b.lights, "lights");
        note(a.freeLights == b.freeLights, "freeLights");
        note(a.lightSideN == b.lightSideN, "lightSideN");
        note(a.currentShaderInstance == b.currentShaderInstance, "currentShaderInstance");
        note(a.currentLightInstance == b.currentLightInstance, "currentLightInstance");
        note(a.lightLocals == b.lightLocals, "locals[LIGHTSOURCE]");
        note(a.tagsPointer == b.tagsPointer, "tags pointer");
        note(a.numActive == b.numActive && a.numPassive == b.numPassive, "published counts");
        note(sameVec(a.Ps, b.Ps), "Ps");
        note(sameVec(a.Ns, b.Ns), "Ns");
        note(sameVec(a.L, b.L), "L");
        note(sameVec(a.Cl, b.Cl), "Cl");
        note(sameVec(a.Ol, b.Ol), "Ol");
        note(sameVec(a.lightingTags, b.lightingTags), "lightingTags");
        note(sameVec(a.tagsContent, b.tagsContent), "tags content");
        d += listDifferences(a.cached, b.cached, "lights");
        d += listDifferences(a.freed, b.freed, "freeLights");
        return d;
    }

    // the service's samples of every classic light the scene declares; the number of OK samples
    long runAdapter(CShadingContext &ctx, CLightService &svc, const OrLightRefBatch &ref) {
        long ok = 0;
        const EligibleLights el = svc.eligibleLights(ref);
        std::vector<float> u(2 * (size_t)ref.n, 0.5f);
        for (const auto &e : el.lights) {
            const OrDirectAnswer a = svc.sampleLight(ref, el, e.handle, u.data());
            for (int p = 0; p < a.numPoints; ++p)
                for (int j = 0; j < a.count[(size_t)p]; ++j)
                    if (a.status[(size_t)(a.first[(size_t)p] + j)] == OR_LIGHT_STATUS_OK)
                        ++ok;
        }
        // and over a batch whose own shutter fractions are not the state's (ref.time is what the run reads: the state's pointer is swapped for the run and must come back)
        {
            const RefCopy other(ref, 0.5f);
            const EligibleLights el2 = svc.eligibleLights(other.batch);
            std::vector<float> u2(2 * (size_t)other.batch.n, 0.5f);
            for (const auto &e : el2.lights) {
                const OrDirectAnswer a = svc.sampleLight(other.batch, el2, e.handle, u2.data());
                for (int p = 0; p < a.numPoints; ++p)
                    for (int j = 0; j < a.count[(size_t)p]; ++j)
                        if (a.status[(size_t)(a.first[(size_t)p] + j)] == OR_LIGHT_STATUS_OK)
                            ++ok;
            }
        }
        (void)ctx;
        return ok;
    }

} // namespace

int main() {
    std::mutex lock;
    bool ran = false;
    long okA = 0, okB = 0;
    int pointsInBatch = 0;
    std::string diffA, diffB, diffAfterUse;
    bool cachedPath = false, cacheEntries = false, arenaMoved = true;
    long arenaOk = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
        std::lock_guard<std::mutex> l(lock);
        CShadingState *ss = ctx.currentShadingState;
        CLightService *svc = ctx.lightService();
        if (ran || ss == nullptr || svc == nullptr || findLight(ctx, "pointlight") == nullptr)
            return;
        ran = true;
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        pointsInBatch = ref->n;
        // state A: fresh
        const Snap beforeA = snapshot(ss);
        okA = runAdapter(ctx, *svc, *ref);
        diffA = differences(beforeA, snapshot(ss));

        // state B: populated and recycled
        const CShaderInstance *catA = nullptr;
        for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next)
            if (std::string(lightInstanceOf(*a)->getName()) == "lt_category_light" && lightInstanceOf(*a)->categories != nullptr && catA == nullptr)
                catA = lightInstanceOf(*a); // the first one declared: "catA"
        const int idA = (catA != nullptr && catA->categories != nullptr) ? catA->categories[0] : 0;
        runReference(ctx, *ref, nullptr, 0);   // every light: four entries
        runReference(ctx, *ref, nullptr, idA); // category "catA": a cache miss, the nodes recycle, one entry and three free nodes
        cacheEntries = ss->lights != nullptr && ss->freeLights != nullptr && ss->lightCategory == idA && idA != 0;
        const Snap beforeB = snapshot(ss);
        okB = runAdapter(ctx, *svc, *ref);
        const Snap afterB = snapshot(ss);
        diffB = differences(beforeB, afterB);

        // the arena: a thousand more calls (every light of the scene each) leave the thread arena where it was (the entries a run saves are given back when it ends), so thousands of
        // samples in one shading call cannot grow it
        {
            CMemPage *pageBefore = ctx.threadMemory;
            char *memBefore = ctx.threadMemory->memory;
            const int availBefore = ctx.threadMemory->availableSize;
            for (int rep = 0; rep < 250; ++rep)
                arenaOk += runAdapter(ctx, *svc, *ref) > 0 ? 1 : 0;
            arenaMoved = !(ctx.threadMemory == pageBefore && ctx.threadMemory->memory == memBefore && ctx.threadMemory->availableSize == availBefore);
        }

        // what an illuminance after the call sees: the same cache, taken as valid
        std::vector<int> tags((size_t)ref->n, 0);
        int numActive = ref->n, numPassive = 0;
        ctx.iterateLights(ref->P, ref->Ns, ref->cosAngle, ref->n, tags.data(), numActive, numPassive, idA, FALSE, ss->varying, ss->currentShaderInstance);
        cachedPath = ss->lights == beforeB.lights;
        diffAfterUse = listDifferences(beforeB.cached, snapshot(ss).cached, "lights"); // the cache the call left, not the published counts a cached run publishes itself
    });
    SessionOptions o;
    o.hider = "reyes";
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-state.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  batch of %d points; the adapter's OK samples: %ld in state A, %ld in state B; state B holds a cached entry and free nodes: %s\n", pointsInBatch, okA, okB,
                cacheEntries ? "yes" : "NO");
    std::printf("  differences after the call: A:[%s ] B:[%s ]; after a cached iterateLights: [%s ]\n", diffA.c_str(), diffB.c_str(), diffAfterUse.c_str());
    LT_CHECK(ran);
    LT_CHECK(pointsInBatch > 1);
    LT_CHECK(cacheEntries); // the state the test built is the one it means to test
    LT_CHECK(okA > 0);      // the adapter ran: a service that answers UNSUPPORTED restores nothing
    LT_CHECK(okB > 0);
    LT_CHECK(diffA.empty());
    LT_CHECK(diffB.empty());
    LT_CHECK_INT(arenaOk, 250); // every one of the 250 repeated calls produced samples
    LT_CHECK(!arenaMoved);      // and the thread arena is exactly where it was
    LT_CHECK(cachedPath);
    LT_CHECK(diffAfterUse.empty());
    return LT_RESULT("LightAdapter_StateRestored");
}
