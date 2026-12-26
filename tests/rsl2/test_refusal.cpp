/**
 * tests/rsl2/test_refusal.cpp
 *
 * Spec 044, Phase 3 (T039 to T049): Rsl2_Refusal_Text and Rsl2_Capabilities, through the public interface (RSLCompile.h) only.
 *
 *   refusal        the texts of contracts/diagnostics.md section 1 (and the interim row of section 4), with the file and the line a `#line` marker gives:
 *                  status UNSUPPORTED, one record of category `language`, severity error, no object, under `auto` and under `-std=rsl2`;
 *                    class shader       not supported by this library version yet: a class shader (planned for spec 045)
 *                    method             not supported by this library version yet: a shader method (planned for spec 045)
 *                    private member     not supported by this library version yet: a private struct member (planned for spec 045)
 *                    resizable array of structs   not supported by this library version yet: a resizable array of structs (planned for spec 044)
 *                  (Phase 6 removed the row of the struct definition: a source with only a struct compiles, checked below; Phase 9 replaced the row of a resizable
 *                  array of basic type, which compiles to .rslo since then, by the row of structs, which stays refused until Phase 11)
 *                  a source with a struct and a class is refused for the class; `-std=rsl1` on a struct source is an ordinary parse error (no
 *                  language record); `-std=rsl2` on an RSL 1 source compiles
 *   capabilities   Compiler API 1.1.0: OrRslcCapabilities has rsl2Layers, which reads 0 in this phase (bit 0, structs and resizable arrays, is set in
 *                  Phase 11); compilableLanguages still has RSL1 only; an older caller's smaller structSize still works and no byte past it is written
 *
 * Red on the tree before T045, T047 and T048: the refusal says "RSL 2.0 not supported by this library version", the forced level is refused, and
 * rsl2Layers does not exist (tested with a requires expression, so the program compiles and the missing field is a named failure).
 */

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "RSLCompile.hpp"
#include "compile_support.h"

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

    // ---- refusal ----------------------------------------------------------------------------------------------------------------------

    struct SRow {
            const char *name;
            std::string source;
            const char *construct; // the text after "not supported by this library version yet: "
            uint32_t line;
    };

    const char *const kFile = "fx.sl2";

    void testRefusal() {
        const std::string mark = "#line 20 \"fx.sl2\"\n";
        const std::string tail = "surface fx() { Ci = 1; Oi = 1; }\n";
        const SRow rows[] = {
            {"class shader", mark + "class pair()\n{\n}\n", "a class shader (planned for spec 045)", 20},
            {"method", mark + "public float scale(float x) { return 2 * x; }\nsurface fx() { Ci = scale(1); Oi = 1; }\n", "a shader method (planned for spec 045)", 20},
            {"private member", mark + "struct S\n{\n    private float m = 0;\n};\n" + tail, "a private struct member (planned for spec 045)", 22},
            {"resizable array of structs", mark + "struct S { float x = 1; };\nsurface fx()\n{\n    S a[];\n    Ci = 1;\n    Oi = 1;\n}\n", "a resizable array of structs (planned for spec 044)", 23},
            {"struct and class", mark + "struct P { float x = 0; };\nclass pair()\n{\n}\n", "a class shader (planned for spec 045)", 21},
            {"class and struct", mark + "class pair()\n{\n}\nstruct P { float x = 0; };\n", "a class shader (planned for spec 045)", 20},
        };
        for (const SRow &r : rows) {
            for (OrRslcLanguage language : {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2}) {
                const rsl2c::SOutcome out = rsl2c::compileSource(r.source, language, OR_RSLC_FORMAT_RSLO, "main.sl2");
                const std::string expected = std::string("not supported by this library version yet: ") + r.construct;
                EXPECT_MSG(out.status == OR_STATUS_UNSUPPORTED && !out.haveObject, "%s (language %d): status %d, object %d", r.name, (int)language, (int)out.status, (int)out.haveObject);
                size_t languageRecords = 0;
                for (const rsl2c::SRecord &rec : out.records) {
                    if (rec.category != OR_RSLC_CATEGORY_LANGUAGE)
                        continue;
                    ++languageRecords;
                    EXPECT_MSG(rec.severity == OR_RSLC_SEVERITY_ERROR, "%s: severity %d", r.name, (int)rec.severity);
                    EXPECT_MSG(rec.message == expected, "%s (language %d): message \"%s\", expected \"%s\"", r.name, (int)language, rec.message.c_str(), expected.c_str());
                    EXPECT_MSG(rec.line == r.line, "%s (language %d): line %u, expected %u", r.name, (int)language, rec.line, r.line);
                    EXPECT_MSG(rec.sourceName == kFile, "%s: file \"%s\"", r.name, rec.sourceName.c_str());
                    const std::string text = std::string(kFile) + "(" + std::to_string(r.line) + ") Error: " + expected;
                    EXPECT_MSG(rec.text == text, "%s: text \"%s\", expected \"%s\"", r.name, rec.text.c_str(), text.c_str());
                }
                EXPECT_MSG(languageRecords == 1, "%s (language %d): %zu language records", r.name, (int)language, languageRecords);
            }
        }
        // A struct source compiles since Phase 6 (it was refused with "a struct definition (planned for spec 044)" before): to an object, no language record
        for (OrRslcLanguage language : {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2}) {
            const rsl2c::SOutcome out = rsl2c::compileSource(mark + "struct P { float x = 0; };\n" + tail, language, OR_RSLC_FORMAT_RSLO, "main.sl2");
            EXPECT_MSG(out.status == OR_STATUS_OK && out.haveObject, "a struct source (language %d): status %d, object %d", (int)language, (int)out.status, (int)out.haveObject);
            for (const rsl2c::SRecord &rec : out.records)
                EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "a struct source gave a language record: %s", rec.text.c_str());
        }
        // A resizable array of a basic type compiles since Phase 9 (it was refused with "a resizable array (planned for spec 044)" before): to an object, no language record
        for (OrRslcLanguage language : {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2}) {
            const rsl2c::SOutcome out = rsl2c::compileSource(mark + "surface fx()\n{\n    float a[];\n    Ci = 1;\n    Oi = 1;\n}\n", language, OR_RSLC_FORMAT_RSLO, "main.sl2");
            EXPECT_MSG(out.status == OR_STATUS_OK && out.haveObject, "a resizable array (language %d): status %d, object %d", (int)language, (int)out.status, (int)out.haveObject);
            for (const rsl2c::SRecord &rec : out.records)
                EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "a resizable array gave a language record: %s", rec.text.c_str());
        }
        // -std=rsl1 on a struct source: an ordinary parse error, no language record
        {
            const rsl2c::SOutcome out = rsl2c::compileSource(mark + "struct P { float x = 0; };\n" + tail, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_FORMAT_RSLO, "main.sl2");
            EXPECT_MSG(out.status == OR_STATUS_ERROR && !out.haveObject, "-std=rsl1 on a struct: status %d", (int)out.status);
            for (const rsl2c::SRecord &rec : out.records)
                EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "-std=rsl1 on a struct gave a language record: %s", rec.text.c_str());
        }
        // -std=rsl2 on an RSL 1 source compiles, and to the object `auto` makes
        {
            const std::string plain = "surface fx() { Ci = color(1, 0.5, 0.25); Oi = 1; }\n";
            const rsl2c::SOutcome a = rsl2c::compileSource(plain, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO, "main.sl2");
            const rsl2c::SOutcome b = rsl2c::compileSource(plain, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_RSLO, "main.sl2");
            EXPECT_MSG(a.status == OR_STATUS_OK && b.status == OR_STATUS_OK, "-std=rsl2 on an RSL 1 source: auto %d, rsl2 %d", (int)a.status, (int)b.status);
            EXPECT_MSG(a.haveObject && b.haveObject && a.object == b.object, "-std=rsl2 on an RSL 1 source does not give the auto object");
        }
    }

    // ---- capabilities -----------------------------------------------------------------------------------------------------------------

    template <class T>
    concept HasRsl2Layers = requires(T t) { t.rsl2Layers; };

    template <class Caps>
    void checkCapabilities() {
        EXPECT_MSG(orRslcApiVersion() == OR_ABI_VERSION(1, 1, 0), "the compiler API version is 0x%x, expected 1.1.0", orRslcApiVersion());
        if constexpr (HasRsl2Layers<Caps>) {
            Caps c{};
            c.structSize = sizeof(c);
            EXPECT_MSG(orRslcCapabilities(&c) == OR_STATUS_OK, "orRslcCapabilities failed");
            EXPECT_MSG(c.apiVersion == OR_ABI_VERSION(1, 1, 0), "capabilities apiVersion 0x%x", c.apiVersion);
            EXPECT_MSG(c.rsl2Layers == 0, "rsl2Layers is %u in this phase", c.rsl2Layers);
            EXPECT_MSG((c.compilableLanguages & (1u << OR_RSLC_LANGUAGE_RSL2)) == 0, "RSL 2.0 is compilable in this phase (0x%x)", c.compilableLanguages);
            EXPECT_MSG((c.compilableLanguages & (1u << OR_RSLC_LANGUAGE_RSL1)) != 0, "RSL 1 is not compilable (0x%x)", c.compilableLanguages);
            EXPECT_MSG((c.detectableLanguages & (1u << OR_RSLC_LANGUAGE_RSL2)) != 0, "RSL 2.0 is not detectable (0x%x)", c.detectableLanguages);

            // an older caller: the structure of 1.0.0 ended at hasLLVM; nothing past it is written
            const size_t oldSize = offsetof(Caps, hasLLVM) + sizeof(int32_t);
            std::vector<unsigned char> buffer(sizeof(Caps) + 16, 0xAB);
            auto *old = reinterpret_cast<Caps *>(buffer.data());
            old->structSize = (uint32_t)oldSize;
            EXPECT_MSG(orRslcCapabilities(old) == OR_STATUS_OK, "orRslcCapabilities with the 1.0.0 size failed");
            bool untouched = true;
            for (size_t i = oldSize; i < buffer.size(); ++i)
                untouched = untouched && buffer[i] == 0xAB;
            EXPECT_MSG(untouched, "the library wrote past the caller's structSize of %zu", oldSize);
            EXPECT_MSG(old->formats == c.formats && old->compilableLanguages == c.compilableLanguages && old->hasLLVM == c.hasLLVM, "the 1.0.0-size answer differs from the full one");

            // the C++ wrapper hands out the same structure
            EXPECT_MSG(HasRsl2Layers<decltype(openrender::rslc::capabilities())>, "RSLCompile.hpp's capabilities() has no rsl2Layers");
        }
        else {
            EXPECT_MSG(false, "OrRslcCapabilities has no rsl2Layers (RSLCompile.h, Compiler API 1.1.0)");
        }
    }

    void testCapabilities() {
        checkCapabilities<OrRslcCapabilities>();
    }

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc != 2) {
        fprintf(stderr, "usage: test_rsl2_refusal refusal|capabilities\n");
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "refusal")
        testRefusal();
    else if (mode == "capabilities")
        testCapabilities();
    else
        return 2;
    if (failures != 0) {
        fprintf(stderr, "test_rsl2_refusal %s: %d failure(s)\n", mode.c_str(), failures);
        return 1;
    }
    printf("test_rsl2_refusal %s: ok\n", mode.c_str());
    return 0;
}
