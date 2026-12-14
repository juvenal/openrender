/*
 * Spec 041, Phase 10 (T115), LightBound_EmissionOutsideShading-{rslo,slo} (labels light_service, shading): FR-002, FR-019, US4-4, decision 9. A bound classic light's emission is the same
 * answer inside a shading call (a consumer hook, with a current shading state) and outside any (a test double hider's rendering loop, which shades nothing), and a run of it, whatever
 * its outcome, leaves the context as it found it.
 *
 * Three bound lights, each in spec 057's quad probe: the shipped arealight (lt-bound-quad.rib), lt_random_bound (lt-bound-random.rib: a Cl that calls random(), so the keys the caller gives
 * are what the draws come from) and lt_cull_all (lt-bound-cull.rib: its only construct culls every point, a run that leaves no entry). For each, the program asks the service twice, in
 * the harness's consumer (the first shading call of a reyes frame) and in the double hider (`lt_emission_double`, registered here with OR_REGISTER_HIDER, which calls the service from its
 * rendering loop with no shading call):
 *   SAME       sampleEmission over n = 2 maxGridSize() + 5 samples (n above maxGridSize() is answered), then pdfEmission and evalEmission at the samples' own points: every sample is OK, and the
 *              two contexts' answers are equal bit for bit in every field the caller reads (the subpath keys, the four draws and the shutter fractions are the same numbers); asking twice in
 *              one context gives the same answer again; for lt_random_bound the Le of a sample varies with its key (the factor 0.5 + 0.5 random() takes at least a hundred values in [0.5, 1])
 *              and is what the keys give outside as inside (so the run takes its keys from the caller's, never from the current state: validation.md's mutation (b));
 *   SINGLE     sample i of that query equals, bit for bit, the answer of a query of that one sample (its key, draws and time) for i at 0, maxGridSize() - 1, maxGridSize(), maxGridSize() + 1,
 *              the middle, 2 maxGridSize() - 1, 2 maxGridSize() and n - 1: it catches a key or a draw taken by position in a chunk (validation.md's mutation (c));
 *   GUARD      (outside, the call is made twice: with the hider's own context as it is, and with its current state pointer set to null) after each call, and after a call that exits early (the context has no area-light sampler: every sample UNAVAILABLE) or fails (lt_cull_all: every sample NO_SAMPLE, the run
 *              pushed no entry), the context is as before: the current shading state pointer and its fields (the counts, the tag buffer and Ps, the lights and the locals), inShadow, the
 *              draw cursor and its dimension, the length of the free state list, and the top of the thread arena (FR-019; validation.md's mutation (a) drops the restore on an early exit).
 *              Inside a shading call the draw cursor and its dimension are first made non-default (bindDraws, commitTextureDraws) so that a restore that forgets them shows; outside, the
 *              current state is null before and after (the emission run works with none at all).
 *
 * Red on the Phase 9 tree: sampleEmission answers UNSUPPORTED for a bound light, so every sample fails (and the guard checks have nothing to guard yet).
 */
#include <cmath>
#include <cstdio>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "emissionTestSupport.h"
#include "hider.h"
#include "hiderAbi.hpp"
#include "hiderPeers.h"
#include "renderer.h"
#include "transport/capability.h"

using namespace lighttest;
using namespace lighttest::emission;

namespace {

    // ---- the double hider: a hider that shades nothing and, on thread 0, calls a function with its context before it takes the core's jobs ----

    std::function<void(CShadingContext &)> &outsideCall() {
        static std::function<void(CShadingContext &)> f;
        return f;
    }

    class CEmissionDoubleHider : public CHider {
        public:
            explicit CEmissionDoubleHider(int thread) : CHider(thread) {}

            void renderingLoop() override {
                if (context.thread == 0 && outsideCall())
                    outsideCall()(context);
                CRenderer::CJob job;
                while (true) {
                    CRenderer::dispatchJob(context.thread, job);
                    if (job.type == CRenderer::CJob::TERMINATE)
                        break;
                    if (job.type == CRenderer::CJob::BUCKET) {
                        context.currentXBucket++;
                        if (context.currentXBucket == CRenderer::xBuckets) {
                            context.currentXBucket = 0;
                            context.currentYBucket++;
                        }
                    }
                }
            }
    };

    const OrCapability kProvides[] = {{OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};

    OrHiderInstance *emissionCreate(const OrHiderCreateInfo *info) { return instanceOf(new CEmissionDoubleHider(info->thread)); }
    void emissionDestroy(OrHiderInstance *instance) { delete hiderOf(instance); }

    const OrHiderTable *emissionTable() {
        static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, "lt_emission_double", nullptr, 0, kProvides, 1, OR_HIDER_DISPATCH_BUCKETS, nullptr, emissionCreate,
                                           emissionDestroy};
        return &table;
    }

