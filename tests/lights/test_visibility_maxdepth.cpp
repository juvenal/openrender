/*
 * Spec 041, Phase 11 (T125a), LightVisibility_MaxDepth-<hider> (labels light_service, shading): contracts/visibility.md "The depth rule", with a REAL hider. `CHider::occluded` itself reports "unblocked"
 * when the context is at the maximum ray depth (it refuses the probe, GitHub #288), so an EXACT answer taken from it would be silently wrong: transmittance 1 behind an opaque occluder. The
 * service reads the limit itself (Option "trace" "maxdepth", answered by the renderer's services) and compares it with the context's ray depth before probing.
 *
 * The scene is the occluder scene of LightVisibility_Exact (a flagged wall between the receiver and the seam rect light the test adds), rendered with `Option "trace" "int maxdepth" [N]`; the consumer's
 * context is at ray depth 0 (a camera hit):
 *   N = 0 (lt-vis-maxdepth0.rib; depth 0 >= 0, the context is AT the limit): every sample entry is APPROXIMATE with transmittance 1; `valid` is FALSE for an EXACT request and true for an APPROXIMATE
 *         one; never EXACT, and NO probe reaches the tracer (a counting tracer in front of the hider's sees 0) - the answer is not read from a refused probe;
 *   N = 1 (lt-vis-maxdepth1.rib; one level below the limit): the same scene answers EXACT, valid, transmittance 0, one probe per sample entry (the wall blocks, the hider does not refuse).
 * It also checks that the context really is at depth 0 and that the option reached the renderer (the hider itself refuses a probe at N = 0: the control that the scene is the one the contract describes).
 *
 * Red on the Phase 10 tree: visibility() is a stub that answers every entry approximately, so N = 1 fails (never EXACT) and N = 0 passes only by accident of the stub.
 */
#include <cstdio>
#include <string>
#include <vector>

#include "visibilityTestSupport.h"

using namespace lighttest;
using namespace lighttest::visibility;

namespace {

    void run(const std::string &hider, int maxDepth) {
        withReceiver("lt-vis-maxdepth" + std::to_string(maxDepth), hider, "rslo", [&](CShadingContext &ctx, const OrLightRefBatch &ref, CLightService &svc) {
            LT_CHECK_INT(ctx.rayDepth(), 0);
            SeamSet seams;
            LT_CHECK(seamRect(seams, 93));
            SeamFrame sf(ctx, seams);
            const EligibleLights el = svc.eligibleLights(ref);
            int idx = -1;
            for (size_t k = 0; k < el.lights.size(); ++k)
                if (el.lights[k].seam)
                    idx = (int)k;
            LT_CHECK(idx >= 0);
            if (idx < 0)
                return;
            const OrLightHandle h = el.lights[(size_t)idx].handle;
            const Answers approx = sampleAndSee(svc, ref, el, h, OR_VISIBILITY_APPROXIMATE);
            ITracer *hiderTracer = ctx.tracer();
            CountingTracer counting(hiderTracer);
            ctx.setTracer(&counting);
            const Answers exact = sampleAndSee(svc, ref, el, h, OR_VISIBILITY_EXACT);
            ctx.setTracer(hiderTracer);
            long samples = 0, neverExactWith1 = 0, notApprox = 0, exactValid = 0, approxInvalid = 0, notBlocked = 0, notExact = 0;
            for (size_t r = 0; r < exact.answers.size(); ++r)
                for (int e : sampleEntries(exact.answers[r])) {
                    ++samples;
                    const OrVisibilityResult &x = exact.results[r][(size_t)e], &y = approx.results[r][(size_t)e];
                    if (maxDepth == 0) {
                        notApprox += x.quality != OR_VISIBILITY_APPROXIMATE;
                        exactValid += x.valid != 0;
                        approxInvalid += y.valid != 1;
                        for (int c = 0; c < 3; ++c)
                            notBlocked += bitsOf(x.transmittance[c]) != bitsOf(1.0f); // no probe: transmittance 1, the answer says it is approximate
                    }
                    else {
                        notExact += x.quality != OR_VISIBILITY_EXACT || x.valid != 1;
                        for (int c = 0; c < 3; ++c)
                            notBlocked += bitsOf(x.transmittance[c]) != bitsOf(0.0f);
                    }
                    neverExactWith1 += x.quality == OR_VISIBILITY_EXACT && x.transmittance[0] == 1.0f; // "EXACT with transmittance 1" behind an opaque flagged wall is the silent lie
                }
            std::printf("  maxdepth %d %s: %ld sample entries, %d probes at the tracer, %ld EXACT-with-1, %ld wrong qualities, %ld wrong transmittances, %ld wrong validities\n", maxDepth, hider.c_str(), samples,
                        counting.probes, neverExactWith1, notApprox + notExact, notBlocked, exactValid + approxInvalid);
            LT_CHECK(samples >= 2 * ref.n);
            LT_CHECK_INT(neverExactWith1, 0);
            LT_CHECK_INT(notApprox, 0);
            LT_CHECK_INT(exactValid, 0);
            LT_CHECK_INT(approxInvalid, 0);
            LT_CHECK_INT(notExact, 0);
            LT_CHECK_INT(notBlocked, 0);
            LT_CHECK_INT(counting.probes, maxDepth == 0 ? 0 : (int)samples);
        });
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: test_visibility_maxdepth <reyes|zbuffer|raytrace> <0|1>\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const int depth = std::atoi(argv[2]);
    run(argv[1], depth);
    return LT_RESULT((std::string("LightVisibility_MaxDepth") + argv[2] + "-" + argv[1]).c_str());
}
