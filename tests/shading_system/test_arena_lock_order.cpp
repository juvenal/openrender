/**
 * tests/shading_system/test_arena_lock_order.cpp
 *
 * Common_ArenaLockOrder (spec 052, tasks T039, engine change E3, FR-026, O-2).
 *
 * The process-wide scratch arena (globalArena) has three users that run on the shading library's threads and, since there
 * is no renderer, are protected by nothing else: the .rslo parse (both passes allocate from it), ShadingSystem::bind's
 * bind-time init (step 7: arenaBegin, initialise(), arenaEnd) and Texturing's synthesis of an unbaked image. E3 puts one
 * lock under them, globalArenaMutex() (one definer, libRIBCommon), taken through an RAII guard and never held while taking
 * another lock. This test drives all three from two threads at once and checks, through the test seam E3 adds to
 * memory.{h,cpp} (null in production), that
 *
 *   - each of the three runs with the arena lock held by its own thread (the seam sees an acquire by that thread between
 *     the operation's begin and end);
 *   - the two threads never hold the lock at once (every acquire finds it free, every release comes from the holder);
 *   - every run completes (no deadlock: the test has a watchdog), with the parse's results, the bound instance and the
 *     texture lookup all sound.
 *
 * The seam this test fixes (T042 implements it, in src/common/memory.{h,cpp}):
 *
 *     class CArenaLockGuard {                      // RAII over globalArenaMutex(): locks in the constructor, unlocks in the destructor
 *         public: CArenaLockGuard(); ~CArenaLockGuard(); // not copyable
 *     };
 *     void setArenaLockObserver(void (*observer)(bool acquired, std::thread::id thread));   // nullptr (the default) = no observation
 *
 * The three users take their lock through CArenaLockGuard (the guard the task text calls "an RAII guard"), and the
 * observer is called with the lock held: `acquired` true right after the mutex was taken, false right before it is
 * released. The seam sees only the arena lock, so lock ORDER is not asserted here: it is the ThreadSanitizer run's job
 * (its deadlock detector reports an inversion), and this test is one of the programs that run covers.
 *
 * Red on the starting tree: there is no arena lock and no seam (a build failure). Registered behind
 * OPENRENDER_052_RED_TESTS until E3 lands.
 *
 *   argv[1] the directory of the compiled shipped shaders (build/shaders), argv[2] tests/unit/image_input/fixtures
 */
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "common/memory.h"
#include "include/logging.hpp"
#include "common/os.h"
#include "locked_services.h"
#include "ri/texture/textureResolver.h"
#include "ri/texture/textureSystem.h"
#include "test_backend.h"

using namespace sstest;

// The .rslo loader of libshader_shading (rslo.y)
CShader *parseShader(const char *shaderName, const char *name);

namespace {

    // ---- the observer: one global log, ordered by its own mutex ----------------------------------------------------
    struct SEvent {
            enum Kind { Acquire, Release, Begin, End } kind;
            std::thread::id thread;
            std::string operation; // Begin/End: which of the three
    };

    std::mutex g_logLock;
    std::vector<SEvent> g_log;

    void observe(bool acquired, std::thread::id who) {
        std::lock_guard<std::mutex> guard(g_logLock);
        g_log.push_back({acquired ? SEvent::Acquire : SEvent::Release, who, ""});
    }

    void mark(SEvent::Kind kind, const std::string &operation) {
        std::lock_guard<std::mutex> guard(g_logLock);
        g_log.push_back({kind, std::this_thread::get_id(), operation});
    }

    class CFixtureResolver : public CTextureFileResolver {
        public:
            explicit CFixtureResolver(std::string dir) : dir_(std::move(dir)) {}
            int locate(char *result, const char *name) const override {
                const std::string path = dir_ + "/" + name;
                if (!osFileExists(path.c_str()))
                    return FALSE;
                snprintf(result, OS_MAX_PATH_LENGTH, "%s", path.c_str());
                return TRUE;
            }

        private:
            std::string dir_;
    };

