/**
 * tests/shading_contract/test_services_thread_scope.cpp
 *
 * ShadingServices_ThreadScope (spec 052, tasks T032, engine change E1, FR-026, US6).
 *
 * The shading engine reaches the renderer's services through one process-wide pointer
 * (CShadingContext::defaultServices(), the setter setDefaultServices()). The shading runtime library has no renderer
 * and runs several sessions at once, each with the host's own answers, so a thread must be able to install the
 * services of its session for the duration of a call without touching the process default or another thread's.
 * E1 adds one static member, CShadingContext::installThreadServices(CRendererServices *), over a thread_local pointer:
 *
 *   - it returns the thread's previous override (nullptr when there was none);
 *   - while an override is installed defaultServices() answers it on that thread, and newState(), getServices() and
 *     the load- and bind-time lookups (libshader::lookupVariable, lookupDSO, bindCoordinateSystem) all read
 *     defaultServices(), so they reach the override and nothing else;
 *   - installThreadServices(nullptr) removes the override: the process default is visible again on that thread;
 *   - another thread, and the thread that set the process default, never see an override that is not theirs.
 *
 * Two threads run together (they meet at a barrier twice, so each has installed before either looks), each with its
 * own services double, over a process default that is a third double. Every query is counted on the double that
 * answered it, so a lookup that reached the wrong double is a failure, not only a wrong pointer.
 *
 * Red on the starting tree: installThreadServices does not exist (a build failure); it was written first and
 * seen red, and is registered unconditionally since E1 landed.
 */
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>

#include "common/memory.h"
#include "include/logging.hpp"
#include "contract_services.h"
#include "contract_test.h"
#include "libshader/shading/serviceLookup.h"
#include "libshader/shading/shading.h"

namespace {

    // A reusable barrier for the two worker threads and the main thread (std::barrier is C++20 and not on every libc++)
    class CBarrier {
        public:
            explicit CBarrier(int n) : count(n), waiting(0), generation(0) {}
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
            int waiting;
            int generation;
    };

    // The RAII form a caller of E1 writes: install on construction, put back what was there on every exit
    class CScopedThreadServices {
        public:
            explicit CScopedThreadServices(CRendererServices *svc) : previous(CShadingContext::installThreadServices(svc)) {}
            ~CScopedThreadServices() { CShadingContext::installThreadServices(previous); }
            CScopedThreadServices(const CScopedThreadServices &) = delete;
            CScopedThreadServices &operator=(const CScopedThreadServices &) = delete;
            CRendererServices *previous;
    };

    constexpr int kRounds = 50;

    std::atomic<int> g_failures{0};
    std::mutex g_reportLock;

    // A failed expectation from a worker thread (CT_EXPECT is not thread safe: it bumps plain counters)
    void workerExpect(bool ok, const char *what, int line) {
        if (ok)
            return;
        std::lock_guard<std::mutex> lock(g_reportLock);
        fprintf(stderr, "FAIL: %s  (%s:%d)\n", what, __FILE__, line);
        ++g_failures;
    }
#define WORKER_EXPECT(expr) workerExpect((expr), #expr, __LINE__)

