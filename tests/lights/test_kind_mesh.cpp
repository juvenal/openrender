/*
 * Spec 041, Phase 9 (T105), LightKind_Mesh_* (labels light_service, shading): the `mesh` kind of research R9 / light-abi.md, US1-5, FR-011. Its radiance is its own
 * (Le = intensity x lightcolor, one-sided along the emitter normal); the point comes from the emitter set of a bound light through the unchanged IAreaLightSampler; the density is
 * converted to solid angle at the reference point, pdf = (r^2 / |cos thetaL|) / totalArea, NO_SAMPLE at grazing angles and behind the emitter. The kind reaches the sampler through the
 * host the service gives it (the shading context). One program, one section per process:
 *
 *   SolidAngleConversion  an IAreaLightSampler double over one quad (no shading state: a context with a service and a frame holding the seam light): for receivers in front of, beside,
 *                         at an angle to and behind the emitter, the sample's pdf equals r^2 / (|cos thetaL| A) recomputed from the sample's own point and normal (4 FLT_EPSILON); the
 *                         class is AREA, the measure SOLID_ANGLE, the contribution (2, 1, 0.5); a receiver IN the emitter's plane (cos 0) and one BEHIND it answer NO_SAMPLE with a zero
 *                         contribution, measure NONE, pdf 0.
 *   DensityAgainstDraws   the density against what the kind DRAWS, not against its own formula: E[1 / pdf] over area-uniform draws is the solid angle of the emitter seen from the receiver
 *                         (the quad's closed form, Van Oosterom and Strakosh), and E[(n_r . w)+ / pdf] is its Lambert irradiance (the polygon closed form), both within mcStats.h's
 *                         5 sigma / sqrt(N) at N = 64 batches of 1024 draws and at most 2%. A pdf that is wrong by a factor of r or of the cosine (but draws the same points) fails
 *                         here and passes the draw-proportion test below: that is the mutation of validation.md that breaks the pdf only.
 *   PdfAgreement          pdfDirect at the sample's own point and direction returns the sample's pdf and measure bit for bit (light-abi.md rule 2).
 *   NoSampler, NoEmitters a mesh seam light whose context has no area-light sampler, or whose identity names a light with no emitting area, answers UNAVAILABLE at every point of
 *                         sampleLight and sampleDirect (no sample, measure NONE, pdf 0, a zero contribution, nothing non-finite, no crash; listed with the class NOT_WIRED, so never
 *                         selected), and pdfDirect gives no density.
 *   AreaProportional      the real emitter set (lt-bound-mesh.rib: five triangles of very different areas in a tilted plane under Translate 3 0 2 and the NON-UNIFORM Scale 1 3 0.5, one
 *                         face degenerate), raytrace, one thread; the seam mesh light takes the bound light's identity (the receiver switches the bound light off, so only the seam light
 *                         lights it, and the bound light's own emitter never blocks): the triangle counts of 102400 fixed-seed draws pass a chi-square at p = 0.001 against the TRANSFORMED
 *                         areas (3 degrees of freedom), the degenerate face is never drawn, every point lies in a triangle, and the total area the sampler reports is the sum of the areas.
 *   DensityOnScene        on the same scene: the point's normal is the true normal of the transformed triangle (the inverse transpose of the non-uniform scale, not the transform of the
 *                         object-space normal), every sample's pdf equals r^2 / (|cos| totalArea) from that point and normal, and E[1 / pdf] is the sum of the triangles' solid angles
 *                         (the faces are coplanar and do not overlap), at every receiver point.
 *
 * Red on the Phase 8 tree: the kind is a stub answering UNSUPPORTED (and does not reach the sampler: the service gives it no host).
 */
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>

#include "boundTestSupport.h"
#include "mcStats.h"

using namespace lighttest;
using namespace lighttest::bound;

namespace {

    const float kLe[3] = {2.0f, 1.0f, 0.5f}; // intensity 2, lightcolor (1, 0.5, 0.25)

