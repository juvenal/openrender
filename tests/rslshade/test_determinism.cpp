// Spec 052 (libRSLShade) Phase 10, determinism (US5; FR-022; task T138). A batch's result is a function of the shader, its parameters, the instance's key, the batch
// (seed, batchId, keys) and the host's answers, whatever the thread, the slot or the order of the calls: a shader that calls random() and a sampled builtin
// (noise()) is evaluated
//   - alone, on one thread (slot 0): the reference
//   - from eight threads at once, each with its own instance (all eight slots busy, so some run at slot 7), the same batch many times: every result equals it
//   - in two orders (batch X then batch Y, and Y then X) on the one session: each batch equals its own run alone
// in both formats. A pass is coverage of the thread count and the platform it ran on.
//
// Usage: rslshade_test_determinism --probes=<probes>
#include <atomic>
#include <thread>

#include "p10_support.h"

using namespace rslsp10;

namespace {

    std::vector<float> run(OrRslsSession *session, OrRslsShader *sh, uint64_t seed, uint64_t batchId, bool grid) {
        OrRslsBindOptions options;
        std::memset(&options, 0, sizeof(options));
        options.structSize = sizeof(options);
        options.instanceKey = 7; // the draws are keyed by the instance: every instance here has the same key
        OrRslsInstance *in = nullptr;
        if (orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, &options, &in, nullptr) != OR_STATUS_OK)
            return {};
        SBatch b = makeBatch(grid);
        b.seed = seed;
        b.batchId = batchId;
        OrRslsBatch cb = toBatch(b);
        cb.seed = seed;
        cb.batchId = batchId;
        std::vector<float> ci(3 * b.numPoints), oi(3 * b.numPoints);
        OrRslsOutputs out;
        std::memset(&out, 0, sizeof(out));
        out.structSize = sizeof(out);
        out.Ci = ci.data();
        out.Oi = oi.data();
        OrRslsEvaluation w;
        std::memset(&w, 0, sizeof(w));
        w.structSize = sizeof(w);
        w.surface = in;
        const OrStatus st = orRslsEvaluate(session, &w, &cb, &out, nullptr);
        orRslsInstanceRelease(in);
        if (st != OR_STATUS_OK)
            return {};
        ci.insert(ci.end(), oi.begin(), oi.end());
        return ci;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string shaders = argValue(argc, argv, "probes");
    if (shaders.empty()) {
        fprintf(failStream(), "usage: rslshade_test_determinism --probes=<dir>\n");
        return 2;
    }
    for (uint8_t fmt : formats()) {
        const std::string f = fmt == 2 ? " .slo" : " .rslo";
        OrRslsSession *session = makeSession(0, 8);
        OrRslsShader *sh = loadFile(session, probePath(shaders, "rsls_det", fmt), formatOf(fmt));
        if (sh == nullptr) {
            orRslsSessionDestroy(session);
            return 1;
        }
        const std::vector<float> x = run(session, sh, 11, 1, true), y = run(session, sh, 12, 2, false);
        EXPECT_MSG(!x.empty() && !y.empty() && !sameBits(x, y), "the two batches do not differ: the shader does not draw from the batch" << f);
        // the two orders on one session
        const std::vector<float> y2 = run(session, sh, 12, 2, false), x2 = run(session, sh, 11, 1, true);
        EXPECT_MSG(sameBits(x, x2) && sameBits(y, y2), "a batch's result depends on what ran before it" << f);
        // the same batch, same instance key, from eight threads at once
        std::atomic<int> wrong{0}, total{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < 8; ++t)
            threads.emplace_back([&, t] {
                for (int i = 0; i < 30; ++i) {
                    const bool pickX = ((i + t) % 2) == 0;
                    const std::vector<float> got = pickX ? run(session, sh, 11, 1, true) : run(session, sh, 12, 2, false);
                    if (!sameBits(got, pickX ? x : y))
                        ++wrong;
                    ++total;
                }
            });
        for (std::thread &t : threads)
            t.join();
        printf("determinism%s: %d evaluations from 8 threads (all eight slots busy), %d differ from the single-thread run (coverage of 8 threads on %s)\n", f.c_str(), total.load(), wrong.load(),
#if defined(__APPLE__)
               "macOS"
#else
               "Linux"
#endif
        );
        EXPECT_MSG(wrong.load() == 0 && total.load() == 240, wrong.load() << " of " << total.load() << " evaluations differ from the single-thread run" << f);
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(session);
    }
    return finish("determinism");
}
