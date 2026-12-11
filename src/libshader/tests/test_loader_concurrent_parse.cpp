/**
 * src/libshader/tests/test_loader_concurrent_parse.cpp
 *
 * Loader_ConcurrentParse (spec 052, tasks T033, engine changes E2 and E5, FR-026, US6).
 *
 * The .rslo loader (rslo.y) keeps its parse in process-wide flex/bison state and allocates from the process-wide scratch
 * arena, so two threads loading at once corrupt each other; the renderer never does it (its one ShadingSystem serialises
 * loads under its cache lock), the shading runtime library will (two sessions, two systems). E2 puts a process-wide parse
 * lock (and, under it, the arena lock of E3) around both passes. E5 makes the JIT engine's two lookups
 * (lookupInitEntry, getCachedMetadata) take the lock compileShader() already holds, because a session that compiles one
 * shader while another session looks one up reads the engine's maps while they are inserted into.
 *
 * .rslo half: two threads, each building a ShadingSystem per load and loading the shipped .rslo set (59 shaders) round
 * robin, 100 loads each, from different starting points, started together. Every description must equal (the digest of
 * loader_support.h: parameters, defaults, layout, entry points) the one a single thread loaded first.
 *
 * .slo half (JIT builds): the first half of the shipped .slo set is compiled and looked up by the main thread to fix the
 * expected results; then one thread compiles the second half (inserting into the engine's maps) while the other repeats
 * lookupInitEntry and getCachedMetadata of the first half 100 times and more, until the compiling thread is done; both
 * then check every shader. The lookups must return what the single thread saw.
 *
 * Red-first note: tasks T033 expected this test NOT to be red on the starting tree (an unsynchronised race need not fire) and named
 * T051's ThreadSanitizer run with E2 removed as its red proof. Measured on the starting tree (macOS, Release): it IS red, every run
 * (9 of 9): a flex fatal error ("end of buffer missed"), a wrong parse ("syntax error" then a different description), a crash, and,
 * once, the .slo half's "a lookup ... gave a different answer". E5 is still verified by reading the code (no race detector covers the
 * JIT: the TSan tree forces it off) and E2's absence still gets its TSan run at T051. It is registered behind OPENRENDER_052_RED_TESTS
 * only to keep it with the others of the phase.
 *
 *   argv[1] the directory of the compiled shipped shaders (build/shaders)
 */
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "common/diagnostics.h"
#include "common/memory.h"
#include "include/logging.hpp"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/shadingSystem.h"
#ifdef OPENRENDER_HAVE_LLVM
#include "libshader/shading/llvmJit.h"
#include "libshader/shading/sloLoader.h"
#endif
#include "contract_services.h"
#include "locked_services.h"
#include "loader_support.h"

using namespace openrender::shading;

namespace {

    std::atomic<int> g_failures{0};
    std::mutex g_reportLock;

    void fail(const std::string &what) {
        std::lock_guard<std::mutex> lock(g_reportLock);
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }

    // A reusable barrier for n threads
    class CBarrier {
        public:
            explicit CBarrier(int n) : count(n) {}
            void arriveAndWait() {
                std::unique_lock<std::mutex> lock(m);
                const int gen = generation;
                if (++waiting == count) {
                    waiting = 0;
                    ++generation;
                    cv.notify_all();
                }
                else {
                    cv.wait(lock, [&] { return gen != generation; });
                }
            }

        private:
            std::mutex m;
            std::condition_variable cv;
            const int count;
            int waiting = 0;
            int generation = 0;
    };

    // One load through a ShadingSystem of its own: the digest of the description, or "" when the load failed
    std::string loadDigest(const loadertest::SShaderFile &file, const char *format) {
        ShadingSystem system;
        loadertest::CDirResolver resolver(std::filesystem::path(file.path).parent_path().string());
        const ShaderRequest request{file.name.c_str(), kAnyShaderType, format, nullptr, &resolver};
        CShader *desc = system.find(request);
        return desc != nullptr ? loadertest::describe(*desc) : std::string();
    }

    void rsloHalf(const std::vector<loadertest::SShaderFile> &files) {
        // the single-thread reference
        std::map<std::string, std::string> expected;
        for (const auto &f : files) {
            const std::string d = loadDigest(f, "rslo");
            if (d.empty())
                fail("single-thread load of " + f.name + ".rslo failed");
            expected[f.name] = d;
        }

        CBarrier barrier(2);
        auto worker = [&](int who) {
            barrier.arriveAndWait();
            for (int i = 0; i < 100; i++) {
                const loadertest::SShaderFile &f = files[(size_t)(i * 7 + who * 31) % files.size()];
                const std::string d = loadDigest(f, "rslo");
                if (d.empty())
                    fail("thread " + std::to_string(who) + " load " + std::to_string(i) + " of " + f.name + ".rslo failed");
                else if (d != expected[f.name])
                    fail("thread " + std::to_string(who) + " load " + std::to_string(i) + " of " + f.name + ".rslo gave a different description");
            }
        };
        std::thread a(worker, 0), b(worker, 1);
        a.join();
        b.join();
    }

#ifdef OPENRENDER_HAVE_LLVM
    struct SMeta {
            bool found = false;
            size_t params = 0, vars = 0;
            std::string typeName, name;
            bool hasInit = false;
    };

