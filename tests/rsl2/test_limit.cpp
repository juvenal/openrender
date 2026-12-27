/**
 * tests/rsl2/test_limit.cpp
 *
 * Spec 044, Phase 9 (T121): the engine functions of a resizable array, white-box (the functions of src/libshader/shading/arrayOps.h that the interpreter and the
 * JIT's op_ra* entries share, one body each; contracts/runtime-ops.md sections 2 to 4, data-model.md "Array header"). One program, one mode per ctest entry:
 *
 *   limit      Rsl2_Limit        the header after each step (length, capacity, allocated with capacity <= allocated, items, lanes) and the limit:
 *                                the growth is min(4096, max(needed, 2 * capacity, 8)) (8, 16, ..., 4096); 4096 elements work; a push, a resize and a reserve to
 *                                4097 leave the header unchanged and report "over the limit of 4096" once each; a length below 0 or NaN reports "is not valid" and changes
 *                                nothing; resize(a, 0) empties the array and sets the capacity to 0 and the block serves the next growth; new elements read 0 at every lane
 *                                (also after a reset); `lanes` is the batch's numVertices at the first growth; a call with no point active changes nothing
 *   memory     Rsl2_Memory       10,000 batches of a shader that pushes 100 elements, empties the array and refills it, each inside a bracket of the thread memory
 *                                (what the engine does around an execution): the chain of pages and the position of the memory after the bracket are the same after the
 *                                first batch and after the last (nothing is kept between executions, and no batch grows the arena)
 *   leaf       Rsl2_array_leaf_rule  the rule for the leaves of a resizable array of structs (maintainer, 2026-12-22; data-model.md "Resizable aggregates"): two leaf
 *                                headers with `items` 3 (a member of three) and 1 (a member of one), both reset, then resized together to 2 elements: the first holds 6 items
 *                                and the second 2, both start at length 0, and a second resize to 3 grows both to the same element count with new elements reading 0
 *
 * The reports are counted through a diagnostic sink (the engine's message path); with no shading state the engine reports every offending call, so the
 * "once per shader and kind" rule is pinned by the renders of Rsl2_RuntimeErrors (the arrayErrors bits belong to a shader description).
 *
 * The API this program calls (T125, the Phase 9 proposal): in namespace libshader, arrayOps.h,
 *   struct SArrayHeader { void *data; int length; int capacity; int allocated; int items; int lanes; };    // at most 32 bytes
 *   struct SArrayEnv { CMemPage *&memory; int lanes; const CShadingState *state; };                         // the thread memory, numVertices, the shader's state (may be null)
 *   void arrayReset(SArrayHeader &h, int items, int n, const int *tags);
 *   void arrayResize(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env);
 *   void arrayReserve(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env);
 *   void arrayPush(SArrayHeader &h, const float *src, int srcStep, int comps, int n, const int *tags, const SArrayEnv &env);
 *   void arrayPop(float *dst, int dstStep, SArrayHeader &h, int comps, int n, const int *tags, const SArrayEnv &env);
 * and src/common/rslArrayLimits.h: `constexpr int kMaxResizableLength = 4096;`
 *
 * Red on the Phase 8 tree: arrayOps.h has no SArrayHeader and rslArrayLimits.h does not exist, so the program does not compile.
 *
 * Phase 10 (T139; the program built a second time with RSL2_LIMIT_JIT defined, as test_rsl2_limit_jit):
 *   memory-jit Rsl2_Memory_slo  the scenario of `memory`, driven only through the op_ra* entries the JIT's code calls (arrayOps.h; the signatures are declared below
 *                                and are the ones T141 implements): the same invariants, with the thread memory of a CShadingContext made active
 *                                (libshader::setActiveContext) as the engine does around an execution. A stride argument of 0 is a uniform operand: the header's
 *                                `lanes` is n when the array's stride is not 0, else 1. Red before T141: the functions are not defined, so the program does not link.
 */

