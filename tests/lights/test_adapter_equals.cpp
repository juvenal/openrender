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
 * count (points x entries per point x the 4 records of an entry), and that the points seen are the 64 of the frame: an empty map cannot pass. The numbers are printed.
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
    constexpr int kRecordsPerEntry = 4;

    struct Side {
            RecordMap map;
            long points = 0, batches = 0;
            long nonZeroCl = 0;
            long compared = 0, listed = 0, lightsInState = 0;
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
            }
            else {
                int total = 0;
                const std::vector<const CShadedLight *> entries = runReference(ctx, *ref, light, 0, &total);
                side.listed += total;
                for (const CActiveLight *a = ctx.currentShadingState->currentAttributes->lightSources; a != nullptr; a = a->next)
                    ++side.lightsInState;
                recordReference(rec, batch, *ref, entries, light->instanceKey);
                for (const CShadedLight *e : entries)
                    for (int i = 0; i < batch.numPoints; ++i)
                        if (e->lightTags[i] == 0 && (e->savedState[1][3 * i] != 0.0f || e->savedState[1][3 * i + 1] != 0.0f || e->savedState[1][3 * i + 2] != 0.0f))
                            ++side.nonZeroCl;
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
        return side;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: test_adapter_equals <shader> <rslo|slo>\n");
        return 2;
    }
    const std::string shader = argv[1], format = argv[2];
    const Side adapter = runSide(shader, format, true);
    const Side reference = runSide(shader, format, false);

    const size_t expected = (size_t)kPointsInFrame * (size_t)entriesPerPoint(shader) * (size_t)kRecordsPerEntry;
    LT_CHECK_INT(reference.points, kPointsInFrame); // the frame's points, seen by the hook of the reference session
    LT_CHECK_INT(adapter.points, kPointsInFrame);
    LT_CHECK_INT(reference.map.size(), expected); // an empty or short reference cannot pass
    std::printf("  %s (%s): %ld points in %ld batches, %zu reference records, %zu adapter records, %ld (point, entry) pairs with a non-zero Cl (the state's list held %ld entries, %ld lights active)\n", shader.c_str(), format.c_str(),
                reference.points, reference.batches, reference.map.size(), adapter.map.size(), reference.nonZeroCl, reference.listed, reference.lightsInState);
    checkRecordsEqual(__FILE__, __LINE__, ("adapter against iterateLights, " + shader + " " + format).c_str(), adapter.map, reference.map, expected);
    return LT_RESULT(("LightAdapter_Equals_" + shader + "-" + format).c_str());
}
