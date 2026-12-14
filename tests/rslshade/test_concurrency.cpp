// Spec 052 (libRSLShade) Phase 10, concurrency (US5; FR-026, FR-037; task T136). The contract (c-api.md "Threads"): a session and a loaded shader are shared
// between threads, an instance takes one evaluation at a time, host callbacks may run on several threads at once. Each mode below states what it covers; a pass is
// recorded with the thread count and the platform it ran on and is coverage of THAT, never "race-free" (TSan covers only the .rslo engine tests with the JIT off).
//
//   eight    Shade_Concurrency: eight threads over one session and one loaded shader, an instance each, 40 evaluations each: every result equals a serial run
//   shared   Shade_Concurrency_SharedInstance: one instance used by two evaluations at once: the second is refused with OR_STATUS_BAD_ARGUMENT (the atomic in-use
//            flag), the first completes; and a hammering of one instance from two threads gives only OK (equal to the serial run) and BAD_ARGUMENT
//   slots    Shade_Limits_Wait and Shade_Concurrency_Slots (one program, two names): two slots and eight threads: a caller waits for a slot and every evaluation
//            completes with equal results (the wait half of FR-037's Shade_Limits)
//   churn    Shade_Concurrency_SessionChurn: sessions created and destroyed from several threads while others evaluate
//
// Usage: rslshade_test_concurrency <eight|shared|slots|churn> --shaders=<test shaders> --probes=<probes>
#include <atomic>
#include <condition_variable>
#include <thread>

#include "p10_support.h"

using namespace rslsp10;

namespace {

    std::string g_shaders, g_probes;

    const char *platform() {
#if defined(__APPLE__)
        return "macOS";
#else
        return "Linux";
#endif
    }

