// Spec 052 (tasks T038, engine change E3, FR-026, O-2): CArena::init() and tini() are reference counted and
// thread safe.
//
// The renderer, the RIB writer, the preview and the data viewer each pair one init() with one tini() around a
// session, and nothing else ever held the process-wide arena. The shading runtime library holds it for the life of a
// session, may be created and destroyed from several threads, and runs a session with no renderer at all; when a
// renderer session later opens inside a process that still holds the arena (O-11: serially, never at the same time as
// a library session) the arena must outlive that session's tini(). So:
//
//   - the first init() makes the arena, the last tini() frees it; the counts in between change nothing;
//   - a tini() with no init() before it is harmless, as it is today;
//   - the pair of every production caller leaves the arena empty (top == nullptr), alone and nested in another
//     holder's pair;
//   - two threads that do 1,000 init()/tini() pairs each against one arena never free a page while the other holds
//     a count, never initialise twice and end at zero.
//
// Local CArena objects are used throughout, so the process-wide globalArena is not touched; the pairs the production
// callers make are reproduced on one.
//
// Red on the starting tree, for a runtime reason (it compiles): init() is not counted, so "init twice, tini once"
// leaves no arena. The threaded part is run only after the single-thread checks pass: on the starting tree an
// uncounted init()/tini() from two threads is a double free, and the red run would then end in a crash instead of
// a report. The test was seen red and is registered unconditionally since E3.

#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

#include "common/memory.h"

namespace {

    int failures = 0;

#define CHECK(cond, ...)                                         \
    do {                                                         \
        if (!(cond)) {                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                        \
            fprintf(stderr, "\n");                               \
            failures++;                                          \
        }                                                        \
    } while (0)

    // Uses the arena the way a session does: a region with an allocation in it, closed again. One thread at a time: the
    // users of the arena take globalArenaMutex() (T043); init() and tini() are what this test runs from two threads.
    void useArena(CArena &arena) {
        if (arena.top == nullptr)
            return; // a broken arena was reported by the check before it; do not crash on it
        arenaBegin(arena);
        void *p = ralloc(256, arena);
        if (p != nullptr)
            memset(p, 0xA5, 256);
        arenaEnd(arena);
    }

    // The sequences the production callers make (renderer.cpp, ri.cpp, previewContext.cpp, dataLoad.cpp)
    struct SCaller {
            const char *name;
    };

    void singleThreadChecks() {
        // init twice, tini once: the arena is still there and usable; the second tini frees it
        {
            CArena arena;
            arena.init();
            arena.init();
            CHECK(arena.top != nullptr, "init() twice makes the arena");
            CMemPage *page = arena.top;
            arena.tini();
            CHECK(arena.top == page, "tini() after two init() calls leaves the arena as it was (top %p, was %p)", (void *)arena.top, (void *)page);
            if (arena.top != nullptr)
                useArena(arena);
            arena.tini();
            CHECK(arena.top == nullptr, "the second tini() frees the arena");
        }

        // a tini() with no init() before it is harmless, on a fresh arena and after the arena was freed
        {
            CArena arena;
            arena.tini();
            CHECK(arena.top == nullptr, "tini() on a fresh arena changes nothing");
            arena.init();
            arena.tini();
            CHECK(arena.top == nullptr, "a pair leaves the arena empty");
            arena.tini();
            CHECK(arena.top == nullptr, "a tini() after the last one changes nothing");
            arena.init();
            CHECK(arena.top != nullptr, "an arena that was freed can be made again");
            arena.tini();
            CHECK(arena.top == nullptr, "and freed again");
        }

        // the callers' pairs, one after the other: each leaves the arena empty
        {
            CArena arena;
            const SCaller callers[] = {{"the renderer (renderer.cpp: beginRenderer/endRenderer)"},
                                       {"the RIB writer (ri.cpp: RiBegin/RiEnd)"},
                                       {"the preview (previewContext.cpp)"},
                                       {"the data viewer (dataLoad.cpp)"}};
            for (const SCaller &c : callers) {
                arena.init();
                CHECK(arena.top != nullptr, "%s: init() makes the arena", c.name);
                if (arena.top != nullptr)
                    useArena(arena);
                arena.tini();
                CHECK(arena.top == nullptr, "%s: the pair leaves the arena empty", c.name);
            }
        }

        // the callers' pairs inside a holder's pair (a library session open, a renderer session opened and closed
        // inside it, O-11's serial case): the holder's arena survives the inner pair
        {
            CArena arena;
            arena.init(); // the library session
            CMemPage *page = arena.top;
            CHECK(page != nullptr, "the library's init() makes the arena");
            for (int i = 0; i < 4; i++) {
                arena.init(); // a renderer, RIB writer, preview or data viewer session
                CHECK(arena.top == page, "an inner init() keeps the holder's arena (round %d)", i);
                useArena(arena);
                arena.tini();
                CHECK(arena.top == page, "an inner pair leaves the holder's arena in place (round %d)", i);
            }
            useArena(arena);
            arena.tini(); // the library session ends
            CHECK(arena.top == nullptr, "the holder's tini() frees the arena");
        }

        // nesting deeper than two, unwound in order
        {
            CArena arena;
            for (int i = 0; i < 8; i++)
                arena.init();
            CMemPage *page = arena.top;
            for (int i = 0; i < 7; i++) {
                arena.tini();
                CHECK(arena.top == page, "tini() number %d of 8 keeps the arena", i + 1);
            }
            arena.tini();
            CHECK(arena.top == nullptr, "the eighth tini() frees it");
        }

        // two arenas have counts of their own
        {
            CArena a, b;
            a.init();
            b.init();
            a.init();
            a.tini();
            CHECK(a.top != nullptr && b.top != nullptr, "a count belongs to its arena");
            a.tini();
            CHECK(a.top == nullptr && b.top != nullptr, "freeing one arena leaves the other");
            b.tini();
            CHECK(b.top == nullptr, "and the other frees on its own tini()");
        }
    }

