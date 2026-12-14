/*
 * Spec 041, Phase 11 (T125), LightVisibility_{Exact_occluder, Exact_clear, SelfShadowing, SelfShadowingClear, EmitterNeverBlocksItself}-<hider>[-<format>] (labels light_service, shading): the
 * visibility of the service's samples against a real hider's scene (contracts/visibility.md). One program, one section per process, the hider (reyes, zbuffer, raytrace) and, for the classic lights, the
 * shader format as arguments. The receiver is the plane z = 4 (x, y in [-1, 1]); the lights are at x = 3 and a wall at x = 1.5 stands between (flagged `Attribute "visibility" "int transmission" [1]`,
 * or not in the clear control). Every check runs over every point and several rounds of draws, and over the samples only (status OK, at least a quarter of the points in the scene).
 *
 *   Exact_occluder     a seam C++ rect light (kind `rect`, P0 (3, -1, 1)); the flagged wall blocks every sample: quality EXACT, valid for EXACT and APPROXIMATE, transmittance 0;
 *   Exact_clear        the same with the wall not flagged: transmittance 1, EXACT;
 *   SelfShadowing      lt-vis-self.rib, three classic lights behind the flagged wall: shadowspot (visibility evidence): no probe at the tracer (a counting tracer in front of the hider's sees 0),
 *                      quality APPROXIMATE, transmittance 1, valid FALSE against EXACT and true against APPROXIMATE; pointlight: one probe per sample entry, EXACT, transmittance 0; distantlight (the ray
 *                      ends at the world bound's exit along wi, beyond the wall): EXACT, transmittance 0;
 *   SelfShadowingClear the same lights with the wall not flagged: pointlight and distantlight EXACT with transmittance 1, shadowspot still APPROXIMATE and unprobed;
 *   EmitterNeverBlocksItself  the quad probe whose emitter is flagged transmission visible (lt-vis-emitter.rib): a sample of the `boundarea` light and of a `mesh` seam light with its identity is EXACT
 *                      with transmittance 1 (the light's own emitter is excluded by identity); the control: a probe from the receiver through the emitter and out of its far side IS blocked by the
 *                      flagged emitter when nothing is excluded and is not when the light's identity is the one excluded (the same ray, the tracer's own answer).
 *
 * Red on the Phase 10 tree: visibility() is a stub that answers every entry approximately.
 */
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "lightRegistry.h"
#include "visibilityTestSupport.h"

using namespace lighttest;
using namespace lighttest::visibility;

namespace {

    // every sample entry of every answer: EXACT, valid, transmittance `expected`; at least `minSamples` of them
    void expectExact(const std::string &what, const Answers &exact, const Answers &approx, float expected, int minSamples) {
        long samples = 0, wrongQuality = 0, invalid = 0, wrongT = 0, approxInvalid = 0;
        for (size_t r = 0; r < exact.answers.size(); ++r) {
            for (int e : sampleEntries(exact.answers[r])) {
                ++samples;
                const OrVisibilityResult &x = exact.results[r][(size_t)e];
                wrongQuality += x.quality != OR_VISIBILITY_EXACT;
                invalid += x.valid != 1;
                for (int c = 0; c < 3; ++c)
                    wrongT += bitsOf(x.transmittance[c]) != bitsOf(expected);
                approxInvalid += approx.results[r][(size_t)e].valid != 1;
            }
        }
        std::printf("  %s: %ld samples: %ld not EXACT, %ld not valid for EXACT, %ld with transmittance != %.0f, %ld not valid for APPROXIMATE\n", what.c_str(), samples, wrongQuality, invalid, wrongT, expected, approxInvalid);
        LT_CHECK(samples >= minSamples);
        LT_CHECK_INT(wrongQuality, 0);
        LT_CHECK_INT(invalid, 0);
        LT_CHECK_INT(wrongT, 0);
        LT_CHECK_INT(approxInvalid, 0);
    }

