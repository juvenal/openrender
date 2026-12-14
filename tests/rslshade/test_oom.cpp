// Spec 052 (libRSLShade) Phase 10, allocation failure (US5; FR-024; task T142's test). Where it can be provoked: this program replaces the global operator new with one
// that, on the calling thread, throws std::bad_alloc at the k-th allocation after it is armed. Every entry that allocates is called with k = 0, 1, 2 ... until
// the call needs fewer than k allocations and succeeds (a sample of the k beyond 200, to bound the run); a call that fails must
//   - return OR_STATUS_OUT_OF_MEMORY (and nothing else: not ERROR, not OK, not a crash, not std::terminate)
//   - hand back no handle (the output pointer stays NULL), and not leave the session unusable: the next call, with the failure disarmed, loads and evaluates the
//     anchor shader and gets the answer it got before
// Allocations by malloc, strdup and the like (the engine's C code) are not provoked by this: only operator new, which is what the facade and the engine's C++ use.
// The hook is checked to be in the loop at all (the library sees the program's operator new): a hook that no allocation of the library reached fails the test, so a
// platform where the replacement does not interpose is reported, not passed.
//
// Usage: rslshade_test_oom --shaders=<test shaders> --probes=<probes>
#include <atomic>
#include <cstdlib>
#include <functional>
#include <new>
#include <thread>

#include "p10_support.h"

// The hook is inert unless the calling thread armed it: a thread that did not arm sees plain malloc and counts nothing, and the program's own code before and after a
// provoked call runs with the hook disarmed (ScopedArm disarms in its destructor, also when the call throws). operator new itself cannot be un-replaced in a running
// program; "installed only while armed" is what is provable, and the test checks it (a thread that did not arm is never failed, below).
namespace {
    thread_local long t_failAt = -1; // the allocation (counted from arming) that fails; -1: not armed
    thread_local long t_count = 0;   // allocations since arming, on this thread only
    thread_local long t_seen = 0;    // allocations made while armed, on this thread only
    struct ScopedArm {
            explicit ScopedArm(long k) {
                t_count = 0;
                t_failAt = k;
            }
            ~ScopedArm() { t_failAt = -1; }
            ScopedArm(const ScopedArm &) = delete;
            ScopedArm &operator=(const ScopedArm &) = delete;
    };
    void disarm() {
        t_failAt = -1;
    }
    bool armed() {
        return t_failAt >= 0;
    }
} // namespace

// The replacement functions below pair malloc with free on purpose; GCC's inlining sees `delete p` become free(p) on a `new` result and warns (-Wmismatched-new-delete)
// where the pairing is the replacement's own. Clang has no such warning.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif

