/*
 * Spec 041, Phase 8 (T088), LightAdapter_Equals_<shader>-{rslo,slo} (labels light_service, shading; 17 shipped light shaders x 2 formats = 34 entries): SC-004, US2-1. The
 * classic adapter's (L, Cl, Ol) per (point key, ordinal) equal, bit for bit, the entries an INDEPENDENT second render of the same scene leaves after a call of the public
 * iterateLights.
 *
 * The two sides are two separate in-process sessions of the same scene (tests/lights/scenes/lt-adapter-<shader>.rib: the light at the camera origin as a classic LightSource,
 * the receiver plane z = 1 under an orthographic camera, 8 x 8 pixels, one sample each, the raytrace hider with `camerahits "hits"` and one thread, so a shading batch is one
 * camera hit and every point has a point key of its own; a light that reads a shadow map has the map rendered and MakeShadow'd by the scene's own first frame, so the lookup is real):
 *
 *   adapter    the consumer hook (called inside shade() under closuremode "closures", before any light has run in the call) asks the service for the light's samples
 *              (referenceFromState, eligibleLights, sampleLight) and records them
 *   reference  the hook of a FRESH session calls the public iterateLights over the same batch with every tag zero (classic-adapter.md step 2) and reads ss->lights with the test's
 *              own reader of the documented layout (savedState[0] is the vector toward the light, [1] is Cl, savedOl, lightTags): the code illuminance runs, not the service
 *
 * Each side is the first light run of its shading call (research R13), so random() and the point-keyed rays of the ray-tracing lights draw the same streams. The recorder is
 * mutex guarded and keeps the first numRealVertices points of each batch. The harness asserts the number of compared records is greater than 0 and EQUAL to the scene's expected
 * count (points x entries per point x the 6 records of an entry), and that the points seen are the 64 of the frame: an empty map cannot pass. The numbers are printed.
 *
 * #115 bounds the claim: each format against ITS OWN reference (the `.slo` run is compared with a `.slo` reference), never one format against the other.
 *
 * Red on the Phase 6 tree: the classic kind answers UNSUPPORTED, so the adapter side records a status where the reference records a sample.
 */
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>

#include "adapterTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;

namespace {

    // entries one execution of the light leaves per point (the constructs that run: classic-adapter.md "Samples of a classic light"); 1 for every shipped light that has one
    // illuminate or solar block
    int entriesPerPoint(const std::string &) { return 1; }

    constexpr int kPointsInFrame = 64; // 8 x 8 pixels, one camera hit each, the plane covers the frame
    constexpr int kRecordsPerEntry = 6;

    struct Side {
            RecordMap map;
            long points = 0, batches = 0;
            long nonZeroCl = 0;
            long compared = 0, listed = 0, lightsInState = 0, conflicts = 0, duplicates = 0;
            float probeCl[3][3] = {}, probeOl[3][3] = {}; // the reference's Cl and Ol at points 0, 20 and 40 of the first batch (printed)
            float refL[3] = {}, refP[3] = {}, adLP[3] = {}, adWi[3] = {}; // point 0: the reference's L and P, the adapter's light point and wi (printed)
            bool haveFirst = false;
    };