    void exactSection(const std::string &hider, bool occluder) {
        withReceiver(occluder ? "lt-vis-occluder" : "lt-vis-clear", hider, "rslo", [&](CShadingContext &ctx, const OrLightRefBatch &ref, CLightService &svc) {
            SeamSet seams;
            LT_CHECK(seamRect(seams, 91));
            SeamFrame sf(ctx, seams);
            const EligibleLights el = svc.eligibleLights(ref);
            int idx = -1;
            for (size_t k = 0; k < el.lights.size(); ++k)
                if (el.lights[k].seam)
                    idx = (int)k;
            LT_CHECK(idx >= 0);
            if (idx < 0)
                return;
            const Answers exact = sampleAndSee(svc, ref, el, el.lights[(size_t)idx].handle, OR_VISIBILITY_EXACT);
            const Answers approx = sampleAndSee(svc, ref, el, el.lights[(size_t)idx].handle, OR_VISIBILITY_APPROXIMATE);
            expectExact(std::string(occluder ? "occluder " : "clear ") + hider, exact, approx, occluder ? 0.0f : 1.0f, 8 * ref.n / 4);
        });
    }

    // per classic light (in RIB order: shadowspot, pointlight, distantlight): the probes the service makes at the tracer, and the results
    void selfSection(const std::string &hider, const std::string &format, bool occluder) {
        withReceiver(occluder ? "lt-vis-self" : "lt-vis-self-clear", hider, format, [&](CShadingContext &ctx, const OrLightRefBatch &ref, CLightService &svc) {
            const EligibleLights el = svc.eligibleLights(ref);
            // the scene's three lights in RIB order; the harness adds an ambient light of its own, which is listed (class AMBIENT) and is not one of them
            std::vector<size_t> lights;
            for (size_t k = 0; k < el.lights.size(); ++k)
                if (el.lights[k].lightClass != OR_LIGHT_AMBIENT)
                    lights.push_back(k);
            LT_CHECK_INT(lights.size(), 3);
            if (lights.size() != 3)
                return;
            const char *names[3] = {"shadowspot", "pointlight", "distantlight"};
            for (int k = 0; k < 3; ++k) {
                const OrLightHandle h = el.lights[lights[(size_t)k]].handle;
                // the answers first (no probe is the sampleLight's business), then the visibility of the EXACT request seen at a counting tracer in front of the hider's
                const Answers approx = sampleAndSee(svc, ref, el, h, OR_VISIBILITY_APPROXIMATE);
                ITracer *hiderTracer = ctx.tracer();
                CountingTracer counting(hiderTracer);
                ctx.setTracer(&counting);
                const Answers exact = sampleAndSee(svc, ref, el, h, OR_VISIBILITY_EXACT);
                ctx.setTracer(hiderTracer);
                long samples = 0;
                for (const OrDirectAnswer &a : exact.answers)
                    samples += (long)sampleEntries(a).size();
                const std::string what = std::string(names[k]) + " " + hider + " " + format + (occluder ? " behind the wall" : " clear");
                std::printf("  %s: %ld sample entries, %d probes at the tracer\n", what.c_str(), samples, counting.probes);
                if (k == 0) {
                    // visibility evidence: the shadow is inside Cl, the service does not probe, and says so
                    LT_CHECK(samples >= 2 * ref.n);
                    LT_CHECK_INT(counting.probes, 0);
                    long wrong = 0;
                    for (size_t r = 0; r < exact.answers.size(); ++r)
                        for (int e : sampleEntries(exact.answers[r])) {
                            const OrVisibilityResult &x = exact.results[r][(size_t)e], &y = approx.results[r][(size_t)e];
                            wrong += x.quality != OR_VISIBILITY_APPROXIMATE || x.valid != 0 || y.quality != OR_VISIBILITY_APPROXIMATE || y.valid != 1;
                            for (int c = 0; c < 3; ++c)
                                wrong += bitsOf(x.transmittance[c]) != bitsOf(1.0f);
                        }
                    LT_CHECK_INT(wrong, 0);
                }
                else {
                    LT_CHECK_INT(counting.probes, (int)samples); // one probe per sample entry
                    expectExact(what, exact, approx, occluder ? 0.0f : 1.0f, 2 * ref.n);
                }
            }
        });
    }

