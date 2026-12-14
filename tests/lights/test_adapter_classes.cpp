/*
 * Spec 041, Phase 8 (T091), LightAdapter_Classes and LightAdapter_EmissionUnsupported (labels light_service, shading): FR-016, US4-3, data-model.md "Reference batch.n". One program,
 * one section per process:
 *
 *   classes      tests/lights/scenes/lt-adapter-classes.rib (raytrace, `camerahits "hits"`, one thread, 64 camera hits): the adapter's answer for each light of the scene, at every point,
 *                  ambientlight     one entry, NO_SAMPLE, class AMBIENT, measure NONE (decided from the flags: the light is not run)
 *                  lt_solar_cone    solar(): class CONE, measure NONE, L, Cl (1, 1, 1) and Ol (1, 1, 1) filled, status OK  (a point is OK unless the light culled it: the reference's lightTags)
 *                  lt_solar_cone_angle  solar(axis, 0.1): the same
 *                  lt_solar_delta   solar(axis, 0): DELTA_DIRECTION, measure DELTA, distance +infinity
 *                  pointlight       DELTA_POSITION, measure DELTA, flags DELTA, pdf 0
 *                  lt_two_construct two illuminate constructs: count 2 at every point, in execution order (ordinals 0 and 1, Cl 1 and 0.5, light points (0,0,0) and (1,0,0))
 *                  lt_loop          a loop of three constructs: count 3, one entry per execution (ordinals 0 to 2, Cl 1/3, light points (0,0,0), (1,0,0), (2,0,0))
 *                  lt_cull_all      a construct whose cone culls every point: no entry (count 0) at any point
 *                  lt_nocl          a light that never sets Cl: status OK, Cl exactly 0, Ol exactly (1, 1, 1)
 *                and, for the pointlight, a reference batch whose n is not the state's numVertices answers UNAVAILABLE at every point.
 *   default      lt-adapter-default.rib (no light declared: the world's default light is bound at WorldBegin): defaultlight is AMBIENT.
 *   nostate      a context with no shading state (StandaloneService) given a classic handle answers UNAVAILABLE.
 *   emission     every emission query on a classic light answers UNSUPPORTED, never a sample and never a zero (pdfEmission, evalEmission).
 *
 * Red on the Phase 6 tree: every classic answer is UNSUPPORTED (and, for emission, NO_SAMPLE).
 */
#include <cmath>
#include <cstdio>
#include <limits>
#include <mutex>

#include "adapterTestSupport.h"
#include "lightRegistry.h"
#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;
using namespace lighttest::service;

namespace {

    struct Tally {
            long points = 0, bad = 0, samples = 0; // samples: points the light did not cull
            std::string firstBad;
            void expect(bool ok, const std::string &what) {
                if (ok)
                    return;
                ++bad;
                if (firstBad.empty())
                    firstBad = what;
            }
    };

    bool near(float a, float b, float tol = 1e-5f) { return std::fabs(a - b) <= tol * (1.0f + std::fabs(b)); }