#include "arrayOps.h"
#include "diagnostics.h"
#include "memory.h"
#include "rslArrayLimits.h"
#ifdef RSL2_LIMIT_JIT
#include "libshader/shading/activeContext.h"
#include "libshader/shading/shading.h"
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef RSL2_LIMIT_JIT
extern "C" {
void op_rareset(void *arr, const float *items, int n, const int *tags);
void op_raresize(void *arr, int arrStep, const float *length, int elem, int n, const int *tags);
void op_ralength(float *dst, int dstStep, const void *arr, int n, const int *tags);
void op_racapacity(float *dst, int dstStep, const void *arr, int n, const int *tags);
void op_rapushf(void *arr, int arrStep, const float *src, int srcStep, int n, const int *tags);
}
#endif

namespace {

    int failures = 0;

#define EXPECT(cond, ...)                                                   \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    class CCountingSink : public CDiagnosticSink {
        public:
            std::vector<std::string> messages;
            void report(EErrorCode, EDiagnosticSeverity, const char *message) override { messages.push_back(message); }
            size_t count(const char *text) const {
                size_t n = 0;
                for (const std::string &m : messages)
                    if (m.find(text) != std::string::npos)
                        ++n;
                return n;
            }
    };

    // the address rule of data-model.md: item k of element i at point p
    const float *itemAt(const libshader::SArrayHeader &h, int comps, int i, int k, int p) {
        return (const float *)h.data + (((size_t)i * h.items + k) * h.lanes + p) * comps;
    }

    void header(const libshader::SArrayHeader &h, int length, int capacity, int items, int lanes, const char *when) {
        EXPECT(h.length == length, "%s: length %d, want %d", when, h.length, length);
        EXPECT(h.capacity == capacity, "%s: capacity %d, want %d", when, h.capacity, capacity);
        EXPECT(h.capacity <= h.allocated, "%s: capacity %d over allocated %d", when, h.capacity, h.allocated);
        EXPECT(h.items == items, "%s: items %d, want %d", when, h.items, items);
        EXPECT(h.lanes == lanes, "%s: lanes %d, want %d", when, h.lanes, lanes);
    }

    void modeLimit() {
        static_assert(kMaxResizableLength == 4096, "M4: the limit of a resizable array");
        CMemPage *page = nullptr;
        memoryInit(page);
        CCountingSink sink;
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        const int lanes = 6; // numVertices: the derivative points included
        libshader::SArrayEnv env{page, lanes, nullptr};
        const int n = lanes;
        const int active[lanes] = {0, 1, 0, 0, 1, 0}; // tags as the engine takes them: 0 is an active point, anything else a passive one

        libshader::SArrayHeader h;
        memset(&h, 0, sizeof(h)); // what prepare() leaves
        EXPECT(sizeof(h) <= 32, "the header is %zu bytes", sizeof(h));
        header(h, 0, 0, 0, 0, "zeroed");
        libshader::arrayReset(h, 1, n, nullptr);
        header(h, 0, 0, 1, 0, "reset");

        // a call with no point active changes nothing
        const int none[lanes] = {1, 1, 1, 1, 1, 1};
        float v[lanes] = {1, 2, 3, 4, 5, 6};
        libshader::arrayPush(h, v, 1, 1, n, none, env);
        header(h, 0, 0, 1, 0, "push with no point active");

        // the first growth: capacity 8, lanes fixed; the points that are not active hold 0
        libshader::arrayPush(h, v, 1, 1, n, active, env);
        header(h, 1, 8, 1, lanes, "first push");
        for (int p = 0; p < lanes; ++p)
            EXPECT(*itemAt(h, 1, 0, 0, p) == (active[p] == 0 ? v[p] : 0.0f), "element 0 at point %d is %g", p, *itemAt(h, 1, 0, 0, p));

        // growth: 8, 16, 32, ..., 4096 (min(4096, max(needed, 2 * capacity, 8))); the used elements are kept
        std::vector<int> capacities = {h.capacity};
        for (int i = 1; i < kMaxResizableLength; ++i) {
            float one[lanes];
            for (int p = 0; p < lanes; ++p)
                one[p] = (float)(i + 1);
            libshader::arrayPush(h, one, 1, 1, n, nullptr, env);
            if (h.capacity != capacities.back())
                capacities.push_back(h.capacity);
        }
        const std::vector<int> wanted = {8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
        EXPECT(capacities == wanted, "the capacities seen while growing to 4096 are not 8, 16, ..., 4096 (%zu steps)", capacities.size());
        header(h, 4096, 4096, 1, lanes, "4096 elements");
        EXPECT(*itemAt(h, 1, 0, 0, 0) == 1.0f && *itemAt(h, 1, 1, 0, 3) == 2.0f && *itemAt(h, 1, 4095, 0, 5) == 4096.0f, "the elements kept by the growths");
        EXPECT(sink.messages.empty(), "%zu reports up to 4096 elements", sink.messages.size());

        // 4097: a push, a resize and a reserve leave the header as it was and report
        const libshader::SArrayHeader before = h;
        libshader::arrayPush(h, v, 1, 1, n, nullptr, env);
        EXPECT(memcmp(&before, &h, sizeof(h)) == 0, "push at 4096 changed the header");
        libshader::arrayResize(h, 4097.0f, 1, n, nullptr, env);
        EXPECT(memcmp(&before, &h, sizeof(h)) == 0, "resize to 4097 changed the header");
        libshader::arrayReserve(h, 4097.0f, 1, n, nullptr, env);
        EXPECT(memcmp(&before, &h, sizeof(h)) == 0, "reserve of 4097 changed the header");
        EXPECT(sink.count("over the limit of 4096") == 3, "%zu limit reports, want 3 (one per call)", sink.count("over the limit of 4096"));
        libshader::arrayResize(h, 4096.9f, 1, n, nullptr, env); // rounds down to 4096: allowed
        header(h, 4096, 4096, 1, lanes, "resize to 4096.9");
        EXPECT(sink.count("over the limit of 4096") == 3, "4096.9 reported a limit error");

        // a length below 0 or not a number: unchanged, "is not valid"
        const size_t bad0 = sink.count("is not valid");
        libshader::arrayResize(h, -1.0f, 1, n, nullptr, env);
        libshader::arrayResize(h, NAN, 1, n, nullptr, env);
        EXPECT(memcmp(&before, &h, sizeof(h)) == 0, "a bad length changed the header");
        EXPECT(sink.count("is not valid") == bad0 + 2, "%zu bad-length reports, want %zu", sink.count("is not valid"), bad0 + 2);

        // resize(a, 0): empty, capacity 0, the block serves the next growth (no new block)
        void *block = h.data;
        const int allocated = h.allocated;
        libshader::arrayResize(h, 0.0f, 1, n, nullptr, env);
        header(h, 0, 0, 1, lanes, "resize to 0");
        EXPECT(h.data == block && h.allocated == allocated, "resize(a, 0) gave the block back");
        libshader::arrayPush(h, v, 1, 1, n, nullptr, env);
        header(h, 1, 8, 1, lanes, "push after resize to 0");
        EXPECT(h.data == block, "the push after resize(a, 0) took a new block");
        EXPECT(*itemAt(h, 1, 0, 0, 4) == 5.0f, "element 0 at point 4");

        // zeroing: after a reset the next growth shows nothing an earlier pass left, at any lane
        libshader::arrayReset(h, 1, n, nullptr);
        libshader::arrayResize(h, 3.0f, 1, n, nullptr, env);
        for (int i = 0; i < 3; ++i)
            for (int p = 0; p < lanes; ++p)
                EXPECT(*itemAt(h, 1, i, 0, p) == 0.0f, "element %d at point %d reads %g after a reset and a resize", i, p, *itemAt(h, 1, i, 0, p));

        // a second header grows with the same environment and takes the same lanes
        libshader::SArrayHeader h2;
        memset(&h2, 0, sizeof(h2));
        libshader::arrayReset(h2, 1, n, nullptr);
        libshader::arrayPush(h2, v, 1, 1, n, nullptr, env);
        header(h2, 1, 8, 1, lanes, "second header");

        installThreadDiagnosticSink(previous);
        memoryTini(page);
    }

    void modeMemory() {
        CMemPage *page = nullptr;
        memoryInit(page);
        CCountingSink sink;
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        const int lanes = 4;
        auto pages = [&]() {
            int count = 0;
            for (CMemPage *p = page; p != nullptr; p = p->prev)
                ++count;
            for (CMemPage *p = page->next; p != nullptr; p = p->next)
                ++count;
            return count;
        };
        int pagesAfterFirst = 0;
        CMemPage *pageAfterFirst = nullptr;
        char *memoryAfterFirst = nullptr;
        int availableAfterFirst = 0;
        for (int batch = 0; batch < 10000 && failures == 0; ++batch) {
            TMemCheckpoint bracket;
            memSave(bracket, page);
            libshader::SArrayEnv env{page, lanes, nullptr};
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 1, lanes, nullptr);
            float v[lanes] = {1, 2, 3, 4};
            for (int i = 0; i < 100; ++i)
                libshader::arrayPush(h, v, 1, 1, lanes, nullptr, env);
            EXPECT(h.length == 100 && h.capacity == 128, "batch %d: length %d capacity %d", batch, h.length, h.capacity);
            libshader::arrayResize(h, 0.0f, 1, lanes, nullptr, env);
            for (int i = 0; i < 100; ++i)
                libshader::arrayPush(h, v, 1, 1, lanes, nullptr, env);
            EXPECT(h.length == 100 && h.capacity == 128, "batch %d after the refill: length %d capacity %d", batch, h.length, h.capacity);
            memRestore(bracket, page);
            if (batch == 0) {
                pagesAfterFirst = pages();
                pageAfterFirst = page;
                memoryAfterFirst = page->memory;
                availableAfterFirst = page->availableSize;
            }
            else {
                EXPECT(pages() == pagesAfterFirst, "batch %d: %d pages, %d after the first", batch, pages(), pagesAfterFirst);
                EXPECT(page == pageAfterFirst && page->memory == memoryAfterFirst && page->availableSize == availableAfterFirst, "batch %d: the arena did not return to where it began", batch);
            }
        }
        EXPECT(sink.messages.empty(), "%zu reports", sink.messages.size());
        installThreadDiagnosticSink(previous);
        memoryTini(page);
    }

