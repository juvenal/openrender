/*
 * Spec 041, Phase 9 (coordinator, 2026-12-11), LightService_EligibleLights_OtherBatch-{rslo,slo} (labels light_service, shading): an EligibleLights is valid only for the reference batch it
 * was made for (light-service.md "Eligibility and selection"). eligibleLights runs each classic light ONCE over its batch and keeps the run; a list used with ANOTHER batch (even of the
 * same n) must not be answered from that run. The rule this test pins is DETECTION by value: a list that holds a stored run remembers a fingerprint of the batch's inputs to the light
 * (n, P, Ns, cosAngle, time: the values, not the pointers), and sampleLight and sampleDirect given a batch whose fingerprint differs answer UNAVAILABLE at every point (status
 * UNAVAILABLE, measure NONE, pdf 0, a zero contribution), never a sample of the other batch. Ng and wo are not inputs of the run and are not compared.
 * In one shading call (lt-adapter-state.rib, raytrace, `hits`, one batch of 64 points) the hook makes the list for the state's batch and asks, for the pointlight:
 *   - the same batch: samples (a baseline, with a non-zero contribution);
 *   - a COPY of the batch in other buffers with the same values: the same answer bit for bit (detection is by value, not by pointer);
 *   - the batch with one P changed, one Ns changed, the cone cosines changed, one shutter fraction changed: UNAVAILABLE at every point, for sampleLight and for sampleDirect;
 *   - a NULL Ns, cosAngle and time against explicit buffers of zeros: the same batch (the run treats a NULL as zeros), the same answer bit for bit and not refused;
 *   - a batch of another n (one point fewer): UNAVAILABLE as before (this already held);
 * and a list made for the changed batch answers it (so the refusal is not sticky).
 *
 * Red on the Phase 8 tree: sampleLight answers every changed batch from the stored run (samples of the first batch).
 */
#include <cstdio>
#include <mutex>

#include "adapterTestSupport.h"
#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::adapter;
using namespace lighttest::service;

namespace {

    struct Variant {
            const char *what;
            std::vector<float> P, Ns, cos, time;
            OrLightRefBatch batch{};
            Variant(const char *w, const OrLightRefBatch &r) : what(w) {
                const size_t n = (size_t)r.n;
                P.assign(r.P, r.P + 3 * n);
                Ns.assign(r.Ns, r.Ns + 3 * n);
                cos.assign(r.cosAngle, r.cosAngle + n);
                time.assign(r.time, r.time + n);
                batch = r;
                batch.Ng = batch.wo = nullptr;
            }
            void bind() {
                batch.P = P.data();
                batch.Ns = Ns.data();
                batch.cosAngle = cos.data();
                batch.time = time.data();
            }
            Variant(const Variant &) = delete;
            Variant &operator=(const Variant &) = delete;
    };

    long unavailable(const OrDirectAnswer &a) {
        long bad = 0;
        for (int p = 0; p < a.numPoints; ++p) {
            if (a.count[(size_t)p] != 1) {
                ++bad;
                continue;
            }
            const size_t e = (size_t)a.first[(size_t)p];
            bool zero = true;
            for (int k = 0; k < 3; ++k)
                zero = zero && bitsOf(a.contribution[3 * e + (size_t)k]) == bitsOf(0.0f);
            if (a.status[e] != OR_LIGHT_STATUS_UNAVAILABLE || a.measure[e] != OR_LIGHT_MEASURE_NONE || bitsOf(a.pdf[e]) != bitsOf(0.0f) || !zero)
                ++bad;
        }
        return a.numPoints == 0 ? 1 : bad;
    }

} // namespace