    // ---- what one context does ----------------------------------------------------------------------------------------------------

    enum class Scene { Quad, Random, Cull };

    struct Outcome {
            bool ran = false;
            Asked answer, again; // the first ask and a second one in the same context (Quad and Random)
    };

    // The calls of one context: `inside` says whether a shading call is in progress (and then the draws are disturbed first). `scene` says which statuses the calls must give.
    void probe(CShadingContext &ctx, bool inside, bool noState, Scene scene, const std::string &label, Outcome &out) {
        CLightService *svc = ctx.lightService();
        const openrender::shading::LightFrame *frame = ctx.lightFrame();
        LT_CHECK(svc != nullptr);
        LT_CHECK(frame != nullptr);
        if (svc == nullptr || frame == nullptr)
            return;
        // one ask first: the first run that needs a state of its own may have to create one, which leaves the free list one longer for good; the snapshot is of the settled context
        {
            const Query warm = makeQuery(*frame, 8, 0x0A7E5000ull);
            (void)ask(*svc, warm);
        }
        if (inside)
            disturbDraws(ctx);
        // inside a shading call the state is the call's; outside one a hider's context may hold a dormant state (reported, whichever it is), and `noState` runs with none at all
        if (inside)
            LT_CHECK(ctx.currentShadingState != nullptr);
        if (noState)
            LT_CHECK(ctx.currentShadingState == nullptr);
        const StateSnapshot before = snapshotOf(ctx, inside);
        if (inside) {
            LT_CHECK(before.cursorSeed != 0 || before.cursorBase != 0);
            LT_CHECK_INT(before.cursorDim, 5);
        }
        const int mgs = ctx.getServices()->maxGridSize();
        const int n = 2 * mgs + 5;
        LT_CHECK(n > mgs);
        const Query q = makeQuery(*frame, n, 0x0A7E5100ull);
        out.ran = true;

        out.answer = ask(*svc, q);
        checkSame((label + ": after sampleEmission, pdfEmission and evalEmission").c_str(), before, snapshotOf(ctx, inside));
        // the same sample alone and in the batch: a sample's key, draws and time are all its answer depends on, never its place in a chunk (i at the ends of a chunk and across its boundary)
        {
            int bad = 0;
            const int rows[] = {0, mgs - 1, mgs, mgs + 1, n / 2, 2 * mgs - 1, 2 * mgs, n - 1};
            for (int r : rows) {
                const Asked one = ask(*svc, slice(q, r));
                bad += sameRow((label + ": sample " + std::to_string(r) + " alone against in the batch").c_str(), out.answer, r, one, 0);
            }
            checkSame((label + ": after the single-sample asks").c_str(), before, snapshotOf(ctx, inside));
            std::printf("  %s: %zu samples asked alone (at 0, maxGridSize() - 1, maxGridSize(), ... n - 1), %d fields differ from the batch's\n", label.c_str(), sizeof(rows) / sizeof(rows[0]), bad);
        }
        long okCount = 0, noSample = 0;
        for (int i = 0; i < n; ++i) {
            okCount += out.answer.a.status[(size_t)i] == OR_LIGHT_STATUS_OK;
            noSample += out.answer.a.status[(size_t)i] == OR_LIGHT_STATUS_NO_SAMPLE;
        }
        if (scene == Scene::Cull) {
            // a run that leaves no entry: every sample is NO_SAMPLE (a valid query with no sample here), the state is back
            LT_CHECK_INT(noSample, n);
            LT_CHECK_INT(okCount, 0);
            std::printf("  %s: %ld of %d samples NO_SAMPLE (the run pushed no entry), state restored\n", label.c_str(), noSample, n);
        }
        else {
            LT_CHECK_INT(okCount, n); // n above maxGridSize() is answered, in chunks
            out.again = ask(*svc, q);
            checkSame((label + ": after the second ask").c_str(), before, snapshotOf(ctx, inside));
            sameAnswer((label + ": the second ask against the first").c_str(), out.answer, out.again);
            std::printf("  %s: %ld of %d samples OK (n = 2 maxGridSize() + 5, maxGridSize() %d), state restored after each ask\n", label.c_str(), okCount, n, mgs);
        }

        // an early exit: no area-light sampler. Nothing can be sampled; the guard puts everything back
        openrender::shading::IAreaLightSampler *sampler = ctx.areaLightSampler();
        ctx.setAreaLightSampler(nullptr);
        const Query small = makeQuery(*frame, 64, 0x0A7E5200ull);
        const Asked early = ask(*svc, small);
        ctx.setAreaLightSampler(sampler);
        long unavailable = 0;
        for (int i = 0; i < 64; ++i)
            unavailable += early.a.status[(size_t)i] == OR_LIGHT_STATUS_UNAVAILABLE;
        LT_CHECK_INT(unavailable, 64);
        checkSame((label + ": after an early exit (no area-light sampler)").c_str(), before, snapshotOf(ctx, inside));
        std::printf("  %s: %ld of 64 samples UNAVAILABLE with no area-light sampler, state restored\n", label.c_str(), unavailable);
    }