    Side runSide(const std::string &shader, const std::string &format, bool useAdapter) {
        Side side;
        std::mutex lock;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &rec) {
            CShaderInstance *light = findLight(ctx, shader);
            if (light == nullptr || ctx.lightService() == nullptr)
                return; // frame 1 of a shadow-map scene
            std::lock_guard<std::mutex> l(lock);
            CLightService *svc = ctx.lightService();
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
            if (!ref.has_value())
                return;
            side.points += batch.numPoints;
            ++side.batches;
            if (useAdapter) {
                const OrDirectAnswer a = adapterAnswer(*svc, *ref, light);
                recordAdapter(rec, batch, *ref, a, light->instanceKey);
                if (!side.haveFirst && a.count[0] > 0) {
                    side.haveFirst = true;
                    for (int k = 0; k < 3; ++k) {
                        side.adLP[k] = a.point[(size_t)a.first[0]].P[k];
                        side.adWi[k] = a.wi[3 * (size_t)a.first[0] + (size_t)k];
                        side.refP[k] = ref->P[k];
                    }
                }
            }
            else {
                int total = 0;
                const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, light, 0, &total);
                side.listed += total;
                for (const CActiveLight *a = ctx.currentShadingState->currentAttributes->lightSources; a != nullptr; a = a->next)
                    ++side.lightsInState;
                recordReference(rec, batch, *ref, entries, light->instanceKey);
                if (!side.haveFirst && !entries.empty() && batch.numPoints > 40) {
                    side.haveFirst = true;
                    const int at[3] = {0, 20, 40};
                    for (int k = 0; k < 3; ++k) {
                        side.refL[k] = entries[0]->savedState[0][k];
                        side.refP[k] = ref->P[k];
                    }
                    for (int q = 0; q < 3; ++q)
                        for (int k = 0; k < 3; ++k) {
                            side.probeCl[q][k] = entries[0]->savedState[1][3 * at[q] + k];
                            side.probeOl[q][k] = entries[0]->savedOl[3 * at[q] + k];
                        }
                }
                for (const CShadedLight *e : entries)
                    for (int i = 0; i < batch.numPoints; ++i)
                        if (e->lightTags[i] == 0) {
                            const float *Cl = e->savedState[1] + 3 * i;
                            bool lit = false, finite = true;
                            for (int k = 0; k < 3; ++k) {
                                lit = lit || Cl[k] != 0.0f;
                                finite = finite && std::isfinite(Cl[k]);
                            }
                            if (lit && finite)
                                ++side.nonZeroCl; // a light that is NaN or black proves nothing: the count is of lit, finite samples
                        }
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.pixelSamples = 1;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-adapter-" + shader + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        side.map = consumer.recorder().snapshot();
        side.conflicts = consumer.recorder().conflicts();
        side.duplicates = consumer.recorder().duplicates();
        return side;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: test_adapter_equals <shader> <rslo|slo>\n");
        return 2;
    }
    const std::string shader = argv[1], format = argv[2];
    // The first session of a process is not like the later ones: for windowlight, whose defaults are in "world" space, the light vector of the first session differs by an ulp
    // from the one every later session makes (measured: L.z -0.99999994 against -1, 35 of 64 Cl differ with it), whichever of the two sides runs first. The cause is not the adapter
    // (iterateLights shows it too) and is reported to the maintainer; the comparison is made between two LATER sessions, after one the test discards.
    (void)runSide(shader, format, false);
    const Side adapter = runSide(shader, format, true);
    const Side reference = runSide(shader, format, false);

    // The one light that is black on both sides and is not the adapter's fault; none is known (an entry names the light, the format and the reason)
    struct BlackException {
            const char *shader, *format, *reason;
    };
    // arealight, rayarea and shadowarea are the shaders of a light bound by AreaLightSource: they read the emitter's own P and N (illuminate(P, N, PI/2), N = normalize(N)), which a
    // LightSource has not (N is 0), so as a classic light their Cl is NaN at every point in both formats (measured). The equality (NaN bits included) is still asserted; that
    // they light a receiver is the business of the bound-light tests (LightBound_*, Phase 9).
    static const char *const kAreaReason = "a bound-light shader run as a LightSource: no emitter P and N, Cl is NaN (tested bound by LightBound_*)";
    // uberlight under the JIT: its `nearedge` defaults to 0, so ShapeLightVolume's smoothstep (cuton - nearedge, cuton, z) has two equal edges. The interpreter answers 1 for z above the
    // edge (a step); rsl_smoothstep (libshader/shading/rslOps.cpp) answers 0 whenever the edges differ by less than 1e-20, so the volume factor is 0 at every point and the .slo light is
    // black (measured with a probe copy of the shader that returned the factor in Ol: .rslo 1 and .slo 0 at the same points; the .rslo form lights 56 of 64). A .slo defect, reported to
    // the maintainer; the adapter's equality with iterateLights is still asserted.
    static const char *const kUberReason = ".slo defect: rsl_smoothstep returns 0 for equal edges (uberlight's nearedge 0), the interpreter 1: the .slo light is black";
    static const std::vector<BlackException> kBlackExceptions = {{"arealight", "rslo", kAreaReason}, {"arealight", "slo", kAreaReason}, {"rayarea", "rslo", kAreaReason},
                                                                 {"rayarea", "slo", kAreaReason},   {"shadowarea", "rslo", kAreaReason}, {"shadowarea", "slo", kAreaReason},
                                                                 {"uberlight", "slo", kUberReason}};
    bool excepted = false;
    for (const BlackException &b : kBlackExceptions)
        if (shader == b.shader && format == b.format) {
            excepted = true;
            std::printf("  exception: %s\n", b.reason);
        }