    SMeta probe(const std::string &name) {
        SMeta m;
        SLOShaderInfo info;
        CLLVMJitEngine &jit = CLLVMJitEngine::getInstance();
        m.found = jit.getCachedMetadata(name, info);
        if (m.found) {
            m.params = info.params.size();
            m.vars = info.vars.size();
            m.typeName = info.typeName;
            m.name = info.name;
        }
        m.hasInit = jit.lookupInitEntry(name) != nullptr;
        return m;
    }

    bool same(const SMeta &a, const SMeta &b) {
        return a.found == b.found && a.params == b.params && a.vars == b.vars && a.typeName == b.typeName && a.name == b.name && a.hasInit == b.hasInit;
    }

    void sloHalf(const std::vector<loadertest::SShaderFile> &files) {
        if (files.size() < 4) {
            fail("fewer than four shipped .slo files");
            return;
        }
        const size_t half = files.size() / 2;
        std::map<std::string, SMeta> expected;

        // the first half: compiled and looked up by this thread, the expectation
        for (size_t i = 0; i < half; i++) {
            CShader *s = parseSloShader(files[i].name.c_str(), files[i].path.c_str());
            if (s == nullptr) {
                fail("single-thread parseSloShader of " + files[i].name + " failed");
                continue;
            }
            expected[files[i].name] = probe(files[i].name);
            if (!expected[files[i].name].found)
                fail("no cached metadata for " + files[i].name + " after its compile");
        }

        // the second half is compiled by one thread while the other looks the first half up, over and over
        std::atomic<bool> compiling{true};
        CBarrier barrier(2);
        std::vector<CShader *> secondHalf(files.size() - half, nullptr);
        std::thread compiler([&] {
            barrier.arriveAndWait();
            for (size_t i = half; i < files.size(); i++)
                secondHalf[i - half] = parseSloShader(files[i].name.c_str(), files[i].path.c_str());
            compiling = false;
        });
        std::thread looker([&] {
            barrier.arriveAndWait();
            int rounds = 0;
            while (compiling.load() || rounds < 100) {
                for (size_t i = 0; i < half; i++) {
                    const SMeta m = probe(files[i].name);
                    if (!same(m, expected[files[i].name]))
                        fail("a lookup of " + files[i].name + " while another shader compiled gave a different answer");
                }
                rounds++;
            }
        });
        compiler.join();
        looker.join();

        // every shader of the second half compiled and is looked up the same by both threads afterwards
        for (size_t i = half; i < files.size(); i++) {
            if (secondHalf[i - half] == nullptr) {
                fail("parseSloShader of " + files[i].name + " failed on the compiling thread");
                continue;
            }
            const SMeta reference = probe(files[i].name);
            if (!reference.found)
                fail("no cached metadata for " + files[i].name + " after its compile");
            SMeta other;
            std::thread t([&] { other = probe(files[i].name); });
            t.join();
            if (!same(reference, other))
                fail("two threads looked " + files[i].name + " up and got different answers");
        }
    }
#endif

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <compiled shipped shaders>\n", argv[0]);
        return 2;
    }
    const std::string dir = argv[1];

    orender_log_init(); // the engine's log initialises itself on its first use, which two threads must not race to do (its header says startup races are benign)
    if (globalArena.top == nullptr)
        globalArena.init();
    CContractServices inner;
    CLockedServices services(inner); // two threads load against it: its answers are serialised
    CShadingContext::setDefaultServices(&services);

    const std::vector<loadertest::SShaderFile> rslo = loadertest::listShaders(dir, ".rslo");
    if (rslo.empty()) {
        fprintf(stderr, "FAIL: no .rslo file in %s\n", dir.c_str());
        return 1;
    }
    rsloHalf(rslo);

#ifdef OPENRENDER_HAVE_LLVM
    sloHalf(loadertest::listShaders(dir, ".slo"));
#endif

    CShadingContext::setDefaultServices(nullptr);
    if (g_failures.load() != 0) {
        fprintf(stderr, "Loader_ConcurrentParse: %d failures\n", g_failures.load());
        return 1;
    }
    printf("Loader_ConcurrentParse: %zu .rslo, two threads, 100 loads each, equal descriptions\n", rslo.size());
    return 0;
}