    // The same probe in a shading call and in the double hider; returns both outcomes
    void inShadingCall(const std::string &format, const std::string &scene, Scene which, Outcome &out) {
        std::mutex lock;
        bool done = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
            if (ctx.lightService() == nullptr || ctx.lightFrame() == nullptr || batch.numPoints < 1)
                return;
            std::lock_guard<std::mutex> l(lock);
            if (done)
                return;
            done = true;
            probe(ctx, true, false, which, scene + " " + format + " inside a shading call", out);
        });
        SessionOptions o;
        o.hider = "reyes";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/" + scene + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK(done);
    }

    void outsideShading(const std::string &format, const std::string &scene, Scene which, Outcome &out, Outcome &none) {
        outsideCall() = [&](CShadingContext &ctx) {
            std::printf("  %s %s: the hider's context holds %s current shading state outside any shading call\n", scene.c_str(), format.c_str(), ctx.currentShadingState != nullptr ? "a" : "no");
            probe(ctx, false, false, which, scene + " " + format + " outside any shading call", out);
            // and with no current shading state at all (FR-019: the run takes a state of its own and puts the pointer back)
            CShadingState *saved = ctx.currentShadingState;
            ctx.currentShadingState = nullptr;
            probe(ctx, false, true, which, scene + " " + format + " with no current shading state", none);
            LT_CHECK(ctx.currentShadingState == nullptr);
            ctx.currentShadingState = saved;
        };
        SessionOptions o;
        o.hider = "lt_emission_double";
        o.format = format;
        o.threads = 1;
        o.size = 8;
        o.rib = readSourceFile("tests/lights/scenes/" + scene + ".rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        outsideCall() = nullptr;
        LT_CHECK_INT(r.errors, 0);
    }

    void compare(const std::string &scene, const std::string &format, Scene which) {
        Outcome in, out, none;
        inShadingCall(format, scene, which, in);
        outsideShading(format, scene, which, out, none);
        LT_CHECK(in.ran);
        LT_CHECK(out.ran);
        LT_CHECK(none.ran);
        if (!in.ran || !out.ran || !none.ran)
            return;
        sameAnswer((scene + " " + format + ": inside a shading call against no current state").c_str(), in.answer, none.answer);
        // inside and outside: every field of the answer, bit for bit (for the culled light: the statuses and the zeros the answer holds)
        const int bad = sameAnswer((scene + " " + format + ": inside a shading call against outside").c_str(), in.answer, out.answer);
        std::printf("  %s %s: %d fields differ between the answer inside a shading call and outside\n", scene.c_str(), format.c_str(), bad);
        if (which == Scene::Random && in.answer.allOk) {
            // the light really draws random(): Le / (I cos) = 0.5 + 0.5 random() takes many values in [0.5, 1], and the same ones outside (sameAnswer says so)
            std::set<uint32_t> distinct;
            double lo = 2.0, hi = -1.0;
            for (int i = 0; i < in.answer.a.n; ++i) {
                const size_t s = (size_t)i;
                const OrLightPoint &pt = in.answer.a.point[s];
                const double nl = std::sqrt((double)pt.N[0] * pt.N[0] + (double)pt.N[1] * pt.N[1] + (double)pt.N[2] * pt.N[2]); // the sampler's N is not unit length
                const double c = ((double)in.answer.a.direction[3 * s] * pt.N[0] + (double)in.answer.a.direction[3 * s + 1] * pt.N[1] + (double)in.answer.a.direction[3 * s + 2] * pt.N[2]) / nl;
                if (c < 1e-2)
                    continue;
                const double f = (double)in.answer.a.Le[3 * s] / (10.0 * c);
                lo = std::min(lo, f);
                hi = std::max(hi, f);
                distinct.insert(bitsOf((float)f));
            }
            std::printf("  %s: Le / (I cos) takes %zu distinct values in [%.4f, %.4f]\n", scene.c_str(), distinct.size(), lo, hi);
            LT_CHECK(distinct.size() >= 100);
            LT_CHECK(lo >= 0.5 - 1e-3 && hi <= 1.0 + 1e-3);
            LT_CHECK(hi - lo > 0.3);
        }
    }

} // namespace

OR_REGISTER_HIDER(emissionTable)

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_bound_emission_outside_shading <rslo|slo>\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0); // a crash must not lose the lines before it
    const std::string format = argv[1];
    compare("lt-bound-quad", format, Scene::Quad);
    compare("lt-bound-random", format, Scene::Random);
    compare("lt-bound-cull", format, Scene::Cull);
    return LT_RESULT((std::string("LightBound_EmissionOutsideShading-") + format).c_str());
}