    // Held for the lookup and the teardown of a texture system: they update the engine's global statistics counters (see opSynthesis)
    std::mutex &textureStatsLock() {
        static std::mutex m;
        return m;
    }

    std::atomic<int> g_completed{0};
    std::atomic<int> g_failed{0};

    void failed(const char *what) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++g_failed;
    }

    // The three operations. Each marks its own begin and end in the log.
    void opParse(const std::string &shaderDir) {
        mark(SEvent::Begin, "parse");
        CShader *shader = parseShader("plastic", (shaderDir + "/plastic.rslo").c_str());
        mark(SEvent::End, "parse");
        if (shader == nullptr)
            failed("parseShader(plastic) returned nullptr");
        else
            delete shader;
    }

    void opBind(int index) {
        // each thread has a ShadingSystem and attributes of its own, so neither the cache lock nor a reference count orders the two
        // threads; the bind's step 7 is the user. The attributes and the transform are left to process exit, as the harness does.
        CAttributes *attributes = new CAttributes();
        CXform *xform = new CXform();
        xform->attach();
        ShadingSystem system;
        CMapResolver resolver;
        const std::string name = "lockorder" + std::to_string(index);
        resolver.add(name, "tst", writeTstShader(name, "surface", 0.1f, 0.2f, 0.3f));
        CRecordingHost host;
        mark(SEvent::Begin, "bind");
        CShaderInstance *instance = system.bind({name.c_str(), SL_SURFACE, "tst", nullptr, &resolver}, attributes, xform, host);
        mark(SEvent::End, "bind");
        if (instance == nullptr)
            failed("bind returned nullptr");
        else
            instance->detach();
    }

    void opSynthesis(const std::string &imageDir) {
        CFixtureResolver resolver(imageDir);
        CTextureSystemSettings settings = {};
        settings.numThreads = 1;
        settings.maxMemory = 16 * 1024 * 1024;
        settings.resolver = &resolver;
        settings.diskCacheEnabled = false;
        static const matrix kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        memcpy(settings.toWorld, kIdentity, sizeof(matrix));
        CTextureSystem *system = createTextureSystem(settings);
        if (system == nullptr) {
            failed("createTextureSystem returned nullptr");
            return;
        }
        mark(SEvent::Begin, "synthesis");
        // the first lookup of an unbaked PNG synthesises its pyramid, in the arena
        TextureHandle *handle = system->handle("tiny_rgb8.png", ETextureKind::Texture);
        float rgb[3] = {-1, -1, -1};
        if (handle != nullptr) {
            TextureOpt opt = {};
            opt.filter = RiBoxFilter;
            opt.fill = 0;
            opt.samples = 1;
            opt.traceSamples = 1;
            opt.stream = {openrender::sampling::Backend::Sobol, {0, 0}, 0};
            // The lookup and the teardown of a texture update the engine's global statistics counters with plain stores (a documented, benign
            // race between render threads), which says nothing about the arena lock: the two threads do them one at a time, so that a
            // ThreadSanitizer run of this test reports the arena lock and nothing else. The synthesis (the handle above) is not serialised: it
            // is what the lock is for.
            std::lock_guard<std::mutex> guard(textureStatsLock());
            system->texturePoint(handle, opt, system->perthread(0), 0.5f, 0.5f, rgb);
        }
        mark(SEvent::End, "synthesis");
        if (handle == nullptr)
            failed("the texture handle is null");
        else if (rgb[0] < 0)
            failed("the texture lookup wrote nothing");
        std::lock_guard<std::mutex> guard(textureStatsLock());
        delete system;
    }

    // A reusable barrier for two threads
    class CBarrier {
        public:
            void arriveAndWait() {
                std::unique_lock<std::mutex> lock(m);
                const int gen = generation;
                if (++waiting == 2) {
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
            int waiting = 0;
            int generation = 0;
    };

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <compiled shipped shaders> <image_input fixtures>\n", argv[0]);
        return 2;
    }
    const std::string shaderDir = argv[1];
    const std::string imageDir = argv[2];

    orender_log_init(); // the engine's log initialises itself on its first use, which two threads must not race to do (its header says startup races are benign)
    CContractServices inner;
    CHarness h(inner, 4); // builds the context and installs the double; the locked wrapper replaces it as the default for the threads
    CLockedServices svc(inner);
    CShadingContext::setDefaultServices(&svc);
    CTstBackend backend("tst");
    registerShaderBackend(&backend, 5);
    tstLog().reset();

    setArenaLockObserver(&observe);

    constexpr int kRounds = 6;
    CBarrier barrier;
    auto worker = [&](int index) {
        for (int round = 0; round < kRounds; round++) {
            barrier.arriveAndWait(); // the two threads start each operation together, to make them overlap
            opParse(shaderDir);
            barrier.arriveAndWait();
            opBind(index * 100 + round);
            barrier.arriveAndWait();
            opSynthesis(imageDir);
            ++g_completed;
        }
    };

    std::thread t0(worker, 0), t1(worker, 1);

    // watchdog: a deadlock must end the test, not hang it (ctest's own timeout would say less)
    std::atomic<bool> done{false};
    std::thread watchdog([&] {
        for (int i = 0; i < 600 && !done.load(); i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (!done.load()) {
            fprintf(stderr, "FAIL: no progress in 60 s: a deadlock between the arena lock and another lock\n");
            fflush(stderr);
            _exit(3);
        }
    });

    t0.join();
    t1.join();
    done = true;
    watchdog.join();
    setArenaLockObserver(nullptr);

    int failures = g_failed.load();
    auto fail = [&](const std::string &what) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++failures;
    };

    if (g_completed.load() != 2 * kRounds)
        fail("only " + std::to_string(g_completed.load()) + " of " + std::to_string(2 * kRounds) + " rounds completed");

    // Replay the log: the lock is held by one thread at a time, released by its holder, and every operation of a thread
    // contains an acquire by that thread
    std::lock_guard<std::mutex> guard(g_logLock);
    std::thread::id holder;
    bool held = false;
    int acquires = 0;
    std::map<std::thread::id, std::pair<std::string, int>> open; // thread -> (operation, acquires seen since Begin)
    std::map<std::string, int> operationsSeen;
    for (const SEvent &e : g_log) {
        switch (e.kind) {
        case SEvent::Acquire:
            ++acquires;
            if (held)
                fail("the arena lock was acquired while it was held (two holders at once)");
            held = true;
            holder = e.thread;
            if (open.count(e.thread) != 0)
                open[e.thread].second++;
            break;
        case SEvent::Release:
            if (!held)
                fail("the arena lock was released while it was not held");
            else if (holder != e.thread)
                fail("the arena lock was released by a thread that was not its holder");
            held = false;
            break;
        case SEvent::Begin:
            open[e.thread] = {e.operation, 0};
            break;
        case SEvent::End: {
            auto it = open.find(e.thread);
            if (it == open.end() || it->second.first != e.operation) {
                fail("an operation ended that had not begun on its thread");
            }
            else {
                if (it->second.second == 0)
                    fail("the " + e.operation + " ran with no acquire of the arena lock by its own thread");
                operationsSeen[e.operation]++;
                open.erase(it);
            }
            break;
        }
        }
    }
    if (held)
        fail("the arena lock was still held at the end");
    for (const char *op : {"parse", "bind", "synthesis"})
        if (operationsSeen[op] != 2 * kRounds)
            fail(std::string("the ") + op + " ran " + std::to_string(operationsSeen[op]) + " times, expected " + std::to_string(2 * kRounds));
    if (acquires == 0)
        fail("the seam saw no acquire at all");

    unregisterShaderBackend("tst");
    if (failures != 0)
        return 1;
    printf("Common_ArenaLockOrder: %d acquires, parse, bind and synthesis each ran %d times from two threads under the arena lock\n", acquires, 2 * kRounds);
    return 0;
}
