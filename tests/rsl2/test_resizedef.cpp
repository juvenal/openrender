/**
 * tests/rsl2/test_resizedef.cpp
 *
 * Spec 044, Phase 11 (T146): Rsl2_array_resize_default, the engine function behind `raresizedef{f,v,m,s}` (contracts/runtime-ops.md section 1), white-box, in its own
 * program (it does not compile before T149, and test_limit.cpp must keep building). One body serves the interpreter and the JIT's op_raresizedef* entries, and it shares
 * the growth, the limit and the bad-length checks with arrayResize: a growth takes the block the same way, a length below 0 or NaN reports and changes nothing.
 *
 * The API this program calls (T149, the Phase 11 proposal): in namespace libshader, arrayOps.h,
 *   void arrayResizeDefault(SArrayHeader &h, float length, const float *def, int comps, int n, const int *tags, const SArrayEnv &env);
 * `def` holds `h.items` items of `comps` floats each (the leaf's default: one value, or the member array's default list), the same for every point; every NEW element
 * takes it at EVERY lane, a point that is not active included (a point that becomes active later reads the default too); the existing elements are kept; a shrink then
 * a growth gives the default again, never the old value; resize to 0 empties the array and sets the capacity to 0 as arrayResize does.
 *
 * Checks:
 *   items 1, comps 1   a leaf of one float: resize to 3 gives the default at the six lanes of three elements, active and passive alike
 *   items 3, comps 1   a member array of three: each element takes the three defaults, in item order
 *   items 1, comps 3   a color leaf: the three components of the default at every lane
 *   items 2, strings   the strings of the default (two pointers, one is the empty string): the new elements hold them, and a plain arrayResize of the same leaf gives ""
 *   keep and regrow    an element written after the first resize keeps its value when the array grows (also across the block's reallocation at the ninth element),
 *                      reads the default again after resize(a, 0) and a regrowth, and after a shrink and a regrowth
 *   report             a length of -1 or NaN reports "is not valid" and changes nothing; a length of 4097 reports "over the limit of 4096" and changes nothing
 *   no active point    nothing changes
 *
 * Red on the Phase 10 tree: arrayOps.h has no arrayResizeDefault, so the program does not compile.
 */

