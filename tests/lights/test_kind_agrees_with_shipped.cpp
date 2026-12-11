/*
 * Spec 041, Phase 8 (T092), LightKind_{Point,Spot,Distant}_AgreesWithShipped (labels light_service, shading): SC-002 cross-check, research R3. The seam C++ kinds (point, spot, distant:
 * Phase 4) against the classic adapter running the shipped pointlight, spotlight and distantlight with the SAME parameters at the SAME points. The scenes (lt-kind-point.rib,
 * lt-kind-spot.rib, lt-kind-distant.rib) bind the shipped light with explicit parameters (intensity 2.5, colour (0.9, 0.5, 0.2), a position or axis off the origin, for the spot a cone
 * that covers part of the plane); the hook builds the seam kind with the same numbers and compares, for each of the 64 camera hits:
 *   - the status (OK or NO_SAMPLE) is the same: a point is outside the shipped spot's cone exactly when it is outside the kind's;
 *   - contribution, wi and distance agree within the measured float difference (the largest relative difference over every compared component is printed; the test asserts it is
 *     below 1e-4, a bound far above a float rounding of a few operations and far below any formula difference);
 * and the number of compared points is asserted nonzero and equal to the frame's 64 (and, for the spot, both an inside and an outside point exist).
 *
 * Red on the Phase 6 tree: the classic side answers UNSUPPORTED.
 */
#include <cmath>
#include <cstdio>
#include <mutex>

#include "adapterTestSupport.h"
#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;
using namespace lighttest::kind;

namespace {

    struct Case {
            const char *kindName, *shader;
            std::function<void(Params &)> params;
    };

    double relDiff(double a, double b) { return std::fabs(a - b) / (1e-12 + std::max(std::fabs(a), std::fabs(b))); }

    void run(const std::string &which) {
        const float kColor[3] = {0.9f, 0.5f, 0.2f};
        const float kIntensity = 2.5f;
        Case c;
        if (which == "Point") {
            c = {"point", "pointlight", [&](Params &p) { p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 0.25f, -0.125f, -1.0f); }};
        }
        else if (which == "Spot") {
            c = {"spot", "spotlight", [&](Params &p) {
                     p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 0.25f, -0.125f, -1.0f).point("to", 0.5f, 0.25f, 1.0f);
                     p.f("coneangle", 0.5f).f("conedeltaangle", 0.1f).f("beamdistribution", 2.0f);
                 }};
        }
        else {
            c = {"distant", "distantlight", [&](Params &p) { p.f("intensity", kIntensity).color("lightcolor", kColor[0], kColor[1], kColor[2]).point("from", 1, 2, -3).point("to", 1.5f, 2.5f, -2); }};
        }
        std::mutex lock;
        long points = 0, statusMismatch = 0, inside = 0, outside = 0, kindSamples = 0, kindCulled = 0;
        double worst = 0.0;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            CShaderInstance *light = findLight(ctx, c.shader);
            if (light == nullptr || ctx.lightService() == nullptr)
                return;
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            const OrDirectAnswer a = adapterAnswer(*svc, *ref, light);
            Params p;
            c.params(p);
            Kind kind(c.kindName, p);
            if (!kind.ok()) {
                lighttest::fail(__FILE__, __LINE__, std::string("the seam kind ") + c.kindName + " could not be made");
                return;
            }
            const std::vector<float> P(ref->P, ref->P + 3 * (size_t)ref->n), Ns(ref->Ns, ref->Ns + 3 * (size_t)ref->n), u(2 * (size_t)ref->n, 0.5f);
            const DirectOut k = sampleDirect(kind, P, Ns, u);
            for (int i = 0; i < batch.numPoints; ++i) {
                ++points;
                if (a.count[(size_t)i] != 1 || k.entry(i) < 0) {
                    ++statusMismatch;
                    continue;
                }
                const size_t ea = (size_t)a.first[(size_t)i], ek = (size_t)k.entry(i);
                if (k.status[ek] == OR_LIGHT_STATUS_OK)
                    ++kindSamples;
                else
                    ++kindCulled;
                if (a.status[ea] != k.status[ek]) {
                    ++statusMismatch;
                    continue;
                }
                if (a.status[ea] != OR_LIGHT_STATUS_OK) {
                    ++outside;
                    continue;
                }
                ++inside;
                for (int ch = 0; ch < 3; ++ch) {
                    worst = std::max(worst, relDiff(a.contribution[3 * ea + (size_t)ch], k.contribution[3 * ek + (size_t)ch]));
                    worst = std::max(worst, std::fabs((double)a.wi[3 * ea + (size_t)ch] - (double)k.wi[3 * ek + (size_t)ch]));
                }
                if (std::isinf(k.distance[ek]))
                    worst = std::max(worst, std::isinf(a.distance[ea]) && a.distance[ea] > 0 ? 0.0 : 1.0);
                else
                    worst = std::max(worst, relDiff(a.distance[ea], k.distance[ek]));
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile(std::string("tests/lights/scenes/lt-kind-") + c.kindName + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        std::printf("  %s: %ld points compared (%ld samples, %ld outside the light; the seam kind alone: %ld samples, %ld outside), %ld status mismatches, largest difference %.3g\n",
                    which.c_str(), points, inside, outside, kindSamples, kindCulled, statusMismatch, worst);
        LT_CHECK_INT(points, 64);
        LT_CHECK(kindSamples > 0); // the scene has points the light reaches, whatever the adapter answers
        if (which == "Spot")
            LT_CHECK(kindCulled > 0);
        LT_CHECK(inside > 0);
        if (which == "Spot")
            LT_CHECK(outside > 0);
        LT_CHECK_INT(statusMismatch, 0);
        LT_CHECK(worst < 1e-4);
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine cl = parseCommandLine(argc, argv);
    if (cl.section != "Point" && cl.section != "Spot" && cl.section != "Distant") {
        std::fprintf(stderr, "usage: test_kind_agrees_with_shipped Point|Spot|Distant\n");
        return 2;
    }
    run(cl.section);
    return LT_RESULT(("LightKind_" + cl.section + "_AgreesWithShipped").c_str());
}