    const size_t expected = (size_t)kPointsInFrame * (size_t)entriesPerPoint(shader) * (size_t)kRecordsPerEntry;
    LT_CHECK_INT(reference.points, kPointsInFrame); // the frame's points, seen by the hook of the reference session
    LT_CHECK_INT(adapter.points, kPointsInFrame);
    LT_CHECK_INT(reference.map.size(), expected); // an empty or short reference cannot pass
    std::printf("  %s (%s): %ld points in %ld batches, %zu reference records, %zu adapter records, %ld (point, entry) pairs with a finite non-zero Cl (the state's list held %ld entries, %ld lights active)\n", shader.c_str(), format.c_str(),
                reference.points, reference.batches, reference.map.size(), adapter.map.size(), reference.nonZeroCl, reference.listed, reference.lightsInState);
    for (int q = 0; q < 3; ++q)
        std::printf("  reference Cl, Ol at point %d: (%g, %g, %g) (%g, %g, %g)\n", 20 * q, reference.probeCl[q][0], reference.probeCl[q][1], reference.probeCl[q][2], reference.probeOl[q][0],
                    reference.probeOl[q][1], reference.probeOl[q][2]);
    std::printf("  point 0: P (%.9g, %.9g, %.9g); reference L (%.9g, %.9g, %.9g); adapter light point (%.9g, %.9g, %.9g) wi (%.9g, %.9g, %.9g)\n", reference.refP[0], reference.refP[1],
                reference.refP[2], reference.refL[0], reference.refL[1], reference.refL[2], adapter.adLP[0], adapter.adLP[1], adapter.adLP[2], adapter.adWi[0], adapter.adWi[1], adapter.adWi[2]);
    std::printf("  recorder conflicts %ld and %ld, duplicates %ld and %ld (adapter, reference)\n", adapter.conflicts, reference.conflicts, adapter.duplicates, reference.duplicates);
    // a light that is black on both sides proves nothing: some point of the reference must have a Cl, unless the light is on the exception list
    if (!excepted)
        LT_CHECK(reference.nonZeroCl > 0);
    LT_CHECK_INT(adapter.conflicts, 0);
    LT_CHECK_INT(reference.conflicts, 0);
    {
        // which of the four records of an entry differ (0 the light point, 1 Cl, 2 Ol, 3 the flag), to tell a wrong light point from a wrong colour
        long byK[6] = {0, 0, 0, 0, 0, 0};
        for (const auto &kv : adapter.map) {
            auto it = reference.map.find(kv.first);
            if (it != reference.map.end() && it->second != kv.second && kv.first.k >= 0 && kv.first.k < 6)
                ++byK[kv.first.k];
        }
        int shown = 0;
        for (const auto &kv : adapter.map) {
            auto it = reference.map.find(kv.first);
            if (it == reference.map.end() || it->second == kv.second || shown >= 3)
                continue;
            ++shown;
            std::printf("  first differences: k %d adapter (", kv.first.k);
            for (uint32_t b : kv.second) {
                float f;
                std::memcpy(&f, &b, 4);
                std::printf(" %.9g", (double)f);
            }
            std::printf(" ) reference (");
            for (uint32_t b : it->second) {
                float f;
                std::memcpy(&f, &b, 4);
                std::printf(" %.9g", (double)f);
            }
            std::printf(" )\n");
        }
        std::printf("  differing records by kind (light point, Cl, Ol, flag, distance and wi, receiver P): %ld %ld %ld %ld %ld %ld\n", byK[0], byK[1], byK[2], byK[3], byK[4], byK[5]);
    }
    checkRecordsEqual(__FILE__, __LINE__, ("adapter against iterateLights, " + shader + " " + format).c_str(), adapter.map, reference.map, expected);
    return LT_RESULT(("LightAdapter_Equals_" + shader + "-" + format).c_str());
}