    bool addMeshLe(SeamSet &seams, const void *emitters, uint64_t key) {
        const float intensity = 2.0f, lightcolor[3] = {1.0f, 0.5f, 0.25f};
        const void *handle[1] = {emitters};
        const OrLightParam params[3] = {{"intensity", OR_LIGHT_PARAM_FLOAT, 1, &intensity}, {"lightcolor", OR_LIGHT_PARAM_COLOR, 3, lightcolor}, {"emitters", OR_LIGHT_PARAM_HANDLE, 1, handle}};
        seams.lights.push_back(openrender::shading::makeSeamLight("mesh", 3, params, key));
        return seams.lights.back().instance != nullptr;
    }

    // the emitter of the double: a quad at z = 2, 2 x 2, normal -z (toward receivers below it)
    const V3 kP0 = {-1, -1, 2}, kE1 = {0, 2, 0}, kE2 = {2, 0, 0};

    int findMesh(const EligibleLights &el) {
        for (size_t k = 0; k < el.lights.size(); ++k)
            if (el.lights[k].seam)
                return (int)k;
        return -1;
    }

    void solidAngleConversion() {
        SeamSet seams;
        int dummy = 0;
        LT_CHECK(addMeshLe(seams, &dummy, 801));
        StandaloneService s(seams);
        QuadSampler quad(kP0, kE1, kE2);
        s.context->setAreaLightSampler(&quad);
        // receivers: below the middle, off to the side and tilted, near the edge, IN the emitter's plane (outside the quad), BEHIND the emitter
        const std::vector<V3> pts = {{0, 0, 0}, {0.3, -0.2, 1.0}, {1.5, 0.5, 0.2}, {3, 0, 2}, {0, 0, 3}};
        const int perPoint = 64;
        std::vector<V3> all;
        for (const V3 &p : pts)
            for (int k = 0; k < perPoint; ++k)
                all.push_back(p);
        RefPoints ref(all);
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        const int idx = findMesh(el);
        LT_CHECK(idx >= 0);
        if (idx < 0)
            return;
        std::vector<float> u = uniforms(11, (int)all.size(), 2);
        const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[(size_t)idx].handle, u.data());
        long ok = 0, noSample = 0;
        for (size_t i = 0; i < all.size(); ++i) {
            const int e = entryOf(a, (int)i);
            LT_CHECK(e >= 0);
            if (e < 0)
                continue;
            const size_t pi = i / (size_t)perPoint;
            const bool front = pi <= 2; // the three receivers in front of the emitter
            if (!front) {
                ++noSample;
                LT_CHECK_INT(a.status[(size_t)e], OR_LIGHT_STATUS_NO_SAMPLE); // in the plane, or behind
                LT_CHECK_INT(a.measure[(size_t)e], OR_LIGHT_MEASURE_NONE);
                LT_CHECK_BITS(a.pdf[(size_t)e], 0.0f);
                for (int k = 0; k < 3; ++k)
                    LT_CHECK_BITS(a.contribution[3 * (size_t)e + (size_t)k], 0.0f);
                continue;
            }
            ++ok;
            LT_CHECK_INT(a.status[(size_t)e], OR_LIGHT_STATUS_OK);
            LT_CHECK_INT(a.lightClass[(size_t)e], OR_LIGHT_AREA);
            LT_CHECK_INT(a.measure[(size_t)e], OR_LIGHT_MEASURE_SOLID_ANGLE);
            for (int k = 0; k < 3; ++k)
                LT_CHECK_BITS(a.contribution[3 * (size_t)e + (size_t)k], kLe[k]);
            const V3 x = vec(a.point[(size_t)e]), n = normalize(vec(a.point[(size_t)e].N)), recv = all[i];
            const V3 d = x - recv;
            const double r2 = dot(d, d), cosl = std::fabs(dot(n, normalize(d)));
            const double expected = r2 / (cosl * quad.area());
            if (std::fabs(a.pdf[(size_t)e] - expected) > 4.0 * FLT_EPSILON * expected)
                LT_CHECK_NEAR(a.pdf[(size_t)e], expected, 4.0 * FLT_EPSILON * expected);
        }
        std::printf("  conversion: %ld samples checked against r^2 / (|cos| A), %ld receivers in the plane or behind answered NO_SAMPLE\n", ok, noSample);
        LT_CHECK(ok == 3 * perPoint && noSample == 2 * perPoint);
    }

    // the sampler double of a light with no emitting area (the identity names a light that has none)
    class EmptySampler : public IAreaLightSampler {
        public:
            AreaLightInfo areaLight(CShadingContext &, const CShaderGroupRefTarget *) override {
                AreaLightInfo info;
                info.bound = true;
                info.totalArea = 0.0;
                return info;
            }
            void sampleEmitters(CShadingContext &, const CShaderGroupRefTarget *, int, const float *, const float *, const float *, float **, float *) override {
                lighttest::fail(__FILE__, __LINE__, "sampleEmitters called for a light with no emitting area");
            }
    };

    // a seam mesh light whose context has no area-light sampler, or whose identity names a light with no emitters, answers UNAVAILABLE at every point: no sample, no density, no
    // contribution, nothing non-finite, no crash (light-abi.md "mesh"); it is not listed as selectable (class NOT_WIRED)
    void unavailableAnswers(bool withEmptySampler) {
        SeamSet seams;
        int dummy = 0;
        LT_CHECK(addMeshLe(seams, &dummy, 804));
        StandaloneService s(seams);
        EmptySampler empty;
        if (withEmptySampler)
            s.context->setAreaLightSampler(&empty);
        std::vector<V3> pts;
        for (int i = 0; i < 16; ++i)
            pts.push_back(V3{0.1 * i, -0.05 * i, 0.5});
        RefPoints ref(pts);
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        const int idx = findMesh(el);
        LT_CHECK(idx >= 0); // listed (a seam light is always in the list) ...
        if (idx < 0)
            return;
        LT_CHECK_INT(el.lights[(size_t)idx].lightClass, OR_LIGHT_NOT_WIRED_CLASS); // ... as a class that is never selected
        std::vector<float> u = uniforms(3, (int)pts.size(), 3);
        std::vector<float> u2((size_t)pts.size() * 2, 0.5f);
        const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[(size_t)idx].handle, u2.data());
        const OrDirectAnswer d = s.service->sampleDirect(ref.batch, el, u.data());
        for (int pass = 0; pass < 2; ++pass) {
            const OrDirectAnswer &r = pass == 0 ? a : d;
            LT_CHECK_INT(r.numPoints, (int)pts.size());
            for (int i = 0; i < r.numPoints; ++i) {
                const int e = entryOf(r, i);
                LT_CHECK(e >= 0);
                if (e < 0)
                    continue;
                LT_CHECK(r.status[(size_t)e] == OR_LIGHT_STATUS_UNAVAILABLE || (pass == 1 && r.status[(size_t)e] == OR_LIGHT_STATUS_NO_SAMPLE)); // sampleDirect has nothing to select
                LT_CHECK_INT(r.measure[(size_t)e], OR_LIGHT_MEASURE_NONE);
                LT_CHECK_BITS(r.pdf[(size_t)e], 0.0f);
                for (int k = 0; k < 3; ++k)
                    LT_CHECK_BITS(r.contribution[3 * (size_t)e + (size_t)k], 0.0f);
                LT_CHECK(finite3(&r.wi[3 * (size_t)e]) && std::isfinite(r.distance[(size_t)e]));
            }
        }
        // pdfDirect: no density
        std::vector<OrLightHandle> h(pts.size(), el.lights[(size_t)idx].handle);
        std::vector<OrLightPoint> p(pts.size());
        std::vector<float> wi(3 * pts.size(), 0.0f), pdf(pts.size(), -1.0f), sel(pts.size(), -1.0f);
        std::vector<uint8_t> meas(pts.size(), 99);
        s.service->pdfDirect(ref.batch, el, h.data(), p.data(), wi.data(), pdf.data(), meas.data(), sel.data());
        for (size_t i = 0; i < pts.size(); ++i) {
            LT_CHECK_BITS(pdf[i], 0.0f);
            LT_CHECK_INT(meas[i], OR_LIGHT_MEASURE_NONE);
        }
    }

    void densityAgainstDraws() {
        SeamSet seams;
        int dummy = 0;
        LT_CHECK(addMeshLe(seams, &dummy, 802));
        StandaloneService s(seams);
        QuadSampler quad(kP0, kE1, kE2);
        s.context->setAreaLightSampler(&quad);
        const V3 recv = {0.4, -0.3, 0.2};
        const V3 nr = normalize(V3{0.2, 0.1, 1.0}); // a tilted receiver
        const double omega = parallelogramSolidAngle(recv, kP0, kE1, kE2);
        const std::vector<V3> corners = {kP0, kP0 + kE1, kP0 + kE1 + kE2, kP0 + kE2};
        const double lambert = lambertPolygonIrradiance(corners, recv, nr);
        const int batches = 64, per = 1024;
        std::vector<V3> all((size_t)per, recv);
        RefPoints ref(all);
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        const int idx = findMesh(el);
        LT_CHECK(idx >= 0);
        if (idx < 0)
            return;
        Pcg rng(31);
        std::vector<std::vector<double>> inv((size_t)batches), cosw((size_t)batches);
        long noSamples = 0;
        for (int b = 0; b < batches; ++b) {
            std::vector<float> u(2 * (size_t)per);
            for (float &v : u)
                v = rng.next();
            const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[(size_t)idx].handle, u.data());
            double si = 0, sc = 0;
            for (int i = 0; i < per; ++i) {
                const int e = entryOf(a, i);
                if (e < 0 || a.status[(size_t)e] != OR_LIGHT_STATUS_OK || !(a.pdf[(size_t)e] > 0.0f)) {
                    ++noSamples;
                    continue;
                }
                const V3 w = normalize(vec(a.point[(size_t)e]) - recv);
                si += 1.0 / (double)a.pdf[(size_t)e];
                sc += std::max(0.0, dot(nr, w)) / (double)a.pdf[(size_t)e];
            }
            inv[(size_t)b] = {si / per};
            cosw[(size_t)b] = {sc / per};
        }
        LT_CHECK_INT(noSamples, 0);
        mcCheck(__FILE__, __LINE__, "E[1 / pdf] = the solid angle of the emitter", batches, [&](int b) { return inv[(size_t)b][0]; }, omega);
        mcCheck(__FILE__, __LINE__, "E[(n . w)+ / pdf] = the Lambert irradiance of the emitter", batches, [&](int b) { return cosw[(size_t)b][0]; }, lambert);
    }

    void pdfAgreement() {
        SeamSet seams;
        int dummy = 0;
        LT_CHECK(addMeshLe(seams, &dummy, 803));
        StandaloneService s(seams);
        QuadSampler quad(kP0, kE1, kE2);
        s.context->setAreaLightSampler(&quad);
        std::vector<V3> all;
        for (int i = 0; i < 256; ++i)
            all.push_back(V3{-0.8 + 0.0063 * i, 0.5 - 0.004 * i, 0.1 + 0.002 * i});
        RefPoints ref(all);
        const EligibleLights el = s.service->eligibleLights(ref.batch);
        const int idx = findMesh(el);
        LT_CHECK(idx >= 0);
        if (idx < 0)
            return;
        std::vector<float> u = uniforms(5, (int)all.size(), 2);
        const OrDirectAnswer a = s.service->sampleLight(ref.batch, el, el.lights[(size_t)idx].handle, u.data());
        const int n = (int)all.size();
        std::vector<OrLightHandle> h((size_t)n);
        std::vector<OrLightPoint> pts((size_t)n);
        std::vector<float> wi(3 * (size_t)n), pdf((size_t)n, -1.0f), pdfSel((size_t)n, -1.0f);
        std::vector<uint8_t> meas((size_t)n, 99);
        for (int i = 0; i < n; ++i) {
            const int e = entryOf(a, i);
            LT_CHECK(e >= 0);
            if (e < 0)
                return;
            h[(size_t)i] = a.light[(size_t)e];
            pts[(size_t)i] = a.point[(size_t)e];
            for (int k = 0; k < 3; ++k)
                wi[3 * (size_t)i + (size_t)k] = a.wi[3 * (size_t)e + (size_t)k];
        }
        s.service->pdfDirect(ref.batch, el, h.data(), pts.data(), wi.data(), pdf.data(), meas.data(), pdfSel.data());
        long agree = 0;
        for (int i = 0; i < n; ++i) {
            const int e = entryOf(a, i);
            if (a.status[(size_t)e] != OR_LIGHT_STATUS_OK)
                continue;
            LT_CHECK_BITS(pdf[(size_t)i], a.pdf[(size_t)e]);
            LT_CHECK_INT(meas[(size_t)i], a.measure[(size_t)e]);
            ++agree;
        }
        LT_CHECK(agree >= 128);
        std::printf("  pdfDirect agrees with the sample's own pdf and measure bit for bit at %ld points\n", agree);
    }

    // ---- the real emitter set, in a shading call ---------------------------------------------------------------------------------

    struct SceneRun {
            bool ran = false;
            std::string failure;
    };

    template <typename F>
    void inScene(F body) {
        std::mutex lock;
        bool done = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr || batch.numPoints < 16)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            const std::optional<OrLightRefBatch> ref = ctx.lightService()->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            done = true;
            SeamSet seams;
            LT_CHECK(addMeshLe(seams, static_cast<const CShaderGroupRefTarget *>(light), 910));
            SeamFrame frame(ctx, seams);
            body(ctx, light, *ref, batch.numPoints);
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-bound-mesh.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
    }

    constexpr int kCalls = 1600;

    void areaProportional() {
        inScene([&](CShadingContext &ctx, CShaderInstance *light, const OrLightRefBatch &ref, int np) {
            const std::vector<MeshTri> mesh = meshTriangles();
            const double total = meshTotalArea(mesh);
            const double reported = ctx.areaLightSampler()->areaLight(ctx, light).totalArea;
            std::printf("  the sampler's totalArea %.9g, the sum of the five faces' areas %.9g\n", reported, total);
            LT_CHECK_NEAR(reported, total, 1e-5 * total);
            CLightService *svc = ctx.lightService();
            const EligibleLights el = svc->eligibleLights(ref);
            const int idx = findMesh(el);
            LT_CHECK(idx >= 0);
            LT_CHECK(eligibleIndex(el, light) < 0); // the receiver switched the bound light off: only the seam mesh light is there
            if (idx < 0)
                return;
            std::vector<long> count(mesh.size(), 0);
            long samples = 0, outside = 0, notOk = 0;
            Pcg rng(0xC41);
            std::vector<float> u(2 * (size_t)ref.n);
            for (int c = 0; c < kCalls; ++c) {
                for (float &v : u)
                    v = rng.next();
                const OrDirectAnswer a = svc->sampleLight(ref, el, el.lights[(size_t)idx].handle, u.data());
                for (int i = 0; i < np && i < a.numPoints; ++i) {
                    const int e = entryOf(a, i);
                    if (e < 0 || a.status[(size_t)e] != OR_LIGHT_STATUS_OK) {
                        ++notOk;
                        continue;
                    }
                    ++samples;
                    const int k = meshTriangleOf(mesh, vec(a.point[(size_t)e]));
                    if (k < 0)
                        ++outside;
                    else
                        ++count[(size_t)k];
                }
            }
            double chi = 0;
            int cells = 0;
            for (size_t k = 0; k < mesh.size(); ++k) {
                if (!(mesh[k].area > 1e-12)) {
                    LT_CHECK_INT(count[k], 0); // the degenerate face is never drawn
                    continue;
                }
                const double expected = (double)samples * mesh[k].area / total, d = (double)count[k] - expected;
                chi += d * d / expected;
                ++cells;
                std::printf("  triangle %zu: area %.6f, expected %.1f draws, got %ld\n", k, mesh[k].area, expected, count[k]);
            }
            const double critical = chiSquareCritical(cells - 1);
            std::printf("  %ld draws, %ld outside every triangle, %ld without a sample; chi-square %.3f (%d dof, critical %.3f at p = 0.001)\n", samples, outside, notOk, chi, cells - 1, critical);
            LT_CHECK(samples > 90000);
            LT_CHECK_INT(outside, 0);
            LT_CHECK_INT(notOk, 0);
            LT_CHECK_INT(cells, 4);
            LT_CHECK(chi <= critical);
        });
    }

    void densityOnScene() {
        inScene([&](CShadingContext &ctx, CShaderInstance *light, const OrLightRefBatch &ref, int np) {
            const std::vector<MeshTri> mesh = meshTriangles();
            const double total = meshTotalArea(mesh);
            CLightService *svc = ctx.lightService();
            const EligibleLights el = svc->eligibleLights(ref);
            const int idx = findMesh(el);
            LT_CHECK(idx >= 0);
            (void)light;
            if (idx < 0)
                return;
            std::vector<double> omega((size_t)np, 0.0);
            for (int i = 0; i < np; ++i) {
                const V3 P{ref.P[3 * i], ref.P[3 * i + 1], ref.P[3 * i + 2]};
                for (const MeshTri &t : mesh)
                    if (t.area > 1e-12)
                        omega[(size_t)i] += triangleSolidAngle(P, t.p[0], t.p[1], t.p[2]);
            }
            Pcg rng(0xD35);
            std::vector<float> u(2 * (size_t)ref.n);
            long normalBad = 0, conversionBad = 0, notOk = 0, checked = 0;
            double worstNormal = 0.0, worstConversion = 0.0;
            std::vector<std::vector<double>> inv((size_t)kCalls, std::vector<double>((size_t)np, 0.0));
            for (int c = 0; c < kCalls; ++c) {
                for (float &v : u)
                    v = rng.next();
                const OrDirectAnswer a = svc->sampleLight(ref, el, el.lights[(size_t)idx].handle, u.data());
                for (int i = 0; i < np && i < a.numPoints; ++i) {
                    const int e = entryOf(a, i);
                    if (e < 0 || a.status[(size_t)e] != OR_LIGHT_STATUS_OK) {
                        ++notOk;
                        continue;
                    }
                    const V3 x = vec(a.point[(size_t)e]);
                    const int k = meshTriangleOf(mesh, x);
                    if (k < 0)
                        continue;
                    ++checked;
                    // the true normal of the transformed triangle, not the transform of the object-space normal
                    const V3 n = normalize(vec(a.point[(size_t)e].N));
                    const double dn = length(n - mesh[(size_t)k].n);
                    worstNormal = std::max(worstNormal, dn);
                    if (dn > 1e-4)
                        ++normalBad;
                    const V3 P{ref.P[3 * i], ref.P[3 * i + 1], ref.P[3 * i + 2]};
                    const V3 d = x - P;
                    const double r2 = dot(d, d), cosl = std::fabs(dot(mesh[(size_t)k].n, normalize(d)));
                    const double expected = r2 / (cosl * total);
                    const double rel = std::fabs(a.pdf[(size_t)e] - expected) / expected;
                    worstConversion = std::max(worstConversion, rel);
                    if (rel > 1e-4)
                        ++conversionBad;
                    inv[(size_t)c][(size_t)i] = 1.0 / (double)a.pdf[(size_t)e] / omega[(size_t)i];
                }
            }
            std::printf("  %ld samples: the normal differs from the transformed triangle's true normal by at most %.3g (%ld over 1e-4); the pdf from that normal differs by at most %.3g relative "
                        "(%ld over 1e-4); %ld without a sample\n", checked, worstNormal, normalBad, worstConversion, conversionBad, notOk);
            LT_CHECK_INT(normalBad, 0);
            LT_CHECK_INT(conversionBad, 0);
            LT_CHECK_INT(notOk, 0);
            // E[1 / pdf] against the sum of the triangles' solid angles, averaged over the receiver's points (each normalised by its own solid angle): 1
            mcCheck(__FILE__, __LINE__, "E[1 / pdf] / (the faces' solid angle), over the receiver points", kCalls, [&](int c) {
                double s = 0;
                for (int i = 0; i < np; ++i)
                    s += inv[(size_t)c][(size_t)i];
                return s / np;
            }, 1.0);
        });
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_kind_mesh <SolidAngleConversion|DensityAgainstDraws|PdfAgreement|NoSampler|NoEmitters|AreaProportional|DensityOnScene>\n");
        return 2;
    }
    const std::string section = argv[1];
    if (section == "SolidAngleConversion")
        solidAngleConversion();
    else if (section == "DensityAgainstDraws")
        densityAgainstDraws();
    else if (section == "PdfAgreement")
        pdfAgreement();
    else if (section == "NoSampler")
        unavailableAnswers(false);
    else if (section == "NoEmitters")
        unavailableAnswers(true);
    else if (section == "AreaProportional")
        areaProportional();
    else if (section == "DensityOnScene")
        densityOnScene();
    else
        return 2;
    return LT_RESULT(("LightKind_Mesh_" + section).c_str());
}