    void classes() {
        std::mutex lock;
        std::map<std::string, Tally> t;
        long batches = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            if (findLight(ctx, "pointlight") == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            ++batches;
            const int n = batch.numPoints;
            // the answers first (the adapter restores the state), the reference after
            std::map<std::string, OrDirectAnswer> ans;
            for (const char *name : {"ambientlight", "lt_solar_cone", "lt_solar_cone_angle", "lt_solar_delta", "pointlight", "lt_two_construct", "lt_loop", "lt_cull_all", "lt_nocl"})
                ans[name] = adapterAnswer(*svc, *ref, findLight(ctx, name));
            // a reference batch of another size
            std::vector<float> P(ref->P, ref->P + 3 * (size_t)ref->n), Ns(ref->Ns, ref->Ns + 3 * (size_t)ref->n), tm(ref->time, ref->time + ref->n);
            P.resize(3 * (size_t)ref->n + 3);
            Ns.resize(3 * (size_t)ref->n + 3);
            tm.resize((size_t)ref->n + 1);
            OrLightRefBatch wrong = *ref;
            wrong.n = ref->n + 1;
            wrong.P = P.data();
            wrong.Ns = Ns.data();
            wrong.time = tm.data();
            wrong.Ng = wrong.wo = nullptr;
            const OrDirectAnswer unavailable = adapterAnswer(*svc, wrong, findLight(ctx, "pointlight"));
            std::map<std::string, std::vector<const CShadedLight *>> refEntries;
            for (const char *name : {"lt_solar_cone", "lt_solar_cone_angle", "lt_solar_delta"})
                refEntries[name] = runReference(ctx, *ref, findLight(ctx, name));

            auto sample = [&](const OrDirectAnswer &a, int i, int j) { return (size_t)(a.first[(size_t)i] + j); };
            for (int i = 0; i < n; ++i) {
                Tally &amb = t["ambientlight"];
                ++amb.points;
                {
                    const OrDirectAnswer &a = ans["ambientlight"];
                    amb.expect(a.count[(size_t)i] == 1, "one entry");
                    if (a.count[(size_t)i] == 1) {
                        const size_t k = sample(a, i, 0);
                        amb.expect(a.status[k] == OR_LIGHT_STATUS_NO_SAMPLE && a.lightClass[k] == OR_LIGHT_AMBIENT && a.measure[k] == OR_LIGHT_MEASURE_NONE, "NO_SAMPLE, AMBIENT, NONE");
                    }
                }
                for (const char *name : {"lt_solar_cone", "lt_solar_cone_angle", "lt_solar_delta"}) {
                    Tally &c = t[name];
                    ++c.points;
                    const OrDirectAnswer &a = ans[name];
                    const std::vector<const CShadedLight *> &re = refEntries[name];
                    if (re.empty()) { // every point culled: no entry
                        c.expect(a.count[(size_t)i] == 0, "no entry, as the reference leaves none");
                        continue;
                    }
                    c.expect(re.size() == 1 && a.count[(size_t)i] == 1, "one entry, as the reference leaves one");
                    if (re.size() != 1 || a.count[(size_t)i] != 1)
                        continue;
                    const size_t k = sample(a, i, 0);
                    const bool culled = re[0]->lightTags[i] != 0;
                    if (culled) {
                        c.expect(a.status[k] == OR_LIGHT_STATUS_NO_SAMPLE, "a culled point is NO_SAMPLE");
                        continue;
                    }
                    c.expect(a.status[k] == OR_LIGHT_STATUS_OK, "status OK");
                    ++c.samples;
                    const bool isDelta = std::string(name) == "lt_solar_delta";
                    c.expect(a.lightClass[k] == (isDelta ? OR_LIGHT_DELTA_DIRECTION : OR_LIGHT_CONE), isDelta ? "class DELTA_DIRECTION" : "class CONE");
                    c.expect(a.measure[k] == (isDelta ? OR_LIGHT_MEASURE_DELTA : OR_LIGHT_MEASURE_NONE), isDelta ? "measure DELTA" : "measure NONE");
                    for (int ch = 0; ch < 3; ++ch)
                        c.expect(bitsOf(a.contribution[3 * k + (size_t)ch]) == bitsOf(1.0f) && bitsOf(a.opacity[3 * k + (size_t)ch]) == bitsOf(1.0f), "Cl and Ol (1, 1, 1)");
                    if (isDelta)
                        c.expect(std::isinf(a.distance[k]) && a.distance[k] > 0.0f, "distance +infinity");
                }
                {
                    Tally &p = t["pointlight"];
                    ++p.points;
                    const OrDirectAnswer &a = ans["pointlight"];
                    p.expect(a.count[(size_t)i] == 1, "one entry");
                    if (a.count[(size_t)i] == 1) {
                        const size_t k = sample(a, i, 0);
                        p.expect(a.status[k] == OR_LIGHT_STATUS_OK && a.lightClass[k] == OR_LIGHT_DELTA_POSITION && a.measure[k] == OR_LIGHT_MEASURE_DELTA, "OK, DELTA_POSITION, DELTA");
                        p.expect(a.flags[k] == OR_LIGHT_FLAG_DELTA && bitsOf(a.pdf[k]) == bitsOf(0.0f), "flags DELTA, pdf 0");
                    }
                    const OrDirectAnswer &u = unavailable;
                    p.expect(i < u.numPoints && u.count[(size_t)i] == 1 && u.status[(size_t)u.first[(size_t)i]] == OR_LIGHT_STATUS_UNAVAILABLE, "n != numVertices: UNAVAILABLE");
                }
                {
                    Tally &w = t["lt_two_construct"];
                    ++w.points;
                    const OrDirectAnswer &a = ans["lt_two_construct"];
                    w.expect(a.count[(size_t)i] == 2, "count 2");
                    if (a.count[(size_t)i] == 2) {
                        const float want[2] = {1.0f, 0.5f}, wantX[2] = {0.0f, 1.0f};
                        for (int j = 0; j < 2; ++j) {
                            const size_t k = sample(a, i, j);
                            w.expect(a.ordinal[k] == j, "ordinal in execution order");
                            w.expect(a.status[k] == OR_LIGHT_STATUS_OK && near(a.contribution[3 * k], want[j]), "Cl 1 then 0.5");
                            w.expect(near(a.point[k].P[0], wantX[j]) && near(a.point[k].P[1], 0.0f) && near(a.point[k].P[2], 0.0f), "light point (0,0,0) then (1,0,0)");
                        }
                    }
                }
                {
                    Tally &w = t["lt_loop"];
                    ++w.points;
                    const OrDirectAnswer &a = ans["lt_loop"];
                    w.expect(a.count[(size_t)i] == 3, "count 3");
                    if (a.count[(size_t)i] == 3)
                        for (int j = 0; j < 3; ++j) {
                            const size_t k = sample(a, i, j);
                            w.expect(a.ordinal[k] == j && a.status[k] == OR_LIGHT_STATUS_OK, "ordinal j, OK");
                            w.expect(near(a.contribution[3 * k], 1.0f / 3.0f) && near(a.point[k].P[0], (float)j), "Cl 1/3, light point (j,0,0)");
                        }
                }
                {
                    Tally &w = t["lt_cull_all"];
                    ++w.points;
                    w.expect(ans["lt_cull_all"].count[(size_t)i] == 0, "no entry");
                }
                {
                    Tally &w = t["lt_nocl"];
                    ++w.points;
                    const OrDirectAnswer &a = ans["lt_nocl"];
                    w.expect(a.count[(size_t)i] == 1, "one entry");
                    if (a.count[(size_t)i] == 1) {
                        const size_t k = sample(a, i, 0);
                        bool zero = a.status[k] == OR_LIGHT_STATUS_OK;
                        for (int ch = 0; ch < 3; ++ch)
                            zero = zero && bitsOf(a.contribution[3 * k + (size_t)ch]) == bitsOf(0.0f) && bitsOf(a.opacity[3 * k + (size_t)ch]) == bitsOf(1.0f);
                        w.expect(zero, "status OK, Cl exactly 0, Ol exactly 1");
                    }
                }
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-adapter-classes.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(batches > 0);
        for (auto &kv : t) {
            std::printf("  %-20s %ld points, %ld failed checks%s%s\n", kv.first.c_str(), kv.second.points, kv.second.bad, kv.second.firstBad.empty() ? "" : ", first: ", kv.second.firstBad.c_str());
            LT_CHECK_INT(kv.second.points, 64);
            LT_CHECK_INT(kv.second.bad, 0);
        }
        LT_CHECK_INT(t.size(), 9);
        // the three solar lights must have had points to classify (a scene that culls them all would test nothing)
        for (const char *name : {"lt_solar_cone", "lt_solar_cone_angle", "lt_solar_delta"})
            if (t[name].samples <= 0)
                lighttest::fail(__FILE__, __LINE__, std::string(name) + ": the scene leaves no point the light does not cull");
    }

    void defaultLight() {
        std::mutex lock;
        long points = 0, ambient = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *d = findLight(ctx, "defaultlight");
            if (d == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            const std::optional<OrLightRefBatch> ref = ctx.lightService()->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            const OrDirectAnswer a = adapterAnswer(*ctx.lightService(), *ref, d);
            for (int i = 0; i < batch.numPoints; ++i) {
                ++points;
                if (a.count[(size_t)i] == 1 && a.lightClass[(size_t)a.first[(size_t)i]] == OR_LIGHT_AMBIENT && a.status[(size_t)a.first[(size_t)i]] == OR_LIGHT_STATUS_NO_SAMPLE)
                    ++ambient;
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-adapter-default.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        std::printf("  defaultlight: %ld points, %ld AMBIENT\n", points, ambient);
        LT_CHECK_INT(points, 64);
        LT_CHECK_INT(ambient, points);
    }

    void noState() {
        SeamSet none;
        StandaloneService s(none);
        RefPoints pts({V3{0, 0, 1}, V3{1, 0, 1}});
        EligibleLights el;
        openrender::shading::EligibleLight e;
        e.handle = OrLightHandle{0, openrender::shading::classicLightTable()};
        e.key = 1;
        e.lightClass = OR_LIGHT_NOT_WIRED_CLASS;
        e.seam = false;
        el.lights.push_back(e);
        const float u[4] = {0.5f, 0.5f, 0.5f, 0.5f};
        const OrDirectAnswer a = s.service->sampleLight(pts.batch, el, e.handle, u);
        LT_CHECK_INT(a.numPoints, 2);
        for (int p = 0; p < a.numPoints && p < 2; ++p)
            LT_CHECK_INT(a.status[(size_t)a.first[(size_t)p]], OR_LIGHT_STATUS_UNAVAILABLE);
    }

    void emission() {
        SeamSet none;
        StandaloneService s(none);
        OrLightPoint pts[2] = {};
        const float dir[6] = {0, 0, 1, 0, 0, 1}, time[2] = {0.0f, 0.0f};
        const uint64_t keys[2] = {1, 2};
        const OrLightHandle h[2] = {OrLightHandle{0, openrender::shading::classicLightTable()}, OrLightHandle{0, openrender::shading::classicLightTable()}};
        float pp[2] = {-1, -1}, pd[2] = {-1, -1};
        uint8_t pm[2] = {99, 99}, dm[2] = {99, 99}, st[2] = {99, 99};
        openrender::shading::OrEmissionPdfs out{pp, pd, pm, dm, st};
        s.service->pdfEmission(2, h, pts, dir, &out);
        for (int i = 0; i < 2; ++i) {
            LT_CHECK_INT(st[i], OR_LIGHT_STATUS_UNSUPPORTED); // not NO_SAMPLE and not OK with a zero density
            LT_CHECK_INT(pm[i], OR_LIGHT_MEASURE_NONE);
        }
        float Le[6] = {7, 7, 7, 7, 7, 7};
        uint8_t es[2] = {99, 99};
        s.service->evalEmission(2, h, pts, dir, time, keys, Le, es);
        for (int i = 0; i < 2; ++i)
            LT_CHECK_INT(es[i], OR_LIGHT_STATUS_UNSUPPORTED);
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "classes") {
        classes();
        defaultLight();
        noState();
        return LT_RESULT("LightAdapter_Classes");
    }
    if (c.section == "emission") {
        emission();
        return LT_RESULT("LightAdapter_EmissionUnsupported");
    }
    std::fprintf(stderr, "usage: test_adapter_classes classes|emission\n");
    return 2;
}
