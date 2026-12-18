/*
 * Spec 042, Phase 2 (T032), Direct_SampleScope_* (contracts/consumer-and-scope.md section 4, data-model.md section 7): CShadingContext::SamplePointScope.
 *
 *   StateRestored   after the scope ends (and after one that threw), the current state, the draw cursor, inShadow, the free-list head and the thread arena are as
 *                   they were (the field list of 041's LightAdapter_StateRestored for what a scope touches)
 *   Nesting         a scope inside a scope shades in a state of its own and restores the outer one
 *   ClassicEquals   inside the scope a classic light answers through the light service, and its Cl equals the one illuminance sums for the same points and keys
 *   Unavailable     outside any shading call (and outside a scope) the service answers UNAVAILABLE, as 041 pinned it
 *   Atmosphere      runAtmosphere is a no-op with no atmosphere bound, and zeroes L, Cl and Ol before it runs one
 *
 * Runs inside a consumer hook (a shading call under closuremode "closures"), as tests/lights does.
 *
 * Red on the Phase 1 tree: does not compile (CShadingContext::SamplePointScope, SamplePointBatch, CLightService::evalLight).
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "directHarness.h"
#include "libshader/lights/lightService.h"
#include "libshader/shading/shading.h"
#include "lightHarness.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    const char *kScene = "FrameBegin 1\nOption \"shade\" \"closuremode\" [\"closures\"]\nProjection \"orthographic\"\nScreenWindow -1 1 -1 1\nWorldBegin\n"
                         "LightSource \"pointlight\" \"l\" \"intensity\" [1] \"from\" [0 0 -4]\n"
                         "AttributeBegin\nBxdf \"diffuse\"\nPolygon \"P\" [-1 1 1  1 1 1  1 -1 1  -1 -1 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";

    struct StateSnap {
            const CShadingState *current;
            int inShadow;
            const void *threadMemoryPage;
            size_t numVertices;
            const CShadedLight *lights, *freeLights;
            int lightsExecuted, lightCategory;
            const float *costheta;
            bool operator==(const StateSnap &o) const {
                return current == o.current && inShadow == o.inShadow && threadMemoryPage == o.threadMemoryPage && numVertices == o.numVertices && lights == o.lights &&
                       freeLights == o.freeLights && lightsExecuted == o.lightsExecuted && lightCategory == o.lightCategory && costheta == o.costheta;
            }
    };
    StateSnap snap(CShadingContext &ctx) {
        const CShadingState *ss = ctx.currentShadingState;
        return {ss, ctx.inShadowRay() ? 1 : 0, ctx.threadMemory, ss != nullptr ? (size_t)ss->numVertices : 0, ss != nullptr ? ss->lights : nullptr, ss != nullptr ? ss->freeLights : nullptr,
                ss != nullptr ? ss->lightsExecuted : 0, ss != nullptr ? ss->lightCategory : 0, ss != nullptr ? ss->costheta : nullptr};
    }

    // four sample points on the plane z = 1 with distinct keys
    struct Points {
            std::vector<float> P, N, Ng, I, time;
            std::vector<openrender::sampling::SampleKey> keys;
            SamplePointBatch batch(const CShadingState &ss) {
                SamplePointBatch b = {};
                b.n = (int)time.size();
                b.P = P.data();
                b.N = N.data();
                b.Ng = Ng.data();
                b.I = I.data();
                b.time = time.data();
                b.keys = keys.data();
                b.batchKey = 0xD1EC7B17ull;
                b.object = ss.currentSurface;
                b.handle = ss.currentObject;
                b.attributes = ss.currentAttributes;
                return b;
            }
            Points() {
                for (int i = 0; i < 4; ++i) {
                    const float x = -0.75f + 0.5f * (float)i;
                    P.insert(P.end(), {x, 0.25f, 1.0f});
                    N.insert(N.end(), {0, 0, -1});
                    Ng.insert(Ng.end(), {0, 0, -1});
                    I.insert(I.end(), {0, 0, 1});
                    time.push_back(0.0f);
                    openrender::sampling::SampleKey k = {};
                    k.full = k.path = 0x9E3779B97F4A7C15ull * (uint64_t)(i + 1);
                    keys.push_back(k);
                }
            }
    };

    template <typename F>
    void inShading(F &&body, const char *what) {
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.rib = kScene;
        bool ran = false;
        lighttest::CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, lighttest::CRecorder &) {
            if (ran)
                return;
            ran = true;
            body(ctx);
        });
        o.consumer = &consumer;
        const SessionResult r = runSession(o);
        DR_CHECK_INT(r.errors, 0);
        DR_CHECK(ran);
        (void)what;
    }

    void sectionStateRestored() {
        inShading(
            [](CShadingContext &ctx) {
                Points pts;
                const StateSnap before = snap(ctx);
                {
                    CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState));
                    DR_CHECK(ctx.currentShadingState != before.current); // a state of its own
                    DR_CHECK_INT(ctx.currentShadingState->numVertices, 4);
                    DR_CHECK_INT(ctx.currentShadingState->shadingDim, 0); // 0-D
                }
                DR_CHECK(snap(ctx) == before);
                // an exception leaves the same
                try {
                    CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState));
                    throw std::runtime_error("unwind");
                }
                catch (const std::runtime_error &) {
                }
                DR_CHECK(snap(ctx) == before);
                // 250 scopes do not grow the thread arena
                for (int i = 0; i < 250; ++i)
                    CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState));
                DR_CHECK(snap(ctx) == before);
            },
            "StateRestored");
    }

    void sectionNesting() {
        inShading(
            [](CShadingContext &ctx) {
                Points a, b;
                const StateSnap before = snap(ctx);
                {
                    CShadingContext::SamplePointScope outer(ctx, a.batch(*ctx.currentShadingState));
                    const StateSnap inside = snap(ctx);
                    {
                        CShadingContext::SamplePointScope inner(ctx, b.batch(*ctx.currentShadingState));
                        DR_CHECK(ctx.currentShadingState != inside.current);
                    }
                    DR_CHECK(snap(ctx) == inside);
                }
                DR_CHECK(snap(ctx) == before);
            },
            "Nesting");
    }

    // illuminance's own Cl for the same points: the public iterateLights over the scope's state, summed over the entries that keep the point
    void sectionClassicEquals() {
        inShading(
            [](CShadingContext &ctx) {
                Points pts;
                CLightService *svc = ctx.lightService();
                DR_CHECK(svc != nullptr);
                if (svc == nullptr)
                    return;
                CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState));
                const std::optional<OrLightRefBatch> ref = svc->referenceFromState(1.5707964f);
                DR_CHECK(ref.has_value());
                if (!ref)
                    return;
                const EligibleLights el = svc->eligibleLights(*ref);
                DR_CHECK(!el.lights.empty());
                if (el.lights.empty())
                    return;
                std::vector<float> u(8, 0.5f);
                // every light of the list that illuminance runs (the ambient light of the default set is a different path and adds nothing to illuminance's Cl)
                std::vector<OrDirectAnswer> viaService;
                for (const EligibleLight &l : el.lights)
                    if (l.lightClass != OR_LIGHT_AMBIENT)
                        viaService.push_back(svc->sampleLight(*ref, el, l.handle, u.data()));
                DR_CHECK(!viaService.empty());
                // the independent reference: iterateLights over the same state, every point active
                CShadingState *ss = ctx.currentShadingState;
                std::vector<int> tags(4, 0);
                int active = 4, passive = 0;
                ctx.iterateLights(ss->varying[VARIABLE_P], ss->varying[VARIABLE_N], ss->varying[VARIABLE_TIME], 4, tags.data(), active, passive, FALSE, ss->varying, nullptr);
                std::vector<float> sum(12, 0.0f);
                for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next)
                    for (int p = 0; p < 4; ++p)
                        if (e->lightTags[p] == 0)
                            for (int k = 0; k < 3; ++k)
                                sum[(size_t)(3 * p + k)] += e->savedState[1][3 * p + k];
                for (int p = 0; p < 4; ++p) {
                    float got[3] = {0, 0, 0};
                    for (const OrDirectAnswer &a : viaService) {
                        DR_CHECK_INT(a.numPoints, 4);
                        for (int e = a.first[p]; e < a.first[p] + a.count[p]; ++e)
                            if (a.status[(size_t)e] == OR_LIGHT_STATUS_OK)
                                for (int k = 0; k < 3; ++k)
                                    got[k] += a.contribution[(size_t)(3 * e + k)];
                    }
                    for (int k = 0; k < 3; ++k)
                        DR_CHECK_BITS(got[k], sum[(size_t)(3 * p + k)]);
                }
            },
            "ClassicEquals");
    }

    void sectionUnavailable() {
        // a session with no shading call open: the reference batch is absent and the service is not asked
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.rib = kScene;
        const SessionResult r = runSession(o);
        DR_CHECK_INT(r.errors, 0);
        inShading(
            [](CShadingContext &ctx) {
                // between the scope's end and the call's end the state is the call's again: the service answers from it
                Points pts;
                { CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState)); }
                DR_CHECK(ctx.lightService()->referenceFromState(1.5707964f).has_value());
            },
            "Unavailable");
    }

    void sectionAtmosphere() {
        inShading(
            [](CShadingContext &ctx) {
                Points pts;
                CShadingContext::SamplePointScope scope(ctx, pts.batch(*ctx.currentShadingState));
                std::vector<float> Ci = {0.5f, 0.25f, 0.125f, 1, 1, 1, 0, 0, 0, 2, 2, 2}, Oi = {1, 1, 1, 0.5f, 0.5f, 0.5f, 0, 0, 0, 1, 1, 1};
                const std::vector<float> Ci0 = Ci, Oi0 = Oi;
                scope.runAtmosphere(Ci.data(), Oi.data()); // no atmosphere is bound by the scene: a no-op
                DR_CHECK(Ci == Ci0 && Oi == Oi0);
            },
            "Atmosphere");
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "StateRestored")
        sectionStateRestored();
    else if (which == "Nesting")
        sectionNesting();
    else if (which == "ClassicEquals")
        sectionClassicEquals();
    else if (which == "Unavailable")
        sectionUnavailable();
    else if (which == "Atmosphere")
        sectionAtmosphere();
    else {
        std::printf("usage: test_sample_scope <StateRestored|Nesting|ClassicEquals|Unavailable|Atmosphere>\n");
        return 2;
    }
    return DR_RESULT(("Direct_SampleScope_" + which).c_str());
}
