/**
 * tests/rsl2/test_detect.cpp
 *
 * Spec 044, Phase 3 (T039 to T049): Rsl2_Detect, the detection of RSL 2.0 constructs on preprocessed text (research R15, data-model.md "Detection result").
 * White-box: the program links the compiler's internal archive and calls rslcapi::detectRsl2 itself, on texts with `#line` markers (the form the
 * preprocessor gives the scan).
 *
 * The interface the test pins (api/detect.h, T045):
 *
 *   struct SRsl2Construct { std::string phrase, file; uint32_t line; int layer; int spec; };
 *       layer   1 for a layer-1 construct, 0 for a construct no layer of spec 044 builds
 *       spec    the number of the spec that adds the construct: 44 or 45
 *   struct SRsl2Detection {
 *       std::vector<SRsl2Construct> constructs;               every construct found, in source order (the scan goes on to the end)
 *       const SRsl2Construct *firstLayer1() const;            the first one with layer 1, or null
 *       const SRsl2Construct *firstUnsupported() const;       the one a compile of this build is refused for, or null: a construct of spec 045 outranks
 *                                                             a layer-1 construct whatever the order in the source (language.md section 1), and a
 *                                                             layer-1 construct is unsupported until its phase removes its row from the table of what
 *                                                             the build compiles (the table starts empty in this phase)
 *   };
 *   bool detectRsl2(const char *text, size_t size, const std::string &firstFile, SRsl2Detection &out);   true when constructs is not empty
 *
 * The phrases: "a struct definition", "a resizable array", "a resizable array of structs" (`S a[]` for a struct name seen before),
 * "an array with a computed length" (`T a[n]` where n is not one numeric literal), "a class shader", "a shader method" (the phrase of
 * today's detection, which Compiler_Detection pins) and "a private struct member" (the word `private` inside a struct body).
 *
 * Mutation (T050, mutation 3): the scan stops at the first construct. The rows with more than one construct go red.
 */

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "api/detect.h"

namespace {