    // One worker: installs `own`, then queries through every route the engine uses
    // `nestedA` and `nestedB` are doubles this thread installs inside its own scope: made by the main thread, because a CContractServices
    // parses its variable table with the process-wide variable grammar, which is not meant to run on two threads at once
    void worker(CContractServices *own, CContractServices *processDefault, CBarrier *barrier, int threadIndex, CContractServices *nestedA, CContractServices *nestedB) {
        // before anything is installed this thread sees the process default
        WORKER_EXPECT(CShadingContext::defaultServices() == processDefault);

        CRendererServices *previous = CShadingContext::installThreadServices(own);
        WORKER_EXPECT(previous == nullptr); // this thread had no override
        barrier->arriveAndWait();           // both threads have installed before either looks

        WORKER_EXPECT(CShadingContext::defaultServices() == own);

        // a state and the context's getServices(): the override
        {
            CShadingContext context(threadIndex);
            WORKER_EXPECT(context.getServices() == own); // no state yet: the default, which is the override
            CShadingState *state = context.newState();
            WORKER_EXPECT(state != nullptr);
            WORKER_EXPECT(state != nullptr && state->services == own);
            context.updateState();
            WORKER_EXPECT(context.getServices() == own);
        }

        // the load- and bind-time lookups: each reaches this thread's double, kRounds times, and no other
        const int variablesBefore = own->count("retrieveVariable");
        const int dsoBefore = own->count("getDSO");
        const int matrixBefore = own->count("getMatrix");
        for (int i = 0; i < kRounds; i++) {
            CVariable *v = libshader::lookupVariable("Ci");
            WORKER_EXPECT(v != nullptr);
            libshader::lookupDSO("noSuchOperand", "f=f");
            const float *from = nullptr, *to = nullptr;
            ECoordinateSystem kind = COORDINATE_CUSTOM;
            libshader::bindCoordinateSystem("world", nullptr, from, to, kind);
            if (i % 10 == 0)
                barrier->arriveAndWait(); // keep the two threads interleaved while they query
        }
        WORKER_EXPECT(own->count("retrieveVariable") - variablesBefore == kRounds);
        WORKER_EXPECT(own->count("getDSO") - dsoBefore == kRounds);
        WORKER_EXPECT(own->count("getMatrix") - matrixBefore == kRounds);

        // nested install: the previous override comes back, then the process default with nullptr
        {
            CScopedThreadServices guard(nestedA);
            WORKER_EXPECT(guard.previous == own);
            WORKER_EXPECT(CShadingContext::defaultServices() == nestedA);
        }
        WORKER_EXPECT(CShadingContext::defaultServices() == own); // restored by the guard

        // an exception leaves the scope: the guard still puts the previous override back
        bool caught = false;
        try {
            CScopedThreadServices guard(nestedB);
            WORKER_EXPECT(CShadingContext::defaultServices() == nestedB);
            throw std::runtime_error("leave the scope");
        }
        catch (const std::runtime_error &) {
            caught = true;
        }
        WORKER_EXPECT(caught);
        WORKER_EXPECT(CShadingContext::defaultServices() == own);

        // nullptr removes the override on this thread: the process default again, and the call returns what it replaced
        WORKER_EXPECT(CShadingContext::installThreadServices(nullptr) == own);
        WORKER_EXPECT(CShadingContext::defaultServices() == processDefault);
        barrier->arriveAndWait(); // the main thread looks at the process default while no override is left
    }

} // namespace

int main() {
    orender_log_init(); // the engine's log initialises itself on its first use, which two threads must not race to do (its header says startup races are benign)
    if (globalArena.top == nullptr)
        globalArena.init();

    CContractServices processDefault, serviceA, serviceB;
    CContractServices nested[4]; // the doubles the workers install inside their scopes (see worker())

    // With no override defaultServices() is the process default (the setter), exactly as before E1
    CT_EXPECT(CShadingContext::defaultServices() == nullptr);
    CShadingContext::setDefaultServices(&processDefault);
    CT_EXPECT(CShadingContext::defaultServices() == &processDefault);

    // On this thread: install returns the previous override (none), the override wins, nullptr restores the default
    CT_EXPECT(CShadingContext::installThreadServices(&serviceA) == nullptr);
    CT_EXPECT(CShadingContext::defaultServices() == &serviceA);
    CT_EXPECT(CShadingContext::installThreadServices(&serviceB) == &serviceA);
    CT_EXPECT(CShadingContext::defaultServices() == &serviceB);
    CT_EXPECT(CShadingContext::installThreadServices(nullptr) == &serviceB);
    CT_EXPECT(CShadingContext::defaultServices() == &processDefault);
    CT_EXPECT(CShadingContext::installThreadServices(nullptr) == nullptr); // nothing to remove: harmless

    // Two threads, each its own double, against the process default and against each other
    CBarrier barrier(3); // two workers and this thread
    std::thread t1(worker, &serviceA, &processDefault, &barrier, 0, &nested[0], &nested[1]);
    std::thread t2(worker, &serviceB, &processDefault, &barrier, 1, &nested[2], &nested[3]);

    barrier.arriveAndWait(); // both workers have installed their override
    // this thread installed none: it sees the process default, whatever the workers installed
    CT_EXPECT(CShadingContext::defaultServices() == &processDefault);
    for (int i = 0; i < 5; i++)
        barrier.arriveAndWait(); // the workers' interleaving points (kRounds / 10)
    barrier.arriveAndWait();     // the workers removed their overrides
    CT_EXPECT(CShadingContext::defaultServices() == &processDefault);

    t1.join();
    t2.join();

    // the lookups of each thread reached its own double and nothing reached the other's or the process default's
    CT_EXPECT(serviceA.count("retrieveVariable") >= kRounds);
    CT_EXPECT(serviceB.count("retrieveVariable") >= kRounds);
    CT_EXPECT(processDefault.count("getDSO") == 0);
    CT_EXPECT(processDefault.count("getMatrix") == 0);
    CT_EXPECT(g_failures.load() == 0);

    CShadingContext::setDefaultServices(nullptr);
    CT_EXPECT(CShadingContext::defaultServices() == nullptr);

    return contract_test::finish() == 0 && g_failures.load() == 0 ? 0 : 1;
}