    // the quad probe with a flagged emitter: a boundarea sample and a mesh seam light's are not blocked by their own emitter
    void emitterSection(const std::string &hider) {
        withReceiver("lt-vis-emitter", hider, "rslo", [&](CShadingContext &ctx, const OrLightRefBatch &ref, CLightService &svc) {
            CShaderInstance *bound = findBoundLight(ctx, "arealight");
            LT_CHECK(bound != nullptr);
            if (bound == nullptr)
                return;
            SeamSet seams;
            LT_CHECK(addMesh(seams, static_cast<const CShaderGroupRefTarget *>(bound), 2.0f, 92));
            SeamFrame sf(ctx, seams);
            const EligibleLights el = svc.eligibleLights(ref);
            int idxBound = -1, idxMesh = -1;
            for (size_t k = 0; k < el.lights.size(); ++k) {
                if (el.lights[k].seam)
                    idxMesh = (int)k;
                else if (el.lights[k].handle.kind == openrender::shading::boundAreaLightTable())
                    idxBound = (int)k;
            }
            LT_CHECK(idxBound >= 0);
            LT_CHECK(idxMesh >= 0);
            if (idxBound < 0 || idxMesh < 0)
                return;
            const OrLightHandle hb = el.lights[(size_t)idxBound].handle, hm = el.lights[(size_t)idxMesh].handle;
            expectExact("boundarea sample, flagged emitter " + hider, sampleAndSee(svc, ref, el, hb, OR_VISIBILITY_EXACT), sampleAndSee(svc, ref, el, hb, OR_VISIBILITY_APPROXIMATE), 1.0f, ref.n);
            expectExact("mesh seam sample, flagged emitter " + hider, sampleAndSee(svc, ref, el, hm, OR_VISIBILITY_EXACT), sampleAndSee(svc, ref, el, hm, OR_VISIBILITY_APPROXIMATE), 1.0f, ref.n);

            // the control: the same emitter does block, from the receiver through the emitter point and out of its far side, when nothing is excluded, and does not when its identity is
            const Answers one = sampleAndSee(svc, ref, el, hb, OR_VISIBILITY_EXACT, 2);
            long rays = 0, blockedPlain = 0, blockedExcluded = 0;
            for (const OrDirectAnswer &a : one.answers) {
                for (int p = 0; p < a.numPoints; ++p) {
                    for (int e = a.first[(size_t)p]; e < a.first[(size_t)p] + a.count[(size_t)p]; ++e) {
                        if (a.status[(size_t)e] != OR_LIGHT_STATUS_OK)
                            continue;
                        double d[3], len = 0;
                        for (int k = 0; k < 3; ++k) {
                            d[k] = (double)a.point[(size_t)e].P[k] - (double)ref.P[3 * p + k];
                            len += d[k] * d[k];
                        }
                        len = std::sqrt(len);
                        for (int variant = 0; variant < 2; ++variant) {
                            CRay ray;
                            for (int k = 0; k < 3; ++k) {
                                ray.from[k] = ref.P[3 * p + k];
                                ray.dir[k] = (float)(d[k] / len);
                            }
                            ray.time = 0.0f;
                            ray.flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE;
                            ray.t = (float)(len + 1.0); // one unit past the emitter point
                            ray.tmin = 1e-3f;
                            ray.da = ray.db = 0.0f;
                            ray.depth = 1;
                            ray.cameraImportance = false;
                            ray.object = nullptr;
                            ray.child = nullptr;
                            const bool blocked = ctx.tracer()->occluded(ctx, &ray, variant == 0 ? nullptr : static_cast<const CShaderGroupRefTarget *>(bound));
                            (variant == 0 ? blockedPlain : blockedExcluded) += blocked ? 1 : 0;
                        }
                        ++rays;
                    }
                }
            }
            std::printf("  control (%s): %ld rays through the flagged emitter: %ld blocked with nothing excluded, %ld blocked with the light's identity excluded\n", hider.c_str(), rays, blockedPlain, blockedExcluded);
            LT_CHECK(rays >= ref.n);
            LT_CHECK_INT(blockedPlain, rays);
            LT_CHECK_INT(blockedExcluded, 0);
        });
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: test_visibility_render <occluder|clear|self|selfclear|emitter> <reyes|zbuffer|raytrace> [rslo|slo]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string section = argv[1], hider = argv[2], format = argc > 3 ? argv[3] : "rslo";
    if (section == "occluder")
        exactSection(hider, true);
    else if (section == "clear")
        exactSection(hider, false);
    else if (section == "self")
        selfSection(hider, format, true);
    else if (section == "selfclear")
        selfSection(hider, format, false);
    else if (section == "emitter")
        emitterSection(hider);
    else
        return 2;
    return LT_RESULT(("LightVisibility_" + section + "-" + hider + (argc > 3 ? "-" + format : "")).c_str());
}