    int failures = 0;

#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    struct SExpected {
            const char *phrase;
            const char *file;
            uint32_t line;
            int layer;
            int spec;
    };

    std::string describe(const rslcapi::SRsl2Detection &d) {
        std::string s;
        for (const rslcapi::SRsl2Construct &c : d.constructs)
            s += "[" + c.phrase + " @ " + c.file + ":" + std::to_string(c.line) + " layer " + std::to_string(c.layer) + " spec " + std::to_string(c.spec) + "] ";
        return s.empty() ? "[none]" : s;
    }

    bool same(const rslcapi::SRsl2Construct &c, const SExpected &e) {
        return c.phrase == e.phrase && c.file == e.file && c.line == e.line && c.layer == e.layer && c.spec == e.spec;
    }

    // `all`: every construct in order. `firstLayer1` and `unsupported`: the index into `all`, or -1 for none.
    void row(const char *name, const std::string &text, const std::vector<SExpected> &all, int firstLayer1, int unsupported) {
        rslcapi::SRsl2Detection d;
        const bool found = rslcapi::detectRsl2(text.data(), text.size(), "main.sl2", d);
        EXPECT_MSG(found == !all.empty(), "%s: detectRsl2 returned %d; found %s", name, (int)found, describe(d).c_str());
        EXPECT_MSG(d.constructs.size() == all.size(), "%s: %zu constructs, expected %zu: %s", name, d.constructs.size(), all.size(), describe(d).c_str());
        for (size_t i = 0; i < all.size() && i < d.constructs.size(); ++i)
            EXPECT_MSG(same(d.constructs[i], all[i]), "%s: construct %zu is %s, expected [%s @ %s:%u layer %d spec %d]", name, i, describe(d).c_str(), all[i].phrase, all[i].file, all[i].line, all[i].layer,
                       all[i].spec);
        const rslcapi::SRsl2Construct *l1 = d.firstLayer1();
        const rslcapi::SRsl2Construct *un = d.firstUnsupported();
        EXPECT_MSG((l1 == nullptr) == (firstLayer1 < 0), "%s: firstLayer1 %s", name, l1 != nullptr ? l1->phrase.c_str() : "null");
        EXPECT_MSG((un == nullptr) == (unsupported < 0), "%s: firstUnsupported %s", name, un != nullptr ? un->phrase.c_str() : "null");
        if (l1 != nullptr && firstLayer1 >= 0 && (size_t)firstLayer1 < all.size())
            EXPECT_MSG(same(*l1, all[(size_t)firstLayer1]), "%s: firstLayer1 is %s", name, l1->phrase.c_str());
        if (un != nullptr && unsupported >= 0 && (size_t)unsupported < all.size())
            EXPECT_MSG(same(*un, all[(size_t)unsupported]), "%s: firstUnsupported is %s at line %u", name, un->phrase.c_str(), un->line);
    }

    void testDetect() {
        // 1. A struct and a class in one source: the first layer-1 construct is the struct, the one the compile is refused for is the class
        row("struct then class", "#line 1 \"main.sl2\"\nstruct P { float x = 0; };\nclass pair()\n{\n}\n",
            {{"a struct definition", "main.sl2", 1, 1, 44}, {"a class shader", "main.sl2", 2, 0, 45}}, 0, 1);
        // 2. The class first: the same refusal, the same first layer-1 construct
        row("class then struct", "#line 1 \"main.sl2\"\nclass pair()\n{\n}\nstruct P { float x = 0; };\n",
            {{"a class shader", "main.sl2", 1, 0, 45}, {"a struct definition", "main.sl2", 4, 1, 44}}, 1, 0);
        // 3. Layer-1 constructs only: the scan goes past the first; nothing outranks it. A struct definition compiles since Phase 6 and a resizable array of a basic
        //    type since Phase 9, so nothing is refused here (the one refused was the resizable array, index 1, before Phase 9)
        row("struct then resizable", "#line 1 \"main.sl2\"\nstruct P { float x = 0; };\nsurface s()\n{\n    float a[];\n}\n",
            {{"a struct definition", "main.sl2", 1, 1, 44}, {"a resizable array", "main.sl2", 4, 1, 44}}, 0, -1);
        // 4. `S a[]` for a struct name seen before
        row("array of structs", "#line 1 \"main.sl2\"\nstruct S { float x = 0; };\nsurface s()\n{\n    S a[];\n}\n",
            {{"a struct definition", "main.sl2", 1, 1, 44}, {"a resizable array of structs", "main.sl2", 4, 1, 44}}, 0, -1);
        // 4b. `S a[]` where S is not a struct seen before is not that form (a plain identifier before `[`)
        row("a literal length", "#line 1 \"main.sl2\"\nsurface s()\n{\n    float a[3];\n}\n", {}, -1, -1);
        // 5. A local array whose length is not one numeric literal (RSL 1 allows only a literal; the rest is a hard error there today)
        row("computed length", "#line 1 \"main.sl2\"\nsurface s(float n)\n{\n    float a[n];\n    float b[n + 1];\n    float c[2 * 3];\n}\n",
            {{"an array with a computed length", "main.sl2", 3, 1, 44}, {"an array with a computed length", "main.sl2", 4, 1, 44}, {"an array with a computed length", "main.sl2", 5, 1, 44}}, 0, -1);
        // 5b. A literal length, a formal array and a literal-length array in a function are RSL 1
        row("literal length and formals", "#line 1 \"main.sl2\"\nvoid f(float a[], float b)\n{\n}\nsurface s()\n{\n    float a[3];\n    float c[16];\n}\n", {}, -1, -1);
        // 6. `private` inside a struct body, and a private method outside any struct
        row("private struct member", "#line 1 \"main.sl2\"\nstruct S\n{\n    private float m = 0;\n};\n",
            {{"a struct definition", "main.sl2", 1, 1, 44}, {"a private struct member", "main.sl2", 3, 0, 45}}, 0, 1);
        row("private method", "#line 1 \"main.sl2\"\nprivate float f(float x)\n{\n    return x;\n}\nsurface s() { Ci = 1; Oi = 1; }\n",
            {{"a shader method", "main.sl2", 1, 0, 45}}, -1, 0);
        // 7. The file and the line follow the #line markers, in an included header and after it
        row("files", "#line 1 \"main.sl2\"\nsurface s() { Ci = 1; Oi = 1; }\n#line 10 \"inc.h\"\nstruct H { float x = 0; };\n#line 5 \"main.sl2\"\nclass k()\n{\n}\n",
            {{"a struct definition", "inc.h", 10, 1, 44}, {"a class shader", "main.sl2", 5, 0, 45}}, 0, 1);
        // 8. Nothing is found in plain RSL 1
        row("plain RSL 1", "#line 1 \"main.sl2\"\nsurface s(float Kd = 0.5)\n{\n    float a[3] = {1, 2, 3};\n    Ci = Kd * a[1];\n    Oi = 1;\n}\n", {}, -1, -1);
    }

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc != 2 || std::string(argv[1]) != "detect") {
        fprintf(stderr, "usage: test_rsl2_detect detect\n");
        return 2;
    }
    testDetect();
    if (failures != 0) {
        fprintf(stderr, "test_rsl2_detect: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_rsl2_detect detect: ok\n");
    return 0;
}
