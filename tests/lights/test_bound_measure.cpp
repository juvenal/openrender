/*
 * Spec 041, Phase 9 (T103), LightBound_{Measure,NoEmitter,MixedScene,SelfSkip,Off}-{rslo,slo} (labels light_service, shading): US3-2 to US3-4, FR-020, edge cases. One program, one
 * section per process, all in a consumer hook of a raytrace session (one thread, `camerahits "hits"`: one batch of 64 points) over spec 057's quad probe scenes:
 *
 *   measure     lt-bound-quad.rib: the service's samples of the bound light are measure AREA, class AREA, flags exactly GEOMETRY_IN_CONTRIBUTION (not DELTA, not TRACES_OWN_VISIBILITY),
 *               Cl the shader's own value, intensity x emitter cosine / r^2 (1e-4 relative: the renderer adds no weight), pdf = 1 / totalArea (the area the context's IAreaLightSampler reports, 4), pdfSelect 1, opacity (1, 1, 1), Cl above 0, the light point on the emitter (x = 3, y and z
 *               in range, the normal along -x) and wi = the unit vector to it, distance its length; and pdfDirect at a sample's own point and direction returns the same density
 *               and measure bit for bit (OrDirectSamples.measure, .pdf, .flags). At least half the points have a sample (the others are behind the emitter's cone).
 *   noemitter   lt-bound-noemitter.rib: a bound light whose block holds only a Points primitive: it is not in the eligible list, whatever the batch, and spec 057's report ("has no
 *               emitting geometry") appears once in the whole session, not once per call (the session's warnings, 40 calls per batch).
 *   mixed       lt-bound-mixed.rib: the bound light and a classic pointlight: both eligible; the bound light's samples are class AREA with measure AREA, the pointlight's DELTA_POSITION
 *               with measure DELTA.
 *   selfskip    lt-bound-selfskip.rib: the emitter is visible and shaded by the consumer: for the batch of the emitter's own points (`currentAttributes->areaLight` is the light) the
 *               light is NOT eligible; for the receiver plane's batch it is. Both kinds of batch are seen.
 *   off         lt-bound-off.rib: the receiver says Attribute "arealight" "string mode" ["off"]: the light is not eligible.
 *
 * Red on the Phase 8 tree: the bound light is listed as not wired (a class of no samples), a light with no emitters, one switched off and a self-receiver are all listed, and the
 * samples of the bound light are UNAVAILABLE.
 */
#include <cstdio>
#include <mutex>

#include "boundTestSupport.h"

using namespace lighttest;
using namespace lighttest::bound;

namespace {

    SessionOptions options(const std::string &scene, const std::string &format, CHarnessConsumer *consumer) {
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = consumer;
        o.rib = readSourceFile("tests/lights/scenes/" + scene);
        return o;
    }