#ifdef RSL2_LIMIT_JIT
    // modeMemory through the JIT's entries: one varying array of 4 lanes, 100 pushes, resize(a, 0), 100 pushes, in a bracket of the thread memory of an active context
    void modeMemoryJit() {
        CShadingContext context(0);
        libshader::setActiveContext(&context);
        CMemPage *&page = context.threadMemory;
        CCountingSink sink;
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        const int lanes = 4;
        const int arrayStep = 8; // a varying array's header slot: any step but 0
        auto pages = [&]() {
            int count = 0;
            for (CMemPage *p = page; p != nullptr; p = p->prev)
                ++count;
            for (CMemPage *p = page->next; p != nullptr; p = p->next)
                ++count;
            return count;
        };
        int pagesAfterFirst = 0;
        CMemPage *pageAfterFirst = nullptr;
        char *memoryAfterFirst = nullptr;
        int availableAfterFirst = 0;
        for (int batch = 0; batch < 10000 && failures == 0; ++batch) {
            TMemCheckpoint bracket;
            memSave(bracket, page);
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            const float one = 1.0f, zero = 0.0f;
            float v[lanes] = {1, 2, 3, 4};
            float length[lanes], capacity[lanes];
            op_rareset(&h, &one, lanes, nullptr);
            for (int i = 0; i < 100; ++i)
                op_rapushf(&h, arrayStep, v, 1, lanes, nullptr);
            op_ralength(length, 1, &h, lanes, nullptr);
            op_racapacity(capacity, 1, &h, lanes, nullptr);
            EXPECT(h.length == 100 && h.capacity == 128 && h.lanes == lanes, "batch %d: length %d capacity %d lanes %d", batch, h.length, h.capacity, h.lanes);
            EXPECT(length[0] == 100.0f && length[lanes - 1] == 100.0f && capacity[0] == 128.0f && capacity[lanes - 1] == 128.0f, "batch %d: ralength %g racapacity %g", batch, length[0], capacity[0]);
            op_raresize(&h, arrayStep, &zero, 1, lanes, nullptr);
            op_ralength(length, 1, &h, lanes, nullptr);
            EXPECT(h.length == 0 && length[0] == 0.0f, "batch %d: length %d after resize(a, 0)", batch, h.length);
            for (int i = 0; i < 100; ++i)
                op_rapushf(&h, arrayStep, v, 1, lanes, nullptr);
            EXPECT(h.length == 100 && h.capacity == 128, "batch %d after the refill: length %d capacity %d", batch, h.length, h.capacity);
            memRestore(bracket, page);
            if (batch == 0) {
                pagesAfterFirst = pages();
                pageAfterFirst = page;
                memoryAfterFirst = page->memory;
                availableAfterFirst = page->availableSize;
            }
            else {
                EXPECT(pages() == pagesAfterFirst, "batch %d: %d pages, %d after the first", batch, pages(), pagesAfterFirst);
                EXPECT(page == pageAfterFirst && page->memory == memoryAfterFirst && page->availableSize == availableAfterFirst, "batch %d: the arena did not return to where it began", batch);
            }
        }
        EXPECT(sink.messages.empty(), "%zu reports", sink.messages.size());
        installThreadDiagnosticSink(previous);
        libshader::setActiveContext(nullptr);
    }