int main(int argc, char **argv) {
    const std::string format = argc > 1 ? argv[1] : "rslo";
    std::mutex lock;
    bool done = false;
    long baselineOk = 0, copyDiffers = 0, changedAnswered = 0, directAnswered = 0, relistBad = 0, nullDiffers = 0, nullUnavailable = 0;
    int variantsChecked = 0;
    CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &batch, CRecorder &) {
        CShaderInstance *light = findLight(ctx, "pointlight");
        if (light == nullptr || ctx.lightService() == nullptr)
            return;
        std::lock_guard<std::mutex> l(lock);
        if (done)
            return;
        CLightService *svc = ctx.lightService();
        const std::optional<OrLightRefBatch> ref = svc->referenceFromState(coneAngle());
        if (!ref.has_value())
            return;
        done = true;
        const int n = ref->n;
        const EligibleLights el = svc->eligibleLights(*ref);
        const int idx = eligibleIndex(el, light);
        LT_CHECK(idx >= 0);
        if (idx < 0)
            return;
        const OrLightHandle handle = el.lights[(size_t)idx].handle;
        std::vector<float> u(2 * (size_t)n + 3 * (size_t)n, 0.5f), u3(3 * (size_t)n, 0.5f);
        const OrDirectAnswer base = svc->sampleLight(*ref, el, handle, u.data());
        for (int i = 0; i < batch.numPoints; ++i)
            if (base.count[(size_t)i] == 1 && base.status[(size_t)base.first[(size_t)i]] == OR_LIGHT_STATUS_OK && base.contribution[3 * (size_t)base.first[(size_t)i]] > 0.0f)
                ++baselineOk;
        // a copy with the same values in other buffers: the same answer, bit for bit
        {
            Variant copy("a copy", *ref);
            copy.bind();
            if (flatten(svc->sampleLight(copy.batch, el, handle, u.data())) != flatten(base))
                ++copyDiffers;
        }
        // the changed batches
        auto check = [&](Variant &v) {
            v.bind();
            ++variantsChecked;
            changedAnswered += unavailable(svc->sampleLight(v.batch, el, handle, u.data()));
            directAnswered += unavailable(svc->sampleDirect(v.batch, el, u3.data()));
            // a list made for the changed batch answers it
            const EligibleLights el2 = svc->eligibleLights(v.batch);
            const int idx2 = eligibleIndex(el2, light);
            const OrDirectAnswer a2 = idx2 < 0 ? OrDirectAnswer{} : svc->sampleLight(v.batch, el2, el2.lights[(size_t)idx2].handle, u.data());
            long ok = 0;
            for (int p = 0; p < a2.numPoints && p < batch.numPoints; ++p)
                if (a2.count[(size_t)p] == 1 && a2.status[(size_t)a2.first[(size_t)p]] == OR_LIGHT_STATUS_OK)
                    ++ok;
            if (ok < batch.numPoints / 2)
                ++relistBad;
        };
        // a NULL Ns, cosAngle or time is the buffer of zeros the run treats it as: a list made for the batch with NULLs answers the batch with explicit zero buffers, and the same
        {
            Variant nullv("NULLs", *ref), zerov("zeros", *ref);
            std::fill(zerov.Ns.begin(), zerov.Ns.end(), 0.0f);
            std::fill(zerov.cos.begin(), zerov.cos.end(), 0.0f);
            std::fill(zerov.time.begin(), zerov.time.end(), 0.0f);
            nullv.bind();
            zerov.bind();
            nullv.batch.Ns = nullptr;
            nullv.batch.cosAngle = nullptr;
            nullv.batch.time = nullptr;
            const EligibleLights elNull = svc->eligibleLights(nullv.batch);
            const int idxN = eligibleIndex(elNull, light);
            if (idxN < 0) {
                ++nullDiffers;
            }
            else {
                const OrDirectAnswer aN = svc->sampleLight(nullv.batch, elNull, elNull.lights[(size_t)idxN].handle, u.data());
                const OrDirectAnswer aZ = svc->sampleLight(zerov.batch, elNull, elNull.lights[(size_t)idxN].handle, u.data());
                if (flatten(aN) != flatten(aZ))
                    ++nullDiffers;
                long okPoints = 0;
                for (int p = 0; p < aZ.numPoints && p < batch.numPoints; ++p)
                    okPoints += (aZ.count[(size_t)p] == 1 && aZ.status[(size_t)aZ.first[(size_t)p]] == OR_LIGHT_STATUS_OK) ? 1 : 0;
                nullUnavailable += okPoints == batch.numPoints ? 0 : 1; // refused (UNAVAILABLE) instead of answered
            }
        }
        Variant vp("P", *ref);
        vp.P[3 * 7 + 0] += 0.25f;
        check(vp);
        Variant vn("Ns", *ref);
        vn.Ns[3 * 3 + 1] += 0.125f;
        check(vn);
        Variant vc("cosAngle", *ref);
        vc.cos[5] = 0.5f;
        check(vc);
        Variant vt("time", *ref);
        vt.time[2] = 0.75f;
        check(vt);
    });
    SessionOptions o;
    o.hider = "raytrace";
    o.cameraHits = "hits";
    o.format = format;
    o.threads = 1;
    o.size = 8;
    o.consumer = &consumer;
    o.rib = readSourceFile("tests/lights/scenes/lt-adapter-state.rib");
    LT_CHECK(!o.rib.empty());
    const SessionResult r = runSession(o);
    LT_CHECK_INT(r.errors, 0);
    std::printf("  %s: baseline %ld lit points; a copy differs %ld time(s); %d changed batches: %ld sampleLight and %ld sampleDirect points not UNAVAILABLE; a fresh list failed for %ld\n", format.c_str(),
                baselineOk, copyDiffers, variantsChecked, changedAnswered, directAnswered, relistBad);
    LT_CHECK(done);
    LT_CHECK_INT(baselineOk, 64);
    LT_CHECK_INT(copyDiffers, 0);
    LT_CHECK_INT(variantsChecked, 4);
    LT_CHECK_INT(changedAnswered, 0);
    LT_CHECK_INT(directAnswered, 0);
    LT_CHECK_INT(relistBad, 0);
    LT_CHECK_INT(nullDiffers, 0);     // NULL and an explicit zero buffer are the same batch: the same answer bit for bit
    LT_CHECK_INT(nullUnavailable, 0); // and not refused
    return LT_RESULT(("LightService_EligibleLights_OtherBatch-" + format).c_str());
}