    void measure(const std::string &format) {
        std::mutex lock;
        long points = 0, samples = 0, bad = 0, pdfAgree = 0, pdfDisagree = 0, batches = 0;
        std::string firstBad;
        auto fail = [&](const std::string &w) {
            ++bad;
            if (firstBad.empty())
                firstBad = w;
        };
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            ++batches;
            const double totalArea = ctx.areaLightSampler()->areaLight(ctx, light).totalArea;
            if (std::fabs(totalArea - kQuadArea) > 1e-6)
                fail("totalArea is not 4");
            const EligibleLights el = svc->eligibleLights(*ref);
            const int idx = eligibleIndex(el, light);
            if (idx < 0) {
                fail("the bound light is not eligible");
                return;
            }
            std::vector<float> u(2 * (size_t)ref->n);
            Pcg rng(77);
            for (float &v : u)
                v = rng.next();
            const OrDirectAnswer a = svc->sampleLight(*ref, el, el.lights[(size_t)idx].handle, u.data());
            std::vector<OrLightHandle> handles;
            std::vector<OrLightPoint> pts;
            std::vector<float> wis;
            std::vector<float> ansPdf;
            std::vector<uint8_t> ansMeasure;
            for (int i = 0; i < batch.numPoints; ++i) {
                ++points;
                if (i >= a.numPoints || a.count[(size_t)i] != 1) {
                    fail("one entry per point");
                    continue;
                }
                const size_t e = (size_t)a.first[(size_t)i];
                if (a.status[e] != OR_LIGHT_STATUS_OK)
                    continue; // outside the emitter's cone or behind it: no sample
                ++samples;
                if (a.measure[e] != OR_LIGHT_MEASURE_AREA || a.lightClass[e] != OR_LIGHT_AREA)
                    fail("measure AREA and class AREA");
                if (a.flags[e] != OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION)
                    fail("flags exactly GEOMETRY_IN_CONTRIBUTION");
                if (std::fabs(a.pdf[e] * 4.0f - 1.0f) > 1e-6f)
                    fail("pdf is 1 / totalArea");
                if (a.pdfSelect[e] != 1.0f)
                    fail("pdfSelect 1 for sampleLight");
                for (int k = 0; k < 3; ++k)
                    if (a.opacity[3 * e + (size_t)k] != 1.0f)
                        fail("opacity (1, 1, 1)");
                if (!(a.contribution[3 * e] > 0.0f))
                    fail("Cl above 0");
                {   // the geometry term is INSIDE Cl (FR-020), nothing is added and nothing divided: the shipped arealight, intensity 10: Cl = 10 N.normalize(L) / (L.L), L from the emitter point to the receiver
                    const V3 pl{a.point[e].P[0], a.point[e].P[1], a.point[e].P[2]};
                    const V3 L = V3{ref->P[3 * i], ref->P[3 * i + 1], ref->P[3 * i + 2]} - pl;
                    const double r2 = dot(L, L), cosl = dot(unitOf(a.point[e].N), normalize(L));
                    const double expectedCl = 10.0 * cosl / r2;
                    if (std::fabs((double)a.contribution[3 * e] - expectedCl) > 1e-4 * expectedCl)
                        fail("Cl is the shader's own value: intensity x emitter cosine / r^2 (no V / (n pdfA) applied)");
                }
                const OrLightPoint &p = a.point[e];
                if (std::fabs(p.P[0] - 3.0f) > 1e-5f || p.P[1] < -1.0001f || p.P[1] > 1.0001f || p.P[2] < 0.9999f || p.P[2] > 3.0001f)
                    fail("the light point is on the emitter");
                const V3 nl = unitOf(p.N);
                if (std::fabs(nl[0] + 1.0) > 1e-5)
                    fail("the emitter normal is -x");
                const V3 d = V3{p.P[0], p.P[1], p.P[2]} - V3{ref->P[3 * i], ref->P[3 * i + 1], ref->P[3 * i + 2]};
                const double len = length(d);
                for (int k = 0; k < 3; ++k)
                    if (std::fabs(a.wi[3 * e + (size_t)k] - d[(size_t)k] / len) > 1e-5)
                        fail("wi toward the light point");
                if (std::fabs(a.distance[e] - len) > 1e-5 * len)
                    fail("distance");
                handles.push_back(a.light[e]);
                pts.push_back(p);
                wis.push_back(a.wi[3 * e]);
                wis.push_back(a.wi[3 * e + 1]);
                wis.push_back(a.wi[3 * e + 2]);
                ansPdf.push_back(a.pdf[e]);
                ansMeasure.push_back(a.measure[e]);
            }
            // pdfDirect at each sample's own point and direction returns the sample's density and measure
            if (!handles.empty()) {
                // pdfDirect works on a batch of the state's points: the reference batch with the points of the samples in their own slots
                std::vector<OrLightHandle> h((size_t)ref->n);
                std::vector<OrLightPoint> pp((size_t)ref->n);
                std::vector<float> wi(3 * (size_t)ref->n, 0.0f), pdf((size_t)ref->n, -1.0f), pdfSel((size_t)ref->n, -1.0f);
                std::vector<uint8_t> meas((size_t)ref->n, 99);
                for (int i = 0; i < ref->n; ++i) {
                    const size_t e = (size_t)a.first[(size_t)i];
                    h[(size_t)i] = a.light[e];
                    pp[(size_t)i] = a.point[e];
                    for (int k = 0; k < 3; ++k)
                        wi[3 * (size_t)i + (size_t)k] = a.wi[3 * e + (size_t)k];
                }
                svc->pdfDirect(*ref, el, h.data(), pp.data(), wi.data(), pdf.data(), meas.data(), pdfSel.data());
                for (int i = 0; i < batch.numPoints; ++i) {
                    const size_t e = (size_t)a.first[(size_t)i];
                    if (a.status[e] != OR_LIGHT_STATUS_OK)
                        continue;
                    if (bitsOf(pdf[(size_t)i]) == bitsOf(a.pdf[e]) && meas[(size_t)i] == a.measure[e])
                        ++pdfAgree;
                    else
                        ++pdfDisagree;
                }
            }
        });
        const SessionResult r = runSession(options("lt-bound-quad.rib", format, &consumer));
        LT_CHECK_INT(r.errors, 0);
        std::printf("  measure (%s): %ld points in %ld batches, %ld samples, %ld field failures%s%s; pdfDirect agrees with the sample at %ld, differs at %ld\n", format.c_str(), points, batches, samples,
                    bad, firstBad.empty() ? "" : ", first: ", firstBad.c_str(), pdfAgree, pdfDisagree);
        LT_CHECK(batches > 0);
        LT_CHECK_INT(points, 64);
        LT_CHECK(samples >= 32);
        LT_CHECK_INT(bad, 0);
        LT_CHECK(pdfAgree >= 32);
        LT_CHECK_INT(pdfDisagree, 0);
    }

    void noEmitter(const std::string &format) {
        std::mutex lock;
        long calls = 0, listed = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            for (int k = 0; k < 40; ++k) {
                ++calls;
                const EligibleLights el = svc->eligibleLights(*ref);
                if (eligibleIndex(el, light) >= 0)
                    ++listed;
            }
        });
        const SessionResult r = runSession(options("lt-bound-noemitter.rib", format, &consumer));
        // the session's own error handler collects the warnings (the harness: SessionResult.warningTexts)
        int reports = 0, cannotEmit = 0;
        for (const std::string &w : r.warningTexts) {
            reports += w.find("has no emitting geometry") != std::string::npos ? 1 : 0;
            cannotEmit += w.find("cannot emit") != std::string::npos ? 1 : 0;
        }
        std::printf("  noemitter (%s): %ld eligibleLights calls, the light listed in %ld, spec 057's report appeared %d time(s) (and %d of the 'cannot emit' report) among %zu warnings\n", format.c_str(),
                    calls, listed, reports, cannotEmit, r.warningTexts.size());
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(calls >= 40);
        LT_CHECK_INT(listed, 0);    // not eligible
        LT_CHECK_INT(reports, 1);   // once per light, never once per call
    }

    void mixed(const std::string &format) {
        std::mutex lock;
        long points = 0, boundOk = 0, pointOk = 0, bad = 0;
        std::string firstBad;
        auto fail = [&](const std::string &w) {
            ++bad;
            if (firstBad.empty())
                firstBad = w;
        };
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *bl = findBoundLight(ctx, "arealight"), *pl = findLight(ctx, "pointlight");
            if (bl == nullptr || pl == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            const EligibleLights el = svc->eligibleLights(*ref);
            const int ib = eligibleIndex(el, bl), ip = eligibleIndex(el, pl);
            if (ib < 0 || ip < 0) {
                fail("both lights are eligible");
                return;
            }
            if (el.lights[(size_t)ib].lightClass != OR_LIGHT_AREA)
                fail("the bound light's listed class is AREA");
            if (el.lights[(size_t)ip].lightClass != OR_LIGHT_DELTA_POSITION)
                fail("the pointlight's listed class is DELTA_POSITION");
            std::vector<float> u(2 * (size_t)ref->n, 0.37f);
            const OrDirectAnswer a = svc->sampleLight(*ref, el, el.lights[(size_t)ib].handle, u.data());
            const OrDirectAnswer b = svc->sampleLight(*ref, el, el.lights[(size_t)ip].handle, u.data());
            for (int i = 0; i < batch.numPoints; ++i) {
                ++points;
                const size_t ea = (size_t)a.first[(size_t)i], eb = (size_t)b.first[(size_t)i];
                if (a.status[ea] == OR_LIGHT_STATUS_OK) {
                    ++boundOk;
                    if (a.lightClass[ea] != OR_LIGHT_AREA || a.measure[ea] != OR_LIGHT_MEASURE_AREA)
                        fail("the bound sample is AREA with measure AREA");
                }
                if (b.status[eb] == OR_LIGHT_STATUS_OK) {
                    ++pointOk;
                    if (b.lightClass[eb] != OR_LIGHT_DELTA_POSITION || b.measure[eb] != OR_LIGHT_MEASURE_DELTA)
                        fail("the point sample is DELTA_POSITION with measure DELTA");
                }
            }
        });
        const SessionResult r = runSession(options("lt-bound-mixed.rib", format, &consumer));
        std::printf("  mixed (%s): %ld points, %ld bound samples, %ld point samples, %ld failures%s%s\n", format.c_str(), points, boundOk, pointOk, bad, firstBad.empty() ? "" : ", first: ", firstBad.c_str());
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK_INT(points, 64);
        LT_CHECK(boundOk >= 32);
        LT_CHECK_INT(pointOk, 64);
        LT_CHECK_INT(bad, 0);
    }

    void selfSkip(const std::string &format) {
        std::mutex lock;
        long ownBatches = 0, otherBatches = 0, ownListed = 0, otherMissing = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            const bool own = ctx.currentShadingState->currentAttributes->areaLight == static_cast<const CShaderGroupRefTarget *>(light);
            const EligibleLights el = svc->eligibleLights(*ref);
            const bool listed = eligibleIndex(el, light) >= 0;
            if (own) {
                ++ownBatches;
                ownListed += listed ? 1 : 0;
            }
            else {
                ++otherBatches;
                otherMissing += listed ? 0 : 1;
            }
        });
        const SessionResult r = runSession(options("lt-bound-selfskip.rib", format, &consumer));
        std::printf("  selfskip (%s): %ld batches of the emitter's own points (the light listed in %ld), %ld of the receiver plane (the light missing from %ld)\n", format.c_str(), ownBatches, ownListed,
                    otherBatches, otherMissing);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(ownBatches > 0);
        LT_CHECK(otherBatches > 0);
        LT_CHECK_INT(ownListed, 0);
        LT_CHECK_INT(otherMissing, 0);
    }

    void off(const std::string &format) {
        std::mutex lock;
        long calls = 0, listed = 0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
            CShaderInstance *light = findBoundLight(ctx, "arealight");
            if (light == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            const std::optional<OrLightRefBatch> ref = ctx.lightService()->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            ++calls;
            listed += eligibleIndex(ctx.lightService()->eligibleLights(*ref), light) >= 0 ? 1 : 0;
        });
        const SessionResult r = runSession(options("lt-bound-off.rib", format, &consumer));
        std::printf("  off (%s): %ld calls, the light listed in %ld\n", format.c_str(), calls, listed);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(calls > 0);
        LT_CHECK_INT(listed, 0);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: test_bound_measure <measure|noemitter|mixed|selfskip|off> <rslo|slo>\n");
        return 2;
    }
    const std::string section = argv[1], format = argv[2];
    if (section == "measure")
        measure(format);
    else if (section == "noemitter")
        noEmitter(format);
    else if (section == "mixed")
        mixed(format);
    else if (section == "selfskip")
        selfSkip(format);
    else if (section == "off")
        off(format);
    else
        return 2;
    std::string name = "LightBound_";
    name += (section == "measure" ? "Measure" : section == "noemitter" ? "NoEmitter" : section == "mixed" ? "MixedScene" : section == "selfskip" ? "SelfSkip" : "Off");
    return LT_RESULT((name + "-" + format).c_str());
}