    void eight() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = makeSession(0, 8);
            OrRslsShader *sh = loadFile(session, probePath(g_shaders, "rsls_surface_params", fmt), formatOf(fmt));
            if (sh == nullptr) {
                orRslsSessionDestroy(session);
                return;
            }
            const std::vector<float> serial = surfaceRun(session, sh);
            EXPECT(!serial.empty());
            std::atomic<int> wrong{0}, done{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 8; ++t)
                threads.emplace_back([&] {
                    OrRslsInstance *in = nullptr;
                    if (orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) != OR_STATUS_OK) {
                        ++wrong;
                        return;
                    }
                    for (int i = 0; i < 40; ++i) {
                        const SOut out = evaluateBoth(session, in, nullptr, makeBatch(true));
                        std::vector<float> d = out.ci;
                        d.insert(d.end(), out.oi.begin(), out.oi.end());
                        if (out.status != OR_STATUS_OK || !sameBits(d, serial))
                            ++wrong;
                        ++done;
                    }
                    orRslsInstanceRelease(in);
                });
            for (std::thread &t : threads)
                t.join();
            printf("concurrency eight%s: %d evaluations on 8 threads over one session and one shader, %d differ from the serial run (coverage of 8 threads on %s)\n", f.c_str(), done.load(), wrong.load(), platform());
            EXPECT_MSG(wrong.load() == 0 && done.load() == 320, wrong.load() << " of 320 evaluations differ or failed" << f);
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(session);
        }
    }

    void shared() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            // one evaluation held inside the host's callback, a second one on the same instance
            rslshost::CHost host;
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
            std::mutex m;
            std::condition_variable cv;
            bool inside = false, go = false;
            host.inCallback = [&](const std::string &member) {
                if (member != "attribute")
                    return;
                std::unique_lock<std::mutex> g(m);
                inside = true;
                cv.notify_all();
                cv.wait_for(g, std::chrono::seconds(10), [&] { return go; });
            };
            OrRslsSession *session = hostSession(&host, nullptr, 2);
            SProbe p(session, probePath(g_probes, "rsls_probe_attr_tex", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (p.instance != nullptr) {
                OrStatus first = OR_STATUS_ERROR;
                std::thread t([&] { first = evaluateBoth(session, p.instance, nullptr, makeBatch(true)).status; });
                {
                    std::unique_lock<std::mutex> g(m);
                    EXPECT_MSG(cv.wait_for(g, std::chrono::seconds(10), [&] { return inside; }), "the first evaluation never reached the host" << f);
                }
                const SOut second = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
                EXPECT_MSG(second.status == OR_STATUS_BAD_ARGUMENT, "a second evaluation of an instance in use gave status " << (int)second.status << f);
                EXPECT_MSG(countRecords(second.records, "in use") >= 1, "the refusal does not say the instance is in use" << f);
                {
                    std::lock_guard<std::mutex> g(m);
                    go = true;
                }
                cv.notify_all();
                t.join();
                EXPECT_MSG(first == OR_STATUS_OK, "the first evaluation did not complete (status " << (int)first << ")" << f);
                // after both: the instance is free again
                EXPECT_MSG(evaluateBoth(session, p.instance, nullptr, makeBatch(true)).status == OR_STATUS_OK, "the instance stays in use after the evaluation" << f);
            }
            orRslsSessionDestroy(session);
            // a hammering of one instance from two threads: OK and equal, or refused, never anything else
            OrRslsSession *s2 = makeSession(0, 2);
            OrRslsShader *sh = loadFile(s2, probePath(g_shaders, "rsls_surface_params", fmt), formatOf(fmt));
            OrRslsInstance *in = nullptr;
            orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
            const SOut reference = evaluateBoth(s2, in, nullptr, makeBatch(true));
            std::atomic<int> ok{0}, refused{0}, other{0};
            auto hammer = [&] {
                for (int i = 0; i < 100; ++i) {
                    const SOut out = evaluateBoth(s2, in, nullptr, makeBatch(true));
                    if (out.status == OR_STATUS_OK && sameBits(out.ci, reference.ci) && sameBits(out.oi, reference.oi))
                        ++ok;
                    else if (out.status == OR_STATUS_BAD_ARGUMENT)
                        ++refused;
                    else
                        ++other;
                }
            };
            std::thread a(hammer), b(hammer);
            a.join();
            b.join();
            printf("concurrency shared instance%s: 200 evaluations on 2 threads: %d OK, %d refused, %d other (coverage of 2 threads on %s)\n", f.c_str(), ok.load(), refused.load(), other.load(), platform());
            EXPECT_MSG(other.load() == 0 && ok.load() >= 1, other.load() << " evaluations were neither equal to the serial run nor refused" << f);
            orRslsInstanceRelease(in);
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(s2);
        }
    }

    void slots() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = makeSession(0, 2); // two slots
            OrRslsShader *sh = loadFile(session, probePath(g_shaders, "rsls_surface_params", fmt), formatOf(fmt));
            if (sh == nullptr) {
                orRslsSessionDestroy(session);
                return;
            }
            const std::vector<float> serial = surfaceRun(session, sh);
            std::atomic<int> wrong{0}, done{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 8; ++t) // eight threads, an instance each, for two slots: a caller waits
                threads.emplace_back([&] {
                    OrRslsInstance *in = nullptr;
                    orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                    for (int i = 0; i < 25; ++i) {
                        const SOut out = evaluateBoth(session, in, nullptr, makeBatch(true));
                        std::vector<float> d = out.ci;
                        d.insert(d.end(), out.oi.begin(), out.oi.end());
                        if (out.status != OR_STATUS_OK || !sameBits(d, serial))
                            ++wrong;
                        ++done;
                    }
                    orRslsInstanceRelease(in);
                });
            for (std::thread &t : threads)
                t.join();
            printf("slots%s: 8 threads over 2 slots: %d evaluations completed, %d differ (coverage of 8 threads on %s)\n", f.c_str(), done.load(), wrong.load(), platform());
            EXPECT_MSG(done.load() == 200 && wrong.load() == 0, "with 2 slots and 8 threads " << done.load() << " of 200 completed, " << wrong.load() << " differ or failed" << f);
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(session);
        }
    }

    void churn() {
        // one long-lived session evaluates while others are created and destroyed on other threads
        OrRslsSession *live = makeSession(0, 4);
        OrRslsShader *sh = loadFile(live, probePath(g_shaders, "rsls_surface_params", 1), OR_RSLS_FORMAT_RSLO);
        const std::vector<float> serial = surfaceRun(live, sh);
        std::atomic<bool> stop{false};
        std::atomic<int> wrong{0}, evaluations{0}, sessions{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < 2; ++t)
            threads.emplace_back([&] {
                while (!stop.load()) {
                    if (surfaceRun(live, sh) != serial)
                        ++wrong;
                    ++evaluations;
                }
            });
        for (int t = 0; t < 3; ++t)
            threads.emplace_back([&, t] {
                for (int i = 0; i < 25; ++i) {
                    OrRslsSession *s = makeSession();
                    OrRslsShader *x = loadFile(s, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
                    if (surfaceRun(s, x).empty())
                        ++wrong;
                    orRslsShaderRelease(x);
                    orRslsSessionDestroy(s);
                    ++sessions;
                }
                (void)t;
            });
        for (size_t i = 2; i < threads.size(); ++i)
            threads[i].join();
        stop = true;
        threads[0].join();
        threads[1].join();
        printf("concurrency session churn: %d sessions created and destroyed on 3 threads while %d evaluations ran on 2 (coverage of 5 threads on %s)\n", sessions.load(), evaluations.load(), platform());
        EXPECT_MSG(wrong.load() == 0 && sessions.load() == 75, wrong.load() << " wrong results, " << sessions.load() << " of 75 sessions");
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(live);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_concurrency <eight|shared|slots|churn> --shaders=<dir> --probes=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_shaders = argValue(argc, argv, "shaders");
    g_probes = argValue(argc, argv, "probes");
    if (g_shaders.empty() || g_probes.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "eight")
        eight();
    else if (mode == "shared")
        shared();
    else if (mode == "slots")
        slots();
    else if (mode == "churn")
        churn();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