    // Two threads, 1,000 pairs each, against one arena that the main thread also holds: the main thread's count keeps
    // the total above zero for the whole run, so no page may be freed and the arena may never be initialised again
    void heldByMainThread() {
        CArena arena;
        arena.init();
        CMemPage *page = arena.top;
        CHECK(page != nullptr, "the main thread's init() makes the arena");
        if (page == nullptr)
            return;

        std::atomic<int> moved{0};
        std::atomic<int> missing{0};
        auto pairs = [&]() {
            for (int i = 0; i < 1000; i++) {
                arena.init();
                if (arena.top != page)
                    moved++;
                if (arena.top == nullptr)
                    missing++;
                arena.tini();
                if (arena.top != page)
                    moved++;
            }
        };
        std::thread t1(pairs), t2(pairs);
        t1.join();
        t2.join();
        CHECK(moved.load() == 0, "the page the main thread's count holds moved or was freed %d times while two threads paired", moved.load());
        CHECK(missing.load() == 0, "the arena was missing %d times while the main thread held a count", missing.load());
        CHECK(arena.top == page, "after 2,000 pairs the arena is the main thread's page");
        arena.tini();
        CHECK(arena.top == nullptr, "the main thread's tini() ends at zero and frees the arena");
    }

    // Two threads that meet at the first init(): only one makes the arena, both see it, and it is freed once, at the end
    void firstInitTogether() {
        for (int round = 0; round < 200; round++) {
            CArena arena;
            std::atomic<int> ready{0};
            std::atomic<int> go{0};
            CMemPage *seen[2] = {nullptr, nullptr};
            auto body = [&](int who) {
                ready++;
                while (go.load() == 0) {
                }
                arena.init();
                seen[who] = arena.top;
            };
            std::thread t1(body, 0), t2(body, 1);
            while (ready.load() < 2) {
            }
            go = 1;
            t1.join();
            t2.join();
            CHECK(seen[0] != nullptr && seen[0] == seen[1], "round %d: the two threads saw different arenas (%p, %p)", round, (void *)seen[0], (void *)seen[1]);
            arena.tini();
            CHECK(arena.top != nullptr, "round %d: one tini() of two init() calls kept the arena", round);
            arena.tini();
            CHECK(arena.top == nullptr, "round %d: the second tini() freed it", round);
            if (failures != 0)
                return; // one failing round is enough to say it
        }
    }

    // Two threads that pair and release with nobody else holding: the count reaches zero over and over, from either
    // thread, and the arena is made and freed without a crash, a leak of a page or a double free
    void pairsFromZero() {
        CArena arena;
        std::atomic<int> bad{0};
        auto pairs = [&]() {
            for (int i = 0; i < 1000; i++) {
                arena.init();
                if (arena.top == nullptr)
                    bad++;
                arena.tini();
            }
        };
        std::thread t1(pairs), t2(pairs);
        t1.join();
        t2.join();
        CHECK(bad.load() == 0, "an init() returned with no arena %d times", bad.load());
        CHECK(arena.top == nullptr, "after 2,000 pairs from zero the arena is empty");
    }

} // namespace

int main() {
    singleThreadChecks();
    if (failures != 0) {
        fprintf(stderr, "Common_ArenaRefcount: the single-thread checks failed, the threaded checks are not run\n");
        return 1;
    }
    heldByMainThread();
    firstInitTogether();
    pairsFromZero();
    if (failures != 0)
        return 1;
    printf("Common_ArenaRefcount: counted, thread safe\n");
    return 0;
}