void *operator new(std::size_t n) {
    if (armed()) {
        ++t_seen;
        if (t_count++ == t_failAt) {
            t_failAt = -1;
            throw std::bad_alloc();
        }
    }
    if (void *p = std::malloc(n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void *operator new[](std::size_t n) {
    return operator new(n);
}
void *operator new(std::size_t n, const std::nothrow_t &) noexcept {
    if (armed()) {
        ++t_seen;
        if (t_count++ == t_failAt) {
            t_failAt = -1;
            return nullptr;
        }
    }
    return std::malloc(n == 0 ? 1 : n);
}
void *operator new[](std::size_t n, const std::nothrow_t &t) noexcept {
    return operator new(n, t);
}
void operator delete(void *p) noexcept {
    std::free(p);
}
void operator delete[](void *p) noexcept {
    std::free(p);
}
void operator delete(void *p, std::size_t) noexcept {
    std::free(p);
}
void operator delete[](void *p, std::size_t) noexcept {
    std::free(p);
}

using namespace rslsp10;

namespace {

    std::string g_shaders, g_probes;

    struct SOp {
            const char *name;
            std::function<OrStatus(bool &handleGiven)> run; // calls the entry; handleGiven: the call handed back a handle (which the op releases)
            bool runsLlvm = false;                          // for a .slo this entry runs LLVM, which is built without exceptions: not injected (c-api.md, "Allocation failure")
    };

    // Sweeps k for one operation; returns how many failures were provoked
    size_t sweep(const SOp &op, OrRslsSession *check, OrRslsShader *anchor, const std::vector<float> &reference, long &seenByHook) {
        size_t provoked = 0;
        long k = 0;
        for (int guard = 0; guard < 4000; ++guard) {
            bool given = false;
            const long before = t_seen;
            OrStatus st;
            {
                ScopedArm arm(k);
                st = op.run(given);
            }
            seenByHook += t_seen - before; // allocations made while armed, on this thread
            if (st == OR_STATUS_OK)
                break; // the call needed no more than k allocations: swept
            ++provoked;
            EXPECT_MSG(threadSinkClean(), op.name << ": a diagnostic sink was left installed on the thread after the allocation " << k << " failed");
            EXPECT_MSG(st == OR_STATUS_OUT_OF_MEMORY, op.name << ": the allocation " << k << " failed and the status is " << (int)st << ", not OUT_OF_MEMORY");
            EXPECT_MSG(!given, op.name << ": a handle was handed back with a failure status (allocation " << k << ")");
            if (k < 100 || guard % 10 == 0) {
                const std::vector<float> now = surfaceRun(check, anchor);
                if (!sameBits(now, reference)) {
                    EXPECT_MSG(false, op.name << ": after the allocation " << k << " failed the session no longer gives the anchor's answer");
                    break;
                }
            }
            k += k < 200 ? 1 : k / 20;
        }
        return provoked;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    g_shaders = argValue(argc, argv, "shaders");
    g_probes = argValue(argc, argv, "probes");
    if (g_shaders.empty() || g_probes.empty()) {
        fprintf(failStream(), "usage: rslshade_test_oom --shaders=<dir> --probes=<dir>\n");
        return 2;
    }
    {
        // the hook counts and fails only the thread that armed it: another thread allocates freely while this one is armed, and this one is clean again after
        std::atomic<int> go{0}, other{0};
        std::thread t([&] {
            while (go.load() == 0)
                std::this_thread::yield();
            try {
                std::vector<int> v(1000);
                other = v.size() == 1000 ? 1 : -1;
            }
            catch (...) {
                other = -1;
            }
        });
        bool threw = false;
        {
            ScopedArm arm(0);
            go = 1;
            while (other.load() == 0)
                std::this_thread::yield();
            try {
                std::vector<int> mine(10); // the armed thread's own first allocation fails
            }
            catch (const std::bad_alloc &) {
                threw = true;
            }
        }
        t.join();
        std::vector<int> after(10); // disarmed again
        EXPECT_MSG(other.load() == 1, "another thread's allocation failed or was counted while this thread was armed");
        EXPECT_MSG(threw, "the armed thread's own allocation did not fail: the hook is not in effect");
        EXPECT_MSG(!armed() && after.size() == 10, "the hook stays armed after the scope");
    }
    for (uint8_t fmt : formats()) {
        const std::string f = fmt == 2 ? " .slo" : " .rslo";
        OrRslsSession *session = makeSession();
        OrRslsShader *anchor = loadFile(session, probePath(g_shaders, "rsls_anchor", fmt), formatOf(fmt));
        if (anchor == nullptr)
            return 1;
        const std::vector<float> reference = surfaceRun(session, anchor);
        const std::vector<unsigned char> bytes = readBytes(probePath(g_shaders, "rsls_anchor", fmt));
        OrRslsShader *params = loadFile(session, probePath(g_shaders, "rsls_surface_params", fmt), formatOf(fmt));
        OrRslsInstance *paramsInstance = nullptr;
        orRslsInstanceCreate(params, OR_RSLS_ROLE_SURFACE, nullptr, &paramsInstance, nullptr);
        OrRslsShader *lightShader = loadFile(session, probePath(g_probes, "rsls_light_point", fmt), formatOf(fmt));
        OrRslsInstance *lightInstance = nullptr;
        orRslsInstanceCreate(lightShader, OR_RSLS_ROLE_LIGHT, nullptr, &lightInstance, nullptr);
        OrRslsScene *scene = nullptr;
        orRslsSceneCreate(session, &scene);
        OrRslsInstance *evalInstance = nullptr;
        orRslsInstanceCreate(anchor, OR_RSLS_ROLE_SURFACE, nullptr, &evalInstance, nullptr);

        OrRslsSessionDesc desc = rslstest::defaultDesc(nullptr);
        std::vector<SOp> ops;
        ops.push_back({"orRslsShaderLoadMemory", [&](bool &given) {
                           OrRslsShader *sh = nullptr;
                           const OrStatus st = orRslsShaderLoadMemory(session, "oom", bytes.data(), bytes.size(), formatOf(fmt), &sh, nullptr);
                           given = sh != nullptr;
                           disarm(); // the release is not part of what is provoked
                           orRslsShaderRelease(sh);
                           return st;
                       },
                       true});
        ops.push_back({"orRslsInstanceCreate", [&](bool &given) {
                           OrRslsInstance *in = nullptr;
                           const OrStatus st = orRslsInstanceCreate(anchor, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
                           given = in != nullptr;
                           disarm();
                           orRslsInstanceRelease(in);
                           return st;
                       },
                       true});
        ops.push_back({"orRslsInstanceSetFloats", [&](bool &) {
                           const float v[2] = {0.5f, 0.25f};
                           return orRslsInstanceSetFloats(paramsInstance, "Kd", OR_RSLS_VAR_FLOAT, 1, 0, v, nullptr);
                       }});
        ops.push_back({"orRslsInstanceSetStrings", [&](bool &) {
                           const char *s = "oomlabel";
                           return orRslsInstanceSetStrings(paramsInstance, "label", 0, &s, nullptr);
                       }});
        ops.push_back({"orRslsInstanceSetTransform", [&](bool &) {
                           float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0.5f, 0, 0, 1};
                           return orRslsInstanceSetTransform(paramsInstance, m, nullptr, nullptr);
                       },
                       true}); // a re-bind
        const SBatch evalBatch = makeBatch(true);
        const OrRslsBatch evalCb = toBatch(evalBatch);
        std::vector<float> evalCi(3 * evalBatch.numPoints), evalOi(3 * evalBatch.numPoints); // the buffers exist before the failure is armed
        ops.push_back({"orRslsEvaluate", [&](bool &) {
                           OrRslsOutputs out;
                           std::memset(&out, 0, sizeof(out));
                           out.structSize = sizeof(out);
                           out.Ci = evalCi.data();
                           out.Oi = evalOi.data();
                           OrRslsEvaluation w;
                           std::memset(&w, 0, sizeof(w));
                           w.structSize = sizeof(w);
                           w.surface = evalInstance;
                           return orRslsEvaluate(session, &w, &evalCb, &out, nullptr);
                       }});
        ops.push_back({"orRslsSceneCreate", [&](bool &given) {
                           OrRslsScene *sc = nullptr;
                           const OrStatus st = orRslsSceneCreate(session, &sc);
                           given = sc != nullptr;
                           disarm();
                           orRslsSceneRelease(sc);
                           return st;
                       }});
        ops.push_back({"orRslsSceneAddLight", [&](bool &) {
                           const OrStatus st = orRslsSceneAddLight(scene, lightInstance);
                           disarm();
                           orRslsSceneClear(scene);
                           return st;
                       }});
        ops.push_back({"orRslsSessionCreate", [&](bool &given) {
                           OrRslsSession *s = nullptr;
                           const OrStatus st = orRslsSessionCreate(&desc, &s, nullptr);
                           given = s != nullptr;
                           disarm();
                           orRslsSessionDestroy(s);
                           return st;
                       }});

        long seen = 0;
        // every entry once, unarmed: a .slo's first evaluation and first bind compile it (LLVM), and that happens here and not under the injection
        for (const SOp &op : ops) {
            bool given = false;
            op.run(given);
        }
        for (const SOp &op : ops) {
            if (fmt == 2 && op.runsLlvm) {
                printf("allocation failure%s: %-28s NOT SWEPT (it runs LLVM, which is built without exceptions: an allocation failure inside LLVM ends the process; c-api.md)\n", f.c_str(), op.name);
                continue;
            }
            const size_t provoked = sweep(op, session, anchor, reference, seen);
            printf("allocation failure%s: %-28s %zu failures provoked\n", f.c_str(), op.name, provoked);
            EXPECT_MSG(provoked >= 1, op.name << ": no allocation of the call could be made to fail" << f << " (the hook is not in the library's allocations, or the call allocates nothing)");
        }
        EXPECT_MSG(seen > 0, "the hook saw no allocation of the library: operator new is not interposed on this platform");
        orRslsInstanceRelease(evalInstance);
        orRslsSceneRelease(scene);
        orRslsInstanceRelease(lightInstance);
        orRslsShaderRelease(lightShader);
        orRslsInstanceRelease(paramsInstance);
        orRslsShaderRelease(params);
        orRslsShaderRelease(anchor);
        orRslsSessionDestroy(session);
    }
    return finish("oom");
}