#endif

    void modeLeaf() {
        CMemPage *page = nullptr;
        memoryInit(page);
        const int lanes = 3;
        libshader::SArrayEnv env{page, lanes, nullptr};
        libshader::SArrayHeader three, one;
        memset(&three, 0, sizeof(three));
        memset(&one, 0, sizeof(one));
        libshader::arrayReset(three, 3, lanes, nullptr); // a member of three
        libshader::arrayReset(one, 1, lanes, nullptr);   // a member of one
        header(three, 0, 0, 3, 0, "leaf of three, reset");
        header(one, 0, 0, 1, 0, "leaf of one, reset");
        EXPECT(three.length * three.items == 0 && one.length * one.items == 0, "the leaves do not start at length 0");

        // the aggregate resizes to 2: every leaf takes the same number of elements, and holds that many times its own fixed count in items
        libshader::arrayResize(three, 2.0f, 1, lanes, nullptr, env);
        libshader::arrayResize(one, 2.0f, 1, lanes, nullptr, env);
        EXPECT(three.length == 2 && one.length == 2, "lengths %d and %d, want 2 and 2 (the aggregate's)", three.length, one.length);
        EXPECT(three.length * three.items == 6, "the leaf of three holds %d items, want 6", three.length * three.items);
        EXPECT(one.length * one.items == 2, "the leaf of one holds %d items, want 2", one.length * one.items);
        EXPECT(three.items == 3 && one.items == 1, "items %d and %d", three.items, one.items);
        for (int i = 0; i < 2; ++i)
            for (int k = 0; k < 3; ++k)
                for (int p = 0; p < lanes; ++p)
                    EXPECT(*itemAt(three, 1, i, k, p) == 0.0f, "leaf of three, element %d item %d point %d reads %g", i, k, p, *itemAt(three, 1, i, k, p));

        // growing both to 3: the leaves stay in step, and the new elements read 0
        libshader::arrayResize(three, 3.0f, 1, lanes, nullptr, env);
        libshader::arrayResize(one, 3.0f, 1, lanes, nullptr, env);
        EXPECT(three.length == 3 && one.length == 3, "after the second resize: lengths %d and %d", three.length, one.length);
        EXPECT(three.length * three.items == 9 && one.length * one.items == 3, "after the second resize: %d and %d items", three.length * three.items, one.length * one.items);
        EXPECT(*itemAt(three, 1, 2, 2, 1) == 0.0f && *itemAt(one, 1, 2, 0, 2) == 0.0f, "a new element does not read 0");
        memoryTini(page);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <limit|memory|leaf|memory-jit>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "limit")
        modeLimit();
    else if (mode == "memory")
        modeMemory();
    else if (mode == "leaf")
        modeLeaf();
#ifdef RSL2_LIMIT_JIT
    else if (mode == "memory-jit")
        modeMemoryJit();
#endif
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("%s: ok\n", mode.c_str());
    return 0;
}
