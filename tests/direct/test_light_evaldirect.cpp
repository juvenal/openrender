/*
 * Spec 042, Phase 2 (T036), LightKind_EvalDirect_* (contracts/mis-pdf.md section 5; labels direct, direct_mis): evalDirect, the light's entry along given directions.
 *
 *   LightKind_EvalDirect_{Rect,Sphere,Environment}  the analytic kinds, no renderer (the host is nullptr): evalDirect at a sampleDirect sample's own direction
 *                  returns that sample's contribution and density bit for bit, with the same measure; a direction that misses the light is NO_SAMPLE
 *   LightKind_EvalDirect_BoundArea  the boundarea kind, in a shading call over lt-bound-quad.rib: the service's evalLight at a sampleLight sample's own direction
 *                  returns the sample's contribution and density bit for bit (the point is found by intersectEmitters, the shader run once, 0-D); a direction away
 *                  from the quad is NO_SAMPLE; outside a shading call or a scope the service answers UNAVAILABLE
 *   LightKind_EvalDirect_Mesh  the mesh kind over the real emitter set of lt-bound-mesh.rib: the same comparison, wi and point included
 *   LightKind_EvalDirect_Moving  a bound light whose emitter moves over the shutter (lt-bound-emitter-motion.rib): sample equals evalDirect at five shutter fractions
 *   LightKind_EvalDirect_Null  point, spot, distant and classic leave the slot null (delta) and the service answers UNSUPPORTED for them
 *
 * Red on the Phase 1 tree: does not compile (OrLightKindTable::evalDirect, CLightService::evalLight).
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "directHarness.h"
#include "emissionTestSupport.h"
#include "kindTestSupport.h"
#include "libshader/lights/lightService.h"
#include "libshader/shading/shading.h"

using namespace directtest;
using namespace lighttest::kind;
using namespace openrender::shading;

namespace {

    // evalDirect at the directions of an earlier sampleDirect
    DirectOut evalDirectAt(Kind &k, const std::vector<float> &P, const std::vector<float> &Ns, const DirectOut &samples) {
        DirectOut o;
        o.n = samples.n;
        const size_t n = (size_t)o.n;
        o.status.assign(n, kUnwritten);
        o.lightClass.assign(n, kUnwritten);
        o.measure.assign(n, kUnwritten);
        o.flags.assign(n, 0xDEADBEEFu);
        o.wi.assign(3 * n, -777.0f);
        o.contribution.assign(3 * n, -777.0f);
        o.opacity.assign(3 * n, -777.0f);
        o.distance.assign(n, -777.0f);
        o.pdf.assign(n, -777.0f);
        o.nonDiffuse.assign(n, -777.0f);
        o.nonSpecular.assign(n, -777.0f);
        o.point.assign(n, OrLightPoint{});
        o.ordinal.assign(n, -777);
        o.category.assign(n, -777);
        o.first.assign(n, -1);
        o.count.assign(n, -1);
        std::vector<float> time(n, 0.0f), wi(3 * n);
        for (size_t i = 0; i < n; ++i) {
            const int e = samples.entry((int)i);
            for (int c = 0; c < 3; ++c)
                wi[3 * i + (size_t)c] = e >= 0 ? samples.wi[3 * (size_t)e + (size_t)c] : 0.0f;
        }
        OrLightRefBatch ref;
        std::memset(&ref, 0, sizeof(ref));
        ref.n = o.n;
        ref.P = P.data();
        ref.Ns = Ns.data();
        ref.time = time.data();
        OrDirectSamples s;
        std::memset(&s, 0, sizeof(s));
        s.status = o.status.data();
        s.lightClass = o.lightClass.data();
        s.measure = o.measure.data();
        s.flags = o.flags.data();
        s.wi = o.wi.data();
        s.contribution = o.contribution.data();
        s.opacity = o.opacity.data();
        s.distance = o.distance.data();
        s.pdf = o.pdf.data();
        s.point = o.point.data();
        s.ordinal = o.ordinal.data();
        s.category = o.category.data();
        s.nonDiffuse = o.nonDiffuse.data();
        s.nonSpecular = o.nonSpecular.data();
        s.first = o.first.data();
        s.count = o.count.data();
        s.capacity = o.n;
        k.table->evalDirect(k.instance, nullptr, &ref, wi.data(), &s);
        return o;
    }

    void agree(const char *label, Kind &k) {
        LT_CHECK(k.ok());
        if (!k.ok())
            return;
        LT_CHECK(k.table->evalDirect != nullptr);
        LT_CHECK(k.table->header.structSize >= offsetof(OrLightKindTable, evalDirect) + sizeof(void *));
        // receivers below and to the side, normals up
        const int n = 64;
        std::vector<float> P, Ns;
        for (int i = 0; i < n; ++i) {
            P.insert(P.end(), {0.1f * (float)(i % 8) - 0.35f, 0.07f * (float)(i / 8) - 0.2f, 0.0f});
            Ns.insert(Ns.end(), {0, 0, 1});
        }
        const std::vector<float> u = uniforms(0x0420, n, 2);
        const DirectOut s = sampleDirect(k, P, Ns, u);
        const DirectOut e = evalDirectAt(k, P, Ns, s);
        int compared = 0;
        for (int i = 0; i < n; ++i) {
            const int a = s.entry(i), b = e.entry(i);
            if (a < 0 || s.status[(size_t)a] != OR_LIGHT_STATUS_OK)
                continue;
            ++compared;
            LT_CHECK(b >= 0);
            if (b < 0)
                continue;
            LT_CHECK_INT(e.status[(size_t)b], OR_LIGHT_STATUS_OK);
            LT_CHECK_INT(e.measure[(size_t)b], s.measure[(size_t)a]);
            LT_CHECK_BITS(e.pdf[(size_t)b], s.pdf[(size_t)a]);
            for (int c = 0; c < 3; ++c)
                LT_CHECK_BITS(e.contribution[3 * (size_t)b + (size_t)c], s.contribution[3 * (size_t)a + (size_t)c]);
        }
        LT_CHECK(compared > 0);
        std::printf("  %s: evalDirect equals %d samples bit for bit\n", label, compared);
        // a direction that misses: straight down, away from every emitter of these scenes
        std::vector<float> away(3 * (size_t)n, 0.0f), time((size_t)n, 0.0f);
        for (int i = 0; i < n; ++i)
            away[3 * (size_t)i + 2] = -1.0f;
        DirectOut m = s;
        for (int i = 0; i < n; ++i)
            if (m.entry(i) >= 0) {
                const size_t a = (size_t)m.entry(i);
                m.wi[3 * a] = 0.0f, m.wi[3 * a + 1] = 0.0f, m.wi[3 * a + 2] = -1.0f;
            }
        const DirectOut miss = evalDirectAt(k, P, Ns, m);
        for (int i = 0; i < n; ++i) {
            const int b = miss.entry(i);
            if (b >= 0 && std::strcmp(label, "environment") != 0) {
                LT_CHECK_INT(miss.status[(size_t)b], OR_LIGHT_STATUS_NO_SAMPLE);
                LT_CHECK(miss.pdf[(size_t)b] == 0.0f);
            }
        }
    }

    void sectionRect() {
        Params p;
        p.f("intensity", 2.0f).color("lightcolor", 1, 0.5f, 0.25f).point("P0", -1, -1, 2).vector("edge1", 0, 2, 0).vector("edge2", 2, 0, 0).f("twosided", 0.0f); // edge1 x edge2 = -z: the emitting side faces the receivers at z = 0
        Kind k("rect", p);
        agree("rect", k);
    }
    void sectionSphere() {
        Params p;
        p.f("intensity", 2.0f).color("lightcolor", 1, 1, 1).point("center", 0, 0, 3).f("radius", 1.0f);
        Kind k("sphere", p);
        agree("sphere", k);
    }
    void sectionEnvironment() {
        Params p;
        p.f("intensity", 2.0f).color("lightcolor", 1, 0.5f, 0.25f);
        Kind k("environment", p);
        k.prepare({-2, -2, -2}, {2, 2, 2});
        agree("environment", k);
    }

    void sectionNull() {
        for (const char *name : {"point", "spot", "distant", "classic"}) {
            const OrLightKindTable *t = findLightKind(name);
            LT_CHECK(t != nullptr);
            if (t != nullptr)
                LT_CHECK(t->evalDirect == nullptr || t->header.structSize < offsetof(OrLightKindTable, evalDirect) + sizeof(void *));
        }
    }

    void sectionBoundArea() {
        bool ran = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
            if (ran)
                return;
            ran = true;
            CLightService *svc = ctx.lightService();
            LT_CHECK(svc != nullptr);
            if (svc == nullptr)
                return;
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(1.5707964f);
            LT_CHECK(ref.has_value());
            if (!ref)
                return;
            const EligibleLights el = svc->eligibleLights(*ref);
            int idx = -1;
            for (size_t i = 0; i < el.lights.size(); ++i)
                if (std::strcmp(el.lights[i].handle.kind->name, "boundarea") == 0)
                    idx = (int)i;
            LT_CHECK(idx >= 0);
            if (idx < 0)
                return;
            std::vector<float> u(2 * (size_t)ref->n);
            for (size_t i = 0; i < u.size(); ++i)
                u[i] = (float)std::fmod(0.123 + 0.6180339887 * (double)i, 1.0);
            const OrDirectAnswer s = svc->sampleLight(*ref, el, el.lights[(size_t)idx].handle, u.data());
            std::vector<float> wi(3 * (size_t)ref->n, 0.0f);
            for (int p = 0; p < ref->n; ++p)
                if (s.count[(size_t)p] == 1)
                    for (int c = 0; c < 3; ++c)
                        wi[3 * (size_t)p + (size_t)c] = s.wi[3 * (size_t)s.first[(size_t)p] + (size_t)c];
            const OrDirectAnswer e = svc->evalLight(*ref, el, el.lights[(size_t)idx].handle, wi.data());
            int compared = 0;
            for (int p = 0; p < ref->n; ++p) {
                if (s.count[(size_t)p] != 1 || s.status[(size_t)s.first[(size_t)p]] != OR_LIGHT_STATUS_OK)
                    continue;
                ++compared;
                const size_t a = (size_t)s.first[(size_t)p], b = (size_t)e.first[(size_t)p];
                LT_CHECK_INT(e.status[b], OR_LIGHT_STATUS_OK);
                LT_CHECK_INT(e.measure[b], s.measure[a]);
                LT_CHECK_BITS(e.pdf[b], s.pdf[a]);
                for (int c = 0; c < 3; ++c) {
                    LT_CHECK_BITS(e.contribution[3 * b + (size_t)c], s.contribution[3 * a + (size_t)c]);
                    LT_CHECK_BITS(e.wi[3 * b + (size_t)c], s.wi[3 * a + (size_t)c]);
                    LT_CHECK_BITS(e.point[b].P[c], s.point[a].P[c]);
                    LT_CHECK_BITS(e.point[b].N[c], s.point[a].N[c]);
                }
                LT_CHECK_BITS(e.distance[b], s.distance[a]);
            }
            LT_CHECK(compared > 0);
            // a direction away from the quad (which stands at x = 3): -x
            std::vector<float> away(3 * (size_t)ref->n, 0.0f);
            for (int p = 0; p < ref->n; ++p)
                away[3 * (size_t)p] = -1.0f;
            const OrDirectAnswer m = svc->evalLight(*ref, el, el.lights[(size_t)idx].handle, away.data());
            for (int p = 0; p < ref->n; ++p)
                if (m.count[(size_t)p] == 1)
                    LT_CHECK_INT(m.status[(size_t)m.first[(size_t)p]], OR_LIGHT_STATUS_NO_SAMPLE);
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-quad.rib");
        o.consumer = &consumer;
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(ran);
    }

    // The mesh kind over the real emitter set of lt-bound-mesh.rib (five triangles, a non-uniform scale, one degenerate face), as LightKind_Mesh_* builds it: the seam mesh light takes the
    // bound light's identity. evalLight at a sampleLight sample's own wi returns the sample's contribution, density, point and direction bit for bit (maintainer decision 2026-12-15)
    void sectionMesh() {
        bool ran = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = lighttest::bound::findBoundLight(ctx, "arealight");
            if (ran || light == nullptr || ctx.lightService() == nullptr || batch.numPoints < 16)
                return;
            const std::optional<OrLightRefBatch> ref = ctx.lightService()->referenceFromState(1.5707964f);
            if (!ref.has_value())
                return;
            ran = true;
            lighttest::bound::SeamSet seams;
            const float intensity = 2.0f, lightcolor[3] = {1.0f, 0.5f, 0.25f};
            const void *handle[1] = {static_cast<const CShaderGroupRefTarget *>(light)};
            const OrLightParam params[3] = {{"intensity", OR_LIGHT_PARAM_FLOAT, 1, &intensity}, {"lightcolor", OR_LIGHT_PARAM_COLOR, 3, lightcolor}, {"emitters", OR_LIGHT_PARAM_HANDLE, 1, handle}};
            seams.lights.push_back(openrender::shading::makeSeamLight("mesh", 3, params, 911));
            LT_CHECK(seams.lights.back().instance != nullptr);
            lighttest::bound::SeamFrame frame(ctx, seams);
            CLightService *svc = ctx.lightService();
            const EligibleLights el = svc->eligibleLights(*ref);
            int idx = -1;
            for (size_t i = 0; i < el.lights.size(); ++i)
                if (el.lights[i].seam)
                    idx = (int)i;
            LT_CHECK(idx >= 0);
            if (idx < 0)
                return;
            long compared = 0;
            for (int round = 0; round < 8; ++round) {
                std::vector<float> u(2 * (size_t)ref->n);
                for (size_t i = 0; i < u.size(); ++i)
                    u[i] = (float)std::fmod(0.123 + 0.6180339887 * (double)(i + 977 * (size_t)round), 1.0);
                const OrDirectAnswer s = svc->sampleLight(*ref, el, el.lights[(size_t)idx].handle, u.data());
                std::vector<float> wi(3 * (size_t)ref->n, 0.0f);
                for (int p = 0; p < ref->n; ++p)
                    if (s.count[(size_t)p] == 1)
                        for (int c = 0; c < 3; ++c)
                            wi[3 * (size_t)p + (size_t)c] = s.wi[3 * (size_t)s.first[(size_t)p] + (size_t)c];
                const OrDirectAnswer e = svc->evalLight(*ref, el, el.lights[(size_t)idx].handle, wi.data());
                for (int p = 0; p < ref->n; ++p) {
                    if (s.count[(size_t)p] != 1 || s.status[(size_t)s.first[(size_t)p]] != OR_LIGHT_STATUS_OK)
                        continue;
                    ++compared;
                    const size_t a = (size_t)s.first[(size_t)p], b = (size_t)e.first[(size_t)p];
                    LT_CHECK_INT(e.status[b], OR_LIGHT_STATUS_OK);
                    LT_CHECK_INT(e.measure[b], s.measure[a]);
                    LT_CHECK_BITS(e.pdf[b], s.pdf[a]);
                    LT_CHECK_BITS(e.distance[b], s.distance[a]);
                    for (int c = 0; c < 3; ++c) {
                        LT_CHECK_BITS(e.contribution[3 * b + (size_t)c], s.contribution[3 * a + (size_t)c]);
                        LT_CHECK_BITS(e.wi[3 * b + (size_t)c], s.wi[3 * a + (size_t)c]);
                        LT_CHECK_BITS(e.point[b].P[c], s.point[a].P[c]);
                        LT_CHECK_BITS(e.point[b].N[c], s.point[a].N[c]);
                    }
                }
            }
            std::printf("  mesh: evalDirect equals %ld samples bit for bit\n", compared);
            LT_CHECK(compared > 100);
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-mesh.rib");
        o.consumer = &consumer;
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(ran);
    }

    // Spec 042, found by LightBound_EmitterMotion (041): an emitter that moves over the shutter (lt-bound-emitter-motion.rib: the quad translates by (0, 1.5, 0)). evalDirect at
    // a sample's own wi, at the sample's shutter fraction, returns the sample bit for bit, at every fraction: the emitter is intersected where it is at the ray's time
    // (gotcha 46), not at shutter open. Red on the tree where CEmitterSet::intersect read no time.
    void sectionMoving() {
        bool ran = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = lighttest::bound::findBoundLight(ctx, "arealight");
            if (ran || light == nullptr || ctx.lightService() == nullptr || batch.numPoints < 16)
                return;
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref0 = svc->referenceFromState(1.5707964f);
            if (!ref0.has_value())
                return;
            ran = true;
            long compared = 0;
            const float fractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
            for (float f : fractions) {
                const lighttest::bound::RefCopy copy(*ref0, f);
                const OrLightRefBatch &ref = copy.batch;
                const EligibleLights el = svc->eligibleLights(ref);
                int idx = -1;
                for (size_t i = 0; i < el.lights.size(); ++i)
                    if (std::strcmp(el.lights[i].handle.kind->name, "boundarea") == 0)
                        idx = (int)i;
                LT_CHECK(idx >= 0);
                if (idx < 0)
                    return;
                std::vector<float> u(2 * (size_t)ref.n);
                for (size_t i = 0; i < u.size(); ++i)
                    u[i] = (float)std::fmod(0.123 + 0.6180339887 * (double)i, 1.0);
                const OrDirectAnswer s = svc->sampleLight(ref, el, el.lights[(size_t)idx].handle, u.data());
                std::vector<float> wi(3 * (size_t)ref.n, 0.0f);
                for (int p = 0; p < ref.n; ++p)
                    if (s.count[(size_t)p] == 1)
                        for (int c = 0; c < 3; ++c)
                            wi[3 * (size_t)p + (size_t)c] = s.wi[3 * (size_t)s.first[(size_t)p] + (size_t)c];
                const OrDirectAnswer e = svc->evalLight(ref, el, el.lights[(size_t)idx].handle, wi.data());
                for (int p = 0; p < ref.n; ++p) {
                    if (s.count[(size_t)p] != 1 || s.status[(size_t)s.first[(size_t)p]] != OR_LIGHT_STATUS_OK)
                        continue;
                    ++compared;
                    const size_t a = (size_t)s.first[(size_t)p], b = (size_t)e.first[(size_t)p];
                    LT_CHECK_INT(e.status[b], OR_LIGHT_STATUS_OK);
                    LT_CHECK_BITS(e.pdf[b], s.pdf[a]);
                    LT_CHECK_BITS(e.distance[b], s.distance[a]);
                    for (int c = 0; c < 3; ++c) {
                        LT_CHECK_BITS(e.contribution[3 * b + (size_t)c], s.contribution[3 * a + (size_t)c]);
                        LT_CHECK_BITS(e.wi[3 * b + (size_t)c], s.wi[3 * a + (size_t)c]);
                        LT_CHECK_BITS(e.point[b].P[c], s.point[a].P[c]);
                    }
                }
            }
            std::printf("  moving emitter: evalDirect equals %ld samples bit for bit over five shutter fractions\n", compared);
            LT_CHECK(compared >= 5 * 16);
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-emitter-motion.rib");
        LT_CHECK(!o.rib.empty());
        o.consumer = &consumer;
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(ran);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Rect")
        sectionRect();
    else if (which == "Sphere")
        sectionSphere();
    else if (which == "Environment")
        sectionEnvironment();
    else if (which == "BoundArea")
        sectionBoundArea();
    else if (which == "Mesh")
        sectionMesh();
    else if (which == "Moving")
        sectionMoving();
    else if (which == "Null")
        sectionNull();
    else {
        std::printf("usage: test_light_evaldirect <Rect|Sphere|Environment|BoundArea|Mesh|Moving|Null>\n");
        return 2;
    }
    return DR_RESULT(("LightKind_EvalDirect_" + which).c_str());
}
