/*
 * Spec 041, Phase 5 follow-up (coordinator review), LightService_Reference_{cells,hits} (labels light_service, shading): CLightService::referenceFromState builds the
 * reference batch the contract states (light-service.md "Reference batch"): n = the state's numVertices, P = the state's P (VARIABLE_P: the point as the camera sees it,
 * written before any light runs, not Ps, which only iterateLights writes), Ns = the state's N (VARIABLE_N), cosAngle = cos(angle) for every point, and time = the
 * shutter FRACTION of every point (0..1, GitHub #278: ss->shutterFraction, with the value 0 when the state has none), not varying[VARIABLE_TIME], which complete()
 * has range-corrected to the shutter interval.
 *
 * The scene (lt-reference-motion.rib) has `Shutter 2 6` and a plane that moves over the shutter (MotionBegin [2 6]), so varying[TIME] holds values in [2, 6] and the
 * shutter fractions of the points are between 0 and 1. A consumer hook (called inside shade(), under closuremode "closures", before any light has run) asks the
 * service of its own context for a batch with angle 0.7 and checks, for every batch the raytrace hider shades (one thread; `cells`: the strata of the cell shader,
 * `hits`: one batch per camera hit):
 *   - ref.n equals ss->numVertices and P and Ns equal the state's P and N, bit for bit (3 n floats each);
 *   - every time is in [0, 1] and finite, and at least one point of the run has a time strictly between 0 and 1 (so a test that read the interval would fail);
 *   - cosAngle is non-null and every entry equals cos(0.7f) bit for bit.
 * And: with no shading state (a standalone context, and a context outside shade()) the answer is nullopt.
 *
 * Red on the Phase 5 tree: P is Ps (unset or stale under closures) and time is the range-corrected varying time.
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::service;

namespace {

    struct Seen {
            long batches = 0, points = 0, withService = 0, nBad = 0, pBad = 0, nsBad = 0, timeOutOfRange = 0, timeInside = 0, cosBad = 0, cosNull = 0;
    };

    void check(const char *cameraHits) {
        Seen seen;
        std::mutex lock;
        const float angle = 0.7f;
        const float cosAngle = std::cos(angle);
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            std::lock_guard<std::mutex> l(lock);
            ++seen.batches;
            CLightService *svc = ctx.lightService();
            if (svc == nullptr)
                return;
            ++seen.withService;
            const CShadingState *ss = ctx.currentShadingState;
            const std::optional<OrLightRefBatch> ref = svc->referenceFromState(angle);
            if (!ref.has_value() || ss == nullptr) {
                ++seen.nBad;
                return;
            }
            seen.points += ref->n;
            if (ref->n != ss->numVertices)
                ++seen.nBad;
            const size_t bytes = 3 * (size_t)std::max(ref->n, 0) * sizeof(float);
            if (ref->P == nullptr || std::memcmp(ref->P, ss->varying[VARIABLE_P], bytes) != 0)
                ++seen.pBad;
            if (ref->Ns == nullptr || std::memcmp(ref->Ns, ss->varying[VARIABLE_N], bytes) != 0)
                ++seen.nsBad;
            if (ref->cosAngle == nullptr)
                ++seen.cosNull;
            for (int i = 0; i < ref->n; ++i) {
                const float t = ref->time != nullptr ? ref->time[i] : -1.0f;
                if (!(t >= 0.0f && t <= 1.0f))
                    ++seen.timeOutOfRange;
                else if (t > 0.0f && t < 1.0f)
                    ++seen.timeInside;
                if (ref->cosAngle != nullptr && bitsOf(ref->cosAngle[i]) != bitsOf(cosAngle))
                    ++seen.cosBad;
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = cameraHits;
        o.threads = 1;
        o.size = 32;
        o.pixelSamples = 4;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-reference-motion.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        std::printf("  %s: %ld batches, %ld points, %ld with a time strictly inside (0, 1)\n", cameraHits, seen.batches, seen.points, seen.timeInside);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(seen.batches > 0);
        LT_CHECK_INT(seen.withService, seen.batches);
        LT_CHECK_INT(seen.nBad, 0);
        LT_CHECK_INT(seen.pBad, 0);
        LT_CHECK_INT(seen.nsBad, 0);
        LT_CHECK_INT(seen.timeOutOfRange, 0);
        LT_CHECK(seen.timeInside > 0);
        LT_CHECK_INT(seen.cosNull, 0);
        LT_CHECK_INT(seen.cosBad, 0);
    }

    void noState() {
        SeamSet none;
        StandaloneService s(none);
        LT_CHECK(!s.service->referenceFromState(1.0f).has_value()); // a context with no shading state
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "cells" || c.section == "hits") {
        check(c.section.c_str());
        noState();
    }
    else {
        std::fprintf(stderr, "usage: test_service_reference cells|hits\n");
        return 2;
    }
    return LT_RESULT(("LightService_Reference_" + c.section).c_str());
}