#include "arrayOps.h"
#include "diagnostics.h"
#include "memory.h"
#include "rslArrayLimits.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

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

    const float *itemAt(const libshader::SArrayHeader &h, int comps, int i, int k, int p) {
        return (const float *)h.data + (((size_t)i * h.items + k) * h.lanes + p) * comps;
    }

    constexpr int kLanes = 6;
    const int kSomeActive[kLanes] = {0, 1, 0, 0, 1, 0}; // 0 is an active point, anything else a passive one

    // every item of element `i` at every lane holds def[k * comps + c]
    void expectDefaults(const libshader::SArrayHeader &h, int comps, int i, const float *def, const char *when) {
        for (int k = 0; k < h.items; ++k)
            for (int p = 0; p < h.lanes; ++p)
                for (int c = 0; c < comps; ++c)
                    EXPECT(itemAt(h, comps, i, k, p)[c] == def[k * comps + c], "%s: element %d item %d lane %d component %d is %g, want %g", when, i, k, p, c,
                           itemAt(h, comps, i, k, p)[c], def[k * comps + c]);
    }

    void modeResizeDefault() {
        CMemPage *page = nullptr;
        memoryInit(page);
        CCountingSink sink;
        CDiagnosticSink *previous = installThreadDiagnosticSink(&sink);
        libshader::SArrayEnv env{page, kLanes, nullptr};
        const int n = kLanes;

        // items 1, comps 1: one float leaf with the default 7, resized with only two of six points active
        {
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 1, n, nullptr);
            const float def[1] = {7};
            libshader::arrayResizeDefault(h, 3, def, 1, n, kSomeActive, env);
            EXPECT(h.length == 3 && h.items == 1 && h.lanes == kLanes, "length %d items %d lanes %d", h.length, h.items, h.lanes);
            for (int i = 0; i < 3; ++i)
                expectDefaults(h, 1, i, def, "items 1");

            // keep and regrow: element 1 is written at lane 2, the array grows past the first block (capacity 8) and keeps it
            ((float *)h.data)[(1 * h.items + 0) * h.lanes + 2] = 42;
            const float def2[1] = {7};
            libshader::arrayResizeDefault(h, 12, def2, 1, n, kSomeActive, env);
            EXPECT(h.length == 12 && h.capacity <= h.allocated, "length %d capacity %d allocated %d", h.length, h.capacity, h.allocated);
            EXPECT(*itemAt(h, 1, 1, 0, 2) == 42, "the written item is %g after the growth", *itemAt(h, 1, 1, 0, 2));
            EXPECT(*itemAt(h, 1, 0, 0, 2) == 7 && *itemAt(h, 1, 1, 0, 3) == 7, "kept elements changed");
            for (int i = 3; i < 12; ++i)
                expectDefaults(h, 1, i, def, "after the growth");

            // a shrink and a regrowth: the elements that came back read the default again, not what was there
            ((float *)h.data)[(5 * h.items + 0) * h.lanes + 4] = 99;
            libshader::arrayResizeDefault(h, 2, def, 1, n, kSomeActive, env);
            EXPECT(h.length == 2, "length %d after the shrink", h.length);
            libshader::arrayResizeDefault(h, 8, def, 1, n, kSomeActive, env);
            EXPECT(*itemAt(h, 1, 1, 0, 2) == 42, "element 1 changed by the shrink and regrowth");
            for (int i = 2; i < 8; ++i)
                expectDefaults(h, 1, i, def, "regrown");

            // resize(a, 0) empties the array and sets the capacity to 0; the regrowth gives the default
            libshader::arrayResizeDefault(h, 0, def, 1, n, kSomeActive, env);
            EXPECT(h.length == 0 && h.capacity == 0, "length %d capacity %d after resize 0", h.length, h.capacity);
            libshader::arrayResizeDefault(h, 2, def, 1, n, kSomeActive, env);
            for (int i = 0; i < 2; ++i)
                expectDefaults(h, 1, i, def, "refilled after 0");
        }

        // items 3, comps 1: a member array of three {1, 2, 3}
        {
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 3, n, nullptr);
            const float def[3] = {1, 2, 3};
            libshader::arrayResizeDefault(h, 2, def, 1, n, kSomeActive, env);
            EXPECT(h.length == 2 && h.items == 3, "length %d items %d", h.length, h.items);
            for (int i = 0; i < 2; ++i)
                expectDefaults(h, 1, i, def, "items 3");
        }

        // items 1, comps 3: a color leaf (1, 2, 3)
        {
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 1, n, nullptr);
            const float def[3] = {1, 2, 3};
            libshader::arrayResizeDefault(h, 2, def, 3, n, kSomeActive, env);
            for (int i = 0; i < 2; ++i)
                expectDefaults(h, 3, i, def, "comps 3");
        }

        // strings: two pointers per element (items 2); the default holds "red" and ""; arrayResize of the same leaf gives "" at every lane
        {
            static const char kRed[] = "red";
            static const char kEmpty[] = "";
            const char *defPointers[2] = {kRed, kEmpty};
            libshader::SArrayEnv senv{page, kLanes, nullptr, true};
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 2, n, nullptr);
            libshader::arrayResizeDefault(h, 2, (const float *)defPointers, libshader::kStringComps, n, kSomeActive, senv);
            EXPECT(h.length == 2, "length %d", h.length);
            for (int i = 0; i < 2; ++i)
                for (int p = 0; p < h.lanes; ++p) {
                    const char *first = *(const char *const *)itemAt(h, libshader::kStringComps, i, 0, p);
                    const char *second = *(const char *const *)itemAt(h, libshader::kStringComps, i, 1, p);
                    EXPECT(first != nullptr && strcmp(first, "red") == 0, "element %d item 0 lane %d is '%s'", i, p, first == nullptr ? "(null)" : first);
                    EXPECT(second != nullptr && second[0] == '\0', "element %d item 1 lane %d is not the empty string", i, p);
                }
            libshader::arrayResize(h, 3, libshader::kStringComps, n, kSomeActive, senv);
            for (int k = 0; k < 2; ++k) {
                const char *plain = *(const char *const *)itemAt(h, libshader::kStringComps, 2, k, 0);
                EXPECT(plain != nullptr && plain[0] == '\0', "arrayResize of a string leaf gives '%s' for item %d", plain == nullptr ? "(null)" : plain, k);
            }
        }

        // reports: nothing changes, and the messages are arrayResize's
        {
            libshader::SArrayHeader h;
            memset(&h, 0, sizeof(h));
            libshader::arrayReset(h, 1, n, nullptr);
            const float def[1] = {7};
            libshader::arrayResizeDefault(h, 2, def, 1, n, kSomeActive, env);
            const size_t before = sink.messages.size();
            libshader::arrayResizeDefault(h, -1, def, 1, n, kSomeActive, env);
            libshader::arrayResizeDefault(h, NAN, def, 1, n, kSomeActive, env);
            EXPECT(sink.count("is not valid") >= 2 && h.length == 2, "bad length: %zu reports, length %d", sink.count("is not valid"), h.length);
            libshader::arrayResizeDefault(h, 4097, def, 1, n, kSomeActive, env);
            EXPECT(sink.count("over the limit of 4096") >= 1 && h.length == 2, "over the limit: %zu reports, length %d", sink.count("over the limit of 4096"), h.length);
            EXPECT(sink.messages.size() > before, "no report at all");
            // 4096 elements work
            libshader::arrayResizeDefault(h, 4096, def, 1, n, kSomeActive, env);
            EXPECT(h.length == 4096, "length %d", h.length);
            expectDefaults(h, 1, 4095, def, "the last element at the limit");

            // no point active: nothing changes
            const int none[kLanes] = {1, 1, 1, 1, 1, 1};
            libshader::arrayResizeDefault(h, 5, def, 1, n, none, env);
            EXPECT(h.length == 4096, "length %d after a call with no point active", h.length);
        }

        installThreadDiagnosticSink(previous);
    }

} // namespace

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    modeResizeDefault();
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("resizedef: ok\n");
    return 0;
}
